/*
 *  Scripted controller input for headless regression tests. See p3_pad_script.h.
 *
 *  Ported from the jc_reborn PS1 pad-script harness, adapted to the pspsps
 *  P3Input model (P3_BUTTON_* held mask) and driven exactly once per main-loop
 *  frame, so no VSync reconciliation is needed.
 */
#include "p3_pad_script.h"

#include "p3_input.h"
#include "p3_padscript_embedded.h"

#include <stdio.h>
#include <string.h>

#define PAD_SCRIPT_MAX_EVENTS 192
#define PAD_SCRIPT_LABEL_LEN 32
#define PAD_SCRIPT_LINE_LEN 96
#define PAD_SCRIPT_TAP_FRAMES 12u
#define PAD_SCRIPT_GAP_FRAMES 8u

typedef struct {
    uint32_t start_frame;
    uint32_t end_frame;
    uint32_t buttons;
    uint8_t is_shot;
    char label[PAD_SCRIPT_LABEL_LEN];
} P3PadEvent;

static P3PadEvent g_events[PAD_SCRIPT_MAX_EVENTS];
static int g_event_count = 0;
static int g_enabled = 0;
static uint32_t g_frame = 0;
static uint32_t g_end_frame = 0;

static char pad_upper(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - ('a' - 'A')) : c;
}

static int pad_is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static const char *skip_spaces(const char *p)
{
    while (*p && pad_is_space(*p)) {
        p++;
    }
    return p;
}

static const char *read_token(const char *p, char *out, int out_len)
{
    int i = 0;
    p = skip_spaces(p);
    while (*p && !pad_is_space(*p)) {
        if (i < out_len - 1) {
            out[i++] = *p;
        }
        p++;
    }
    out[i] = '\0';
    return p;
}

static uint32_t parse_duration(const char *token, uint32_t fallback)
{
    int value = 0;
    int i = 0;
    if (token == 0 || token[0] == '\0') {
        return fallback;
    }
    while (token[i] >= '0' && token[i] <= '9') {
        value = (value * 10) + (token[i] - '0');
        i++;
    }
    if (value <= 0) {
        return fallback;
    }
    if (token[i] == 's' || token[i] == 'S') {
        return (uint32_t)value * 60u;
    }
    return (uint32_t)value;
}

static uint32_t button_for_name(const char *name)
{
    char t[24];
    int i = 0;
    while (name[i] && !pad_is_space(name[i]) && i < (int)sizeof(t) - 1) {
        t[i] = pad_upper(name[i]);
        i++;
    }
    t[i] = '\0';
    if (!strcmp(t, "START")) return P3_BUTTON_START;
    if (!strcmp(t, "SELECT")) return P3_BUTTON_SELECT;
    if (!strcmp(t, "UP")) return P3_BUTTON_UP;
    if (!strcmp(t, "DOWN")) return P3_BUTTON_DOWN;
    if (!strcmp(t, "LEFT")) return P3_BUTTON_LEFT;
    if (!strcmp(t, "RIGHT")) return P3_BUTTON_RIGHT;
    if (!strcmp(t, "CROSS") || !strcmp(t, "X")) return P3_BUTTON_CROSS;
    if (!strcmp(t, "CIRCLE") || !strcmp(t, "O")) return P3_BUTTON_CIRCLE;
    if (!strcmp(t, "TRIANGLE")) return P3_BUTTON_TRIANGLE;
    if (!strcmp(t, "SQUARE")) return P3_BUTTON_SQUARE;
    if (!strcmp(t, "L1")) return P3_BUTTON_L1;
    if (!strcmp(t, "R1")) return P3_BUTTON_R1;
    if (!strcmp(t, "L2")) return P3_BUTTON_L2;
    if (!strcmp(t, "R2")) return P3_BUTTON_R2;
    return 0u;
}

static uint32_t parse_button_mask(const char *token)
{
    uint32_t mask = 0;
    char one[24];
    int oi = 0;
    const char *p = token;
    for (;;) {
        char c = *p;
        if (c == '+' || c == ',' || c == '\0') {
            one[oi] = '\0';
            if (oi > 0) {
                mask |= button_for_name(one);
            }
            oi = 0;
            if (c == '\0') {
                break;
            }
        } else if (oi < (int)sizeof(one) - 1) {
            one[oi++] = c;
        }
        p++;
    }
    return mask;
}

