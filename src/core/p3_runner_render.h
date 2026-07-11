#ifndef P3_RUNNER_RENDER_H
#define P3_RUNNER_RENDER_H

/*
 * Render adapter for the zoomies runner: turns a P3Runner sim state into a
 * platform-neutral P3RenderList (rooftops, player, hazards, treats, birds, HUD),
 * which the PS1 renderer (or any backend) draws. Fidelity-as-health drives the
 * per-command tier flags, so the whole scene visibly degrades as the player is
 * hit. Pure of platform code, so it is host-testable.
 */

#include "p3_render.h"
#include "p3_runner.h"

#include <stdint.h>

/* Build the render list for the runner's current frame. `anim_frame` is the
 * renderer's frame counter, used for the i-frame blink. */
void p3_runner_build_render_list(const P3Runner *r, P3RenderList *out,
                                 uint32_t anim_frame, uint8_t munchii_outline_enabled);

#endif
