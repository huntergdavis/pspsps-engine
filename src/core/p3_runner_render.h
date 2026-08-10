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

/* Build the render list for the runner's current frame. `munchii_outline_flags`
 * carries a P3_RENDER_SPRITE_MUNCHII_OUTLINE_* mode and optional phase. */
void p3_runner_build_render_list(const P3Runner *r, P3RenderList *out,
                                 uint32_t anim_frame,
                                 uint16_t munchii_outline_flags);

/* The world-to-screen transform this adapter uses (screen_x = world_px - cam,
 * screen_y = world_px + offset), exposed so overlays simulated outside the
 * runner (e.g. p3_debris) land in the same viewport. */
int32_t p3_runner_render_camera(const P3Runner *r);
int32_t p3_runner_render_world_y_offset(const P3Runner *r);

#endif
