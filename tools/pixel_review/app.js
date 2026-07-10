"use strict";

const canvas = document.querySelector("#canvas");
const context = canvas.getContext("2d", {alpha: false});
const viewport = document.querySelector("#viewport");
const removed = new Set();
const undoStack = [];
const redoStack = [];

let config;
let image;
let zoom = 4;
let brush = 1;
let mode = "remove";
let activeStroke = null;
let activeStrokeMode = null;
let lastPaintPoint = null;
let dirty = false;
let applying = false;
let autosaveTimer = null;
let saveQueue = Promise.resolve();
let savedSignature = "";
let savedCount = 0;

const keyOf = (x, y) => `${x},${y}`;
const pointOf = (key) => key.split(",").map(Number);

function setStatus(message, error = false) {
  const element = document.querySelector("#status");
  element.textContent = message;
  element.classList.toggle("error", error);
}

function updateControls() {
  document.querySelector("#undo").disabled = undoStack.length === 0;
  document.querySelector("#redo").disabled = redoStack.length === 0;
  document.querySelector("#count").textContent = `${removed.size} marked / ${savedCount} saved`;
  document.querySelector("#zoomValue").textContent = `${zoom}x`;
}

function draw() {
  if (!config || !image) return;
  const width = config.width * zoom;
  const height = config.height * zoom;
  if (canvas.width !== width) canvas.width = width;
  if (canvas.height !== height) canvas.height = height;
  context.imageSmoothingEnabled = false;
  context.drawImage(image, 0, 0, canvas.width, canvas.height);

  if (document.querySelector("#marks").checked) {
    context.fillStyle = "rgba(255, 54, 72, 0.72)";
    for (const key of removed) {
      const [x, y] = pointOf(key);
      context.fillRect(x * zoom, y * zoom, zoom, zoom);
    }
  }

  if (document.querySelector("#grid").checked && zoom >= 6) {
    context.beginPath();
    context.strokeStyle = "rgba(255, 255, 255, 0.16)";
    context.lineWidth = 1;
    for (let x = 0; x <= config.width; x += 1) {
      const px = x * zoom + 0.5;
      context.moveTo(px, 0);
      context.lineTo(px, canvas.height);
    }
    for (let y = 0; y <= config.height; y += 1) {
      const py = y * zoom + 0.5;
      context.moveTo(0, py);
      context.lineTo(canvas.width, py);
    }
    context.stroke();
  }
  updateControls();
}

function canvasPoint(event) {
  const rect = canvas.getBoundingClientRect();
  return {
    x: Math.floor((event.clientX - rect.left) * config.width / rect.width),
    y: Math.floor((event.clientY - rect.top) * config.height / rect.height),
  };
}

function paintPoint(x, y, paintMode) {
  const radius = Math.floor(brush / 2);
  let changed = false;
  for (let py = y - radius; py <= y + radius; py += 1) {
    for (let px = x - radius; px <= x + radius; px += 1) {
      if (px < 0 || py < 0 || px >= config.width || py >= config.height) continue;
      const key = keyOf(px, py);
      const before = removed.has(key);
      const after = paintMode === "remove";
      if (before === after) continue;
      if (!activeStroke.has(key)) activeStroke.set(key, before);
      if (after) removed.add(key); else removed.delete(key);
      changed = true;
    }
  }
  return changed;
}

function paintLine(from, to, paintMode) {
  let x = from.x;
  let y = from.y;
  const dx = Math.abs(to.x - from.x);
  const dy = Math.abs(to.y - from.y);
  const stepX = from.x < to.x ? 1 : -1;
  const stepY = from.y < to.y ? 1 : -1;
  let error = dx - dy;
  let changed = false;

  for (;;) {
    changed = paintPoint(x, y, paintMode) || changed;
    if (x === to.x && y === to.y) break;
    const doubled = error * 2;
    if (doubled > -dy) {
      error -= dy;
      x += stepX;
    }
    if (doubled < dx) {
      error += dx;
      y += stepY;
    }
  }
  if (changed) {
    dirty = maskSignature() !== savedSignature;
    scheduleAutosave();
  }
  draw();
}

function finishStroke() {
  if (!activeStroke) return;
  if (activeStroke.size > 0) {
    undoStack.push([...activeStroke].map(([key, before]) => ({key, before, after: !before})));
    redoStack.length = 0;
  }
  activeStroke = null;
  activeStrokeMode = null;
  lastPaintPoint = null;
  updateControls();
}

function applyHistory(stroke, direction) {
  for (const change of stroke) {
    const value = direction === "undo" ? change.before : change.after;
    if (value) removed.add(change.key); else removed.delete(change.key);
  }
  dirty = maskSignature() !== savedSignature;
  scheduleAutosave();
  draw();
}

function undo() {
  const stroke = undoStack.pop();
  if (!stroke) return;
  applyHistory(stroke, "undo");
  redoStack.push(stroke);
  updateControls();
}

function redo() {
  const stroke = redoStack.pop();
  if (!stroke) return;
  applyHistory(stroke, "redo");
  undoStack.push(stroke);
  updateControls();
}

function maskPayload() {
  return {
    version: 1,
    width: config.width,
    height: config.height,
    removed: [...removed].map(pointOf),
  };
}

function maskSignature(payload = maskPayload()) {
  return payload.removed
    .map(([x, y]) => keyOf(x, y))
    .sort()
    .join(";");
}

function scheduleAutosave() {
  window.clearTimeout(autosaveTimer);
  autosaveTimer = window.setTimeout(() => {
    autosaveTimer = null;
    queueSave(false, true).catch(() => {});
  }, 180);
}

