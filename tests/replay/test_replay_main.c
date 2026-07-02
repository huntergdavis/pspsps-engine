#include "p3_game.h"
#include "p3_input.h"
#include "p3_render.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef PSPSPS_REPLAY_DIR
#define PSPSPS_REPLAY_DIR "tests/replays"
#endif

#ifndef PSPSPS_GOLDEN_DIR
#define PSPSPS_GOLDEN_DIR "tests/goldens"
#endif

typedef struct ReplayGolden {
    uint32_t frames;
    uint32_t final_state_hash;
    uint32_t final_render_hash;
    uint32_t replay_state_hash;
    uint32_t replay_render_hash;
} ReplayGolden;

typedef struct ReplayActual {
    uint32_t frames;
    uint32_t final_state_hash;
    uint32_t final_render_hash;
    uint32_t replay_state_hash;
    uint32_t replay_render_hash;
} ReplayActual;

static uint32_t hash_byte(uint32_t hash, uint8_t byte)
{
    hash ^= byte;
    hash *= 16777619u;
    return hash;
}

static uint32_t hash_u32(uint32_t hash, uint32_t value)
{
    hash = hash_byte(hash, (uint8_t)(value & 0xFFu));
    hash = hash_byte(hash, (uint8_t)((value >> 8u) & 0xFFu));
    hash = hash_byte(hash, (uint8_t)((value >> 16u) & 0xFFu));
    hash = hash_byte(hash, (uint8_t)((value >> 24u) & 0xFFu));
    return hash;
}

static char *skip_spaces(char *text)
{
    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') {
        text++;
    }
    return text;
}

static void strip_trailing_spaces(char *text)
{
    size_t len = strlen(text);

    while (len > 0u &&
           (text[len - 1u] == ' ' ||
            text[len - 1u] == '\t' ||
            text[len - 1u] == '\r' ||
            text[len - 1u] == '\n')) {
        text[len - 1u] = '\0';
        len--;
    }
}

static int parse_u32(const char *text, uint32_t *out)
{
    char *end = 0;
    unsigned long value;

    errno = 0;
    value = strtoul(text, &end, 0);
    if (errno != 0 || end == text || value > 0xFFFFFFFFul) {
        return 0;
    }
    end = skip_spaces(end);
    if (*end != '\0') {
        return 0;
    }
    *out = (uint32_t)value;
    return 1;
}

static int read_golden(const char *path, ReplayGolden *golden)
{
    FILE *file = fopen(path, "r");
    char line[256];
    uint32_t seen_frames = 0u;
    uint32_t seen_final_state = 0u;
    uint32_t seen_final_render = 0u;
    uint32_t seen_replay_state = 0u;
    uint32_t seen_replay_render = 0u;

    if (file == 0) {
        fprintf(stderr, "replay golden open failed: %s\n", path);
        return 0;
    }

    memset(golden, 0, sizeof(*golden));
    while (fgets(line, sizeof(line), file) != 0) {
        char *cursor = skip_spaces(line);
        char *space;
        uint32_t value;

        strip_trailing_spaces(cursor);
        if (*cursor == '\0' || *cursor == '#') {
            continue;
        }

        space = cursor;
        while (*space != '\0' && *space != ' ' && *space != '\t') {
            space++;
        }
        if (*space == '\0') {
            fprintf(stderr, "bad golden line: %s\n", cursor);
            fclose(file);
            return 0;
        }
        *space++ = '\0';
        space = skip_spaces(space);
        if (!parse_u32(space, &value)) {
            fprintf(stderr, "bad golden value for %s: %s\n", cursor, space);
            fclose(file);
            return 0;
        }

        if (strcmp(cursor, "frames") == 0) {
            golden->frames = value;
            seen_frames = 1u;
        } else if (strcmp(cursor, "final_state_hash") == 0) {
            golden->final_state_hash = value;
            seen_final_state = 1u;
        } else if (strcmp(cursor, "final_render_hash") == 0) {
            golden->final_render_hash = value;
            seen_final_render = 1u;
        } else if (strcmp(cursor, "replay_state_hash") == 0) {
            golden->replay_state_hash = value;
            seen_replay_state = 1u;
        } else if (strcmp(cursor, "replay_render_hash") == 0) {
            golden->replay_render_hash = value;
            seen_replay_render = 1u;
        } else {
            fprintf(stderr, "unknown golden key: %s\n", cursor);
            fclose(file);
            return 0;
        }
    }

    fclose(file);
    return seen_frames != 0u &&
           seen_final_state != 0u &&
           seen_final_render != 0u &&
           seen_replay_state != 0u &&
           seen_replay_render != 0u;
}

