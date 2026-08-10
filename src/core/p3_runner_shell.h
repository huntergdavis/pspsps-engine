#ifndef P3_RUNNER_SHELL_H
#define P3_RUNNER_SHELL_H

/*
 * Front-end state machine around the zoomies runner: title -> menu -> options /
 * high scores, play -> pause, and a results screen that records high scores.
 * Platform-neutral (drives the sim + emits a P3RenderList), so it is
 * host-testable and shared by the PS1 target. High scores are session-only for
 * now (memory-card persistence is a later pass).
 */

#include "p3_audio.h"
#include "p3_debris.h"
#include "p3_input.h"
#include "p3_render.h"
#include "p3_runner.h"

#include <stdint.h>

typedef enum P3RunnerShellState {
    P3RS_TITLE = 0,
    P3RS_MENU,
    P3RS_OPTIONS,
    P3RS_SCORES,
    P3RS_CREDITS,
    P3RS_PLAYING,
    P3RS_PAUSED,
    P3RS_RESULT
} P3RunnerShellState;

#define P3RS_TOP_N 5u
#define P3RS_TAKEOVER_DURATION 45u
#define P3RS_RAINBOW_OUTLINE_TAIL (10u * P3_TICKS_PER_SEC)

/* Play mode, chosen by the main-menu item (not an option): endless procedural
 * courses (Play), or the seamlessly-looping practice area (Practice). */
typedef enum P3RunnerMode {
    P3RS_MODE_ENDLESS = 0,
    P3RS_MODE_PRACTICE
} P3RunnerMode;

typedef struct P3RunnerShell {
    uint8_t state;            /* P3RunnerShellState */
    P3RunDifficulty difficulty;
    uint8_t mode;             /* P3RunnerMode */
    uint8_t menu_index;
    uint8_t options_index;
    uint8_t pause_index;
    uint8_t munchii_outline_enabled; /* manual white R1 override; defaults off */
    uint16_t rainbow_outline_ticks; /* active invincible gameplay fields left */
    uint8_t takeover_kind;  /* P3RenderEffectKind, or NONE */
    uint8_t takeover_age;   /* rendered ages 0..P3RS_TAKEOVER_DURATION-1 */
    uint8_t takeover_style; /* zero-based source/destination fidelity art */
    P3AudioList audio;      /* transient events emitted by the latest step */
    uint32_t credits_scroll;  /* film-roll offset while on the credits screen */
    uint64_t seed;            /* advanced per endless run for variety */
    P3Runner runner;
    P3Debris debris;          /* cosmetic physics chips; never affects sim */
    uint32_t scores[P3_RUN_DIFFICULTY_COUNT][P3RS_TOP_N];
    uint32_t last_score;
    uint8_t last_outcome;     /* P3RunOutcome of the finished run */
    int8_t last_rank;         /* leaderboard rank achieved, or -1 */
    uint32_t frame;           /* shell clock, for blink/animation */
} P3RunnerShell;

void p3_runner_shell_init(P3RunnerShell *s);
void p3_runner_shell_step(P3RunnerShell *s, const P3Input *input);
void p3_runner_shell_build_render_list(const P3RunnerShell *s, P3RenderList *out, uint32_t anim_frame);

/* Difficulty / mode display labels (uppercase, font-safe). */
const char *p3_runner_difficulty_name(P3RunDifficulty d);
const char *p3_runner_mode_name(P3RunnerMode m);

#endif