function queueSave(apply, automatic = false) {
  const payload = maskPayload();
  const signature = maskSignature(payload);
  saveQueue = saveQueue.catch(() => {}).then(async () => {
    if (!automatic) setStatus(apply ? "Saving and applying..." : "Saving...");
    const response = await fetch(apply ? "/api/apply" : "/api/mask", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify(payload),
    });
    const result = await response.json();
    if (!response.ok) throw new Error(result.output || result.error || "Save failed");
    savedCount = result.saved;
    savedSignature = signature;
    dirty = maskSignature() !== savedSignature;
    if (apply) {
      await loadImage();
      draw();
    }
    setStatus(apply ? `Applied all ${result.saved} removals` : `Saved all ${result.saved} removals`);
    updateControls();
    return result;
  }).catch((error) => {
    setStatus(error.message, true);
    throw error;
  });
  return saveQueue;
}

async function save(apply) {
  window.clearTimeout(autosaveTimer);
  autosaveTimer = null;
  document.querySelector("#save").disabled = true;
  document.querySelector("#apply").disabled = true;
  applying = apply;
  try {
    await queueSave(apply);
  } catch (_) {
    // queueSave reports the error in the status bar.
  } finally {
    applying = false;
    document.querySelector("#save").disabled = false;
    document.querySelector("#apply").disabled = !config.canApply;
  }
}

async function loadImage() {
  const next = new Image();
  next.src = `/api/image?t=${Date.now()}`;
  await next.decode();
  image = next;
}

function fitCanvas() {
  const availableWidth = Math.max(1, viewport.clientWidth - 34);
  const availableHeight = Math.max(1, viewport.clientHeight - 34);
  zoom = Math.max(1, Math.min(20, Math.floor(Math.min(
    availableWidth / config.width,
    availableHeight / config.height,
  ))));
  document.querySelector("#zoom").value = zoom;
  draw();
}

async function initialize() {
  try {
    const [configResponse, maskResponse] = await Promise.all([
      fetch("/api/config"),
      fetch("/api/mask"),
    ]);
    config = await configResponse.json();
    const mask = await maskResponse.json();
    if (!configResponse.ok || !maskResponse.ok) throw new Error(config.error || mask.error);
    for (const [x, y] of mask.removed) removed.add(keyOf(x, y));
    savedCount = mask.removed.length;
    savedSignature = maskSignature();
    document.title = config.title;
    document.querySelector("#title").textContent = config.title;
    document.querySelector("#dimensions").textContent = `${config.width} x ${config.height}`;
    document.querySelector("#maskPath").textContent = config.mask;
    document.querySelector("#apply").hidden = !config.canApply;
    await loadImage();
    fitCanvas();
    setStatus("Ready");
  } catch (error) {
    setStatus(error.message, true);
  }
}

canvas.addEventListener("pointerdown", (event) => {
  if (applying) return;
  if (event.button !== 0 && event.button !== 2) return;
  event.preventDefault();
  canvas.setPointerCapture(event.pointerId);
  activeStroke = new Map();
  const point = canvasPoint(event);
  activeStrokeMode = event.button === 2 ? "restore" : mode;
  lastPaintPoint = point;
  paintLine(point, point, activeStrokeMode);
});

canvas.addEventListener("pointermove", (event) => {
  if (!config) return;
  const point = canvasPoint(event);
  document.querySelector("#coordinate").textContent = `x ${point.x}, y ${point.y}`;
  if (activeStroke) {
    paintLine(lastPaintPoint, point, activeStrokeMode);
    lastPaintPoint = point;
  }
});

canvas.addEventListener("pointerup", finishStroke);
canvas.addEventListener("pointercancel", finishStroke);
canvas.addEventListener("pointerleave", () => {
  document.querySelector("#coordinate").textContent = "x -, y -";
});
canvas.addEventListener("contextmenu", (event) => event.preventDefault());

document.querySelectorAll("[data-mode]").forEach((button) => button.addEventListener("click", () => {
  mode = button.dataset.mode;
  document.querySelectorAll("[data-mode]").forEach((item) => item.classList.toggle("active", item === button));
}));

document.querySelectorAll("[data-brush]").forEach((button) => button.addEventListener("click", () => {
  brush = Number(button.dataset.brush);
  document.querySelectorAll("[data-brush]").forEach((item) => item.classList.toggle("active", item === button));
}));

document.querySelector("#zoom").addEventListener("input", (event) => {
  zoom = Number(event.target.value);
  draw();
});
document.querySelector("#grid").addEventListener("change", draw);
document.querySelector("#marks").addEventListener("change", draw);
document.querySelector("#fit").addEventListener("click", fitCanvas);
document.querySelector("#undo").addEventListener("click", undo);
document.querySelector("#redo").addEventListener("click", redo);
document.querySelector("#save").addEventListener("click", () => save(false));
document.querySelector("#apply").addEventListener("click", () => save(true));
document.querySelector("#clear").addEventListener("click", () => {
  if (removed.size === 0 || !window.confirm("Clear every marked pixel?")) return;
  const stroke = [...removed].map((key) => ({key, before: true, after: false}));
  removed.clear();
  undoStack.push(stroke);
  redoStack.length = 0;
  dirty = maskSignature() !== savedSignature;
  scheduleAutosave();
  draw();
});

window.addEventListener("keydown", (event) => {
  if (!(event.ctrlKey || event.metaKey)) return;
  if (event.key.toLowerCase() === "z") {
    event.preventDefault();
    if (event.shiftKey) redo(); else undo();
  } else if (event.key.toLowerCase() === "s") {
    event.preventDefault();
    save(false);
  }
});

window.addEventListener("beforeunload", (event) => {
  if (!dirty) return;
  event.preventDefault();
});

initialize();
