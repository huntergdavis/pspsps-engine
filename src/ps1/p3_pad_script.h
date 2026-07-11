/*
 * Scripted controller input for headless regression tests.
 *
 * The script is embedded at build time from config/ps1/PADSCRIPT.TXT
 * (config/ps1/p3_padscript_embedded.h). When the embedded script is non-empty
 * the pad-script drives the front-end deterministically instead of the physical
 * pad; an empty script (normal builds) leaves everything untouched.
 *
 * Script syntax (durations are frames; a trailing "s" means seconds at 60 Hz):
 *     wait 30s
 *     tap START
 *     tap DOWN 12
 *     hold CROSS 40
 *     shot fifties 30      # emit a "PSPSPS_SHOT" TTY marker for the harness
 *
 * Call p3_pad_script_init() once at boot. Each frame, if p3_pad_script_active(),
 * feed p3_pad_script_tick() through p3_input_update() instead of reading the pad.
 * The script deactivates after its last event so interactive launch helpers can
 * hand control back to the physical pad.
 */
#ifndef P3_PAD_SCRIPT_H
#define P3_PAD_SCRIPT_H

#include <stdint.h>

void p3_pad_script_init(void);
int p3_pad_script_active(void);
uint32_t p3_pad_script_tick(void); /* advance one frame; returns a P3_BUTTON held mask */

#endif /* P3_PAD_SCRIPT_H */