static void add_event(uint32_t start, uint32_t end, uint32_t buttons, const char *label, int is_shot)
{
    P3PadEvent *ev;
    int i;
    if (g_event_count >= PAD_SCRIPT_MAX_EVENTS) {
        return;
    }
    ev = &g_events[g_event_count++];
    ev->start_frame = start;
    ev->end_frame = end;
    ev->buttons = buttons;
    ev->is_shot = is_shot ? 1u : 0u;
    if ((is_shot ? start + 1u : end) > g_end_frame) {
        g_end_frame = is_shot ? start + 1u : end;
    }
    ev->label[0] = '\0';
    if (label) {
        for (i = 0; label[i] && i < PAD_SCRIPT_LABEL_LEN - 1; i++) {
            ev->label[i] = label[i];
        }
        ev->label[i] = '\0';
    }
}

static void parse_line(const char *line, uint32_t *cursor)
{
    char cmd[24];
    char arg1[48];
    char arg2[24];
    char ucmd[24];
    const char *p;
    int i;
    uint32_t duration;
    uint32_t buttons;

    p = skip_spaces(line);
    if (*p == '\0' || *p == '#') {
        return;
    }
    p = read_token(p, cmd, (int)sizeof(cmd));
    p = read_token(p, arg1, (int)sizeof(arg1));
    p = read_token(p, arg2, (int)sizeof(arg2));
    for (i = 0; cmd[i] && i < (int)sizeof(ucmd) - 1; i++) {
        ucmd[i] = pad_upper(cmd[i]);
    }
    ucmd[i] = '\0';

    if (!strcmp(ucmd, "WAIT")) {
        *cursor += parse_duration(arg1, 1u);
        return;
    }
    if (!strcmp(ucmd, "SHOT") || !strcmp(ucmd, "MARK")) {
        if (arg1[0] != '\0') {
            uint32_t shot = *cursor + parse_duration(arg2, 0u);
            add_event(shot, shot, 0u, arg1, 1);
            *cursor = shot + PAD_SCRIPT_GAP_FRAMES;
        }
        return;
    }
    if (!strcmp(ucmd, "TAP") || !strcmp(ucmd, "PRESS")) {
        buttons = parse_button_mask(arg1);
        duration = parse_duration(arg2, PAD_SCRIPT_TAP_FRAMES);
        if (buttons != 0u) {
            add_event(*cursor, *cursor + duration, buttons, arg1, 0);
            *cursor += duration + PAD_SCRIPT_GAP_FRAMES;
        }
        return;
    }
    if (!strcmp(ucmd, "HOLD")) {
        buttons = parse_button_mask(arg1);
        duration = parse_duration(arg2, PAD_SCRIPT_TAP_FRAMES);
        if (buttons != 0u) {
            add_event(*cursor, *cursor + duration, buttons, arg1, 0);
            *cursor += duration;
        }
    }
}

static void parse_script(const char *script)
{
    char line[PAD_SCRIPT_LINE_LEN];
    int li = 0;
    const char *p = script;
    uint32_t cursor = 0;

    g_event_count = 0;
    if (script == 0) {
        return;
    }
    while (*p) {
        char c = *p++;
        if (c == '\n' || c == '\r') {
            line[li] = '\0';
            parse_line(line, &cursor);
            li = 0;
            if (c == '\r' && *p == '\n') {
                p++;
            }
            continue;
        }
        if (li < PAD_SCRIPT_LINE_LEN - 1) {
            line[li++] = c;
        }
    }
    if (li > 0) {
        line[li] = '\0';
        parse_line(line, &cursor);
    }
}

void p3_pad_script_init(void)
{
    g_enabled = 0;
    g_frame = 0;
    g_event_count = 0;
    g_end_frame = 0;
    if (P3_EMBEDDED_PAD_SCRIPT[0] == '\0') {
        return;
    }
    parse_script(P3_EMBEDDED_PAD_SCRIPT);
    g_enabled = (g_event_count > 0) ? 1 : 0;
    if (g_enabled) {
        printf("PSPSPS_PADSCRIPT enabled events=%d\n", g_event_count);
    }
}

int p3_pad_script_active(void)
{
    return g_enabled;
}

uint32_t p3_pad_script_tick(void)
{
    uint32_t buttons = 0;
    int i;
    if (!g_enabled) {
        return 0u;
    }
    for (i = 0; i < g_event_count; i++) {
        const P3PadEvent *ev = &g_events[i];
        if (ev->is_shot && ev->start_frame == g_frame) {
            printf("PSPSPS_SHOT label=%s frame=%lu\n", ev->label, (unsigned long)g_frame);
        }
        if (!ev->is_shot && g_frame >= ev->start_frame && g_frame < ev->end_frame) {
            buttons |= ev->buttons;
        }
    }
    g_frame++;
    if (g_frame >= g_end_frame) {
        g_enabled = 0;
        printf("PSPSPS_PADSCRIPT complete; physical pad enabled\n");
    }
    return buttons;
}