static int run_replay_script(const char *path, ReplayActual *actual)
{
    FILE *file = fopen(path, "r");
    char line[256];
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;
    uint32_t expected_frame = 0u;
    uint32_t replay_state_hash = 2166136261u;
    uint32_t replay_render_hash = 2166136261u;

    if (file == 0) {
        fprintf(stderr, "replay open failed: %s\n", path);
        return 0;
    }

    p3_game_init(&game);
    p3_render_list_init(&render);

    while (fgets(line, sizeof(line), file) != 0) {
        char *cursor = skip_spaces(line);
        char *frame_text;
        char *mask_text;
        char *space;
        uint32_t frame;
        uint32_t mask;
        uint32_t state_hash;
        uint32_t render_hash;

        strip_trailing_spaces(cursor);
        if (*cursor == '\0' || *cursor == '#') {
            continue;
        }

        frame_text = cursor;
        space = cursor;
        while (*space != '\0' && *space != ' ' && *space != '\t') {
            space++;
        }
        if (*space == '\0') {
            fprintf(stderr, "bad replay line: %s\n", cursor);
            fclose(file);
            return 0;
        }
        *space++ = '\0';
        mask_text = skip_spaces(space);

        if (!parse_u32(frame_text, &frame) || !parse_u32(mask_text, &mask)) {
            fprintf(stderr, "bad replay values: frame=%s mask=%s\n", frame_text, mask_text);
            fclose(file);
            return 0;
        }
        if (frame != expected_frame) {
            fprintf(stderr, "non-sequential replay frame: got %lu expected %lu\n",
                    (unsigned long)frame,
                    (unsigned long)expected_frame);
            fclose(file);
            return 0;
        }

        p3_input_update(&input, mask);
        p3_game_step(&game, &input);
        p3_game_build_render_list(&game, &render);

        state_hash = p3_game_state_hash(&game);
        render_hash = p3_render_list_hash(&render);
        replay_state_hash = hash_u32(replay_state_hash, state_hash);
        replay_render_hash = hash_u32(replay_render_hash, render_hash);
        expected_frame++;
    }

    fclose(file);
    actual->frames = expected_frame;
    actual->final_state_hash = p3_game_state_hash(&game);
    actual->final_render_hash = p3_render_list_hash(&render);
    actual->replay_state_hash = replay_state_hash;
    actual->replay_render_hash = replay_render_hash;
    return expected_frame > 0u;
}

static int check_replay(const char *name)
{
    char replay_path[512];
    char golden_path[512];
    ReplayGolden golden;
    ReplayActual actual;

    snprintf(replay_path, sizeof(replay_path), "%s/%s.replay", PSPSPS_REPLAY_DIR, name);
    snprintf(golden_path, sizeof(golden_path), "%s/%s.golden", PSPSPS_GOLDEN_DIR, name);

    if (!run_replay_script(replay_path, &actual)) {
        return 0;
    }
    if (!read_golden(golden_path, &golden)) {
        fprintf(stderr,
                "actual %s: frames=%lu final_state=%lu final_render=%lu replay_state=%lu replay_render=%lu\n",
                name,
                (unsigned long)actual.frames,
                (unsigned long)actual.final_state_hash,
                (unsigned long)actual.final_render_hash,
                (unsigned long)actual.replay_state_hash,
                (unsigned long)actual.replay_render_hash);
        return 0;
    }

    if (actual.frames != golden.frames ||
        actual.final_state_hash != golden.final_state_hash ||
        actual.final_render_hash != golden.final_render_hash ||
        actual.replay_state_hash != golden.replay_state_hash ||
        actual.replay_render_hash != golden.replay_render_hash) {
        fprintf(stderr,
                "replay mismatch %s\n"
                "  actual: frames=%lu final_state=%lu final_render=%lu replay_state=%lu replay_render=%lu\n"
                "  golden: frames=%lu final_state=%lu final_render=%lu replay_state=%lu replay_render=%lu\n",
                name,
                (unsigned long)actual.frames,
                (unsigned long)actual.final_state_hash,
                (unsigned long)actual.final_render_hash,
                (unsigned long)actual.replay_state_hash,
                (unsigned long)actual.replay_render_hash,
                (unsigned long)golden.frames,
                (unsigned long)golden.final_state_hash,
                (unsigned long)golden.final_render_hash,
                (unsigned long)golden.replay_state_hash,
                (unsigned long)golden.replay_render_hash);
        return 0;
    }

    return 1;
}

int main(void)
{
    int failures = 0;

    if (!check_replay("no_level_jump")) {
        failures++;
    }

    if (failures != 0) {
        fprintf(stderr, "%d replay test failure(s)\n", failures);
        return 1;
    }

    puts("p3_replay_tests: ok");
    return 0;
}
