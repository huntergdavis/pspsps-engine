#include "p3_audio.h"
#include "p3_game.h"
#include "p3_input.h"
#include "p3_level.h"
#include "p3_p2d.h"
#include "p3_render.h"
#include "p3_save.h"
#include "p3_scores.h"
#include "p3_shell.h"
#include "p3_storage.h"
#include "p3_storage_fake.h"
#include "p3_version.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define EXPECT_TRUE(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        failures++; \
    } \
} while (0)

static void test_version_string(void)
{
    EXPECT_TRUE(strcmp(p3_version_string(), P3_VERSION_STRING) == 0);
}

static void test_input_edges(void)
{
    P3Input input = {0u, 0u, 0u};

    p3_input_update(&input, P3_BUTTON_CROSS | P3_BUTTON_RIGHT);
    EXPECT_TRUE(input.held == (P3_BUTTON_CROSS | P3_BUTTON_RIGHT));
    EXPECT_TRUE(input.pressed == (P3_BUTTON_CROSS | P3_BUTTON_RIGHT));
    EXPECT_TRUE(input.released == 0u);
    EXPECT_TRUE(p3_input_any_pressed(&input));
    EXPECT_TRUE(p3_input_any_active(&input));

    p3_input_update(&input, P3_BUTTON_RIGHT);
    EXPECT_TRUE(input.held == P3_BUTTON_RIGHT);
    EXPECT_TRUE(input.pressed == 0u);
    EXPECT_TRUE(input.released == P3_BUTTON_CROSS);

    p3_input_update(&input, 0u);
    EXPECT_TRUE(input.held == 0u);
    EXPECT_TRUE(input.pressed == 0u);
    EXPECT_TRUE(input.released == P3_BUTTON_RIGHT);

    p3_input_update(&input, 0u);
    EXPECT_TRUE(!p3_input_any_pressed(&input));
    EXPECT_TRUE(!p3_input_any_active(&input));
}

static void write_test_u16(uint8_t *out, uint16_t value)
{
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8u) & 0xFFu);
}

static void write_test_u32(uint8_t *out, uint32_t value)
{
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8u) & 0xFFu);
    out[2] = (uint8_t)((value >> 16u) & 0xFFu);
    out[3] = (uint8_t)((value >> 24u) & 0xFFu);
}

static uint32_t test_crc32_update(uint32_t crc, uint8_t byte)
{
    crc ^= byte;
    for (uint32_t i = 0u; i < 8u; i++) {
        uint32_t mask = 0u - (crc & 1u);
        crc = (crc >> 1u) ^ (0xEDB88320u & mask);
    }
    return crc;
}

static uint32_t test_crc32_bytes(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;

    for (size_t i = 0u; i < size; i++) {
        crc = test_crc32_update(crc, data[i]);
    }
    return crc ^ 0xFFFFFFFFu;
}

static void write_test_fixed(uint8_t *out, size_t width, const char *text)
{
    size_t len = strlen(text);
    memset(out, 0, width);
    if (len >= width) {
        len = width - 1u;
    }
    memcpy(out, text, len);
}

static void write_test_p2d_header(uint8_t *sector, uint16_t kind)
{
    memset(sector, 0, P3_P2D_ALIGNMENT);
    sector[0] = 'P';
    sector[1] = '2';
    sector[2] = 'D';
    sector[3] = '\0';
    write_test_u16(&sector[4], P3_P2D_VERSION);
    write_test_u16(&sector[6], kind);
    write_test_u32(&sector[8], 2u);
    write_test_u32(&sector[12], P3_P2D_HEADER_SIZE);
    write_test_u32(&sector[16], P3_P2D_HEADER_SIZE + 2u * P3_P2D_CHUNK_RECORD_SIZE);
    write_test_u32(&sector[20], 8192u);
    write_test_u32(&sector[24], P3_P2D_ALIGNMENT);

    memcpy(&sector[32], "ABCDMAIN", 8u);
    write_test_u32(&sector[40], 2048u);
    write_test_u32(&sector[44], 16u);
    write_test_u32(&sector[48], 16u);
    write_test_u32(&sector[52], 0x12345678u);
    write_test_u16(&sector[56], 0u);
    write_test_u16(&sector[58], P3_P2D_ALIGNMENT);

    memcpy(&sector[64], "EFGHVRAM", 8u);
    write_test_u32(&sector[72], 4096u);
    write_test_u32(&sector[76], 32u);
    write_test_u32(&sector[80], 32u);
    write_test_u32(&sector[84], 0x87654321u);
    write_test_u16(&sector[88], 0u);
    write_test_u16(&sector[90], P3_P2D_ALIGNMENT);
}

static void test_p2d_parse_header(void)
{
    uint8_t sector[P3_P2D_ALIGNMENT];
    P3P2DBundleInfo info;

    write_test_p2d_header(sector, P3_P2D_KIND_COMMON);
    EXPECT_TRUE(p3_p2d_parse_header(sector, sizeof(sector), P3_P2D_KIND_COMMON, &info) == P3_P2D_OK);
    EXPECT_TRUE(info.kind == P3_P2D_KIND_COMMON);
    EXPECT_TRUE(info.chunk_count == 2u);
    EXPECT_TRUE(info.file_size == 8192u);
    EXPECT_TRUE(strcmp(info.chunks[0].type, "ABCD") == 0);
    EXPECT_TRUE(strcmp(info.chunks[0].memory, "MAIN") == 0);
    EXPECT_TRUE(info.chunks[1].offset == 4096u);
    EXPECT_TRUE(info.chunks[1].crc32 == 0x87654321u);
    EXPECT_TRUE(strcmp(p3_p2d_status_name(P3_P2D_BAD_MAGIC), "bad_magic") == 0);
}

static void test_p2d_rejects_bad_headers(void)
{
    uint8_t sector[P3_P2D_ALIGNMENT];
    P3P2DBundleInfo info;

    write_test_p2d_header(sector, P3_P2D_KIND_LEVEL);
    EXPECT_TRUE(p3_p2d_parse_header(sector, 4u, P3_P2D_KIND_LEVEL, &info) == P3_P2D_TOO_SMALL);
    EXPECT_TRUE(p3_p2d_parse_header(sector, sizeof(sector), P3_P2D_KIND_COMMON, &info) == P3_P2D_BAD_KIND);

    sector[0] = 'X';
    EXPECT_TRUE(p3_p2d_parse_header(sector, sizeof(sector), P3_P2D_KIND_LEVEL, &info) == P3_P2D_BAD_MAGIC);

    write_test_p2d_header(sector, P3_P2D_KIND_LEVEL);
    write_test_u32(&sector[72], 123u);
    EXPECT_TRUE(p3_p2d_parse_header(sector, sizeof(sector), P3_P2D_KIND_LEVEL, &info) == P3_P2D_BAD_LAYOUT);

    write_test_p2d_header(sector, P3_P2D_KIND_LEVEL);
    write_test_u32(&sector[44], 16u);
    write_test_u32(&sector[48], 24u);
    EXPECT_TRUE(p3_p2d_parse_header(sector, sizeof(sector), P3_P2D_KIND_LEVEL, &info) == P3_P2D_UNSUPPORTED);
}

typedef struct TestLevelPayloads {
    uint8_t header[72];
    uint8_t tile_kinds[4 + 2 * P3_LEVEL_KIND_CAPACITY];
    uint8_t entity_kinds[4 + 2 * P3_LEVEL_KIND_CAPACITY];
    uint8_t tile_spans[4 + 2 * 8];
    uint8_t entities[4 + 2 * 8];
    uint8_t checkpoints[4 + 1 * 4];
    uint8_t props[4 + 1 * 8];
    uint8_t prop_keys[4 + 1 * P3_LEVEL_KIND_CAPACITY];
    uint8_t prop_values[4 + 1 * P3_LEVEL_KIND_CAPACITY];
    P3LevelChunks chunks;
} TestLevelPayloads;

static void write_test_string_table(uint8_t *out, uint16_t count, const char **values)
{
    write_test_u16(&out[0], count);
    write_test_u16(&out[2], P3_LEVEL_KIND_CAPACITY);
    for (uint16_t i = 0u; i < count; i++) {
        write_test_fixed(&out[4u + (size_t)i * P3_LEVEL_KIND_CAPACITY], P3_LEVEL_KIND_CAPACITY, values[i]);
    }
}

static void build_test_level_payloads(TestLevelPayloads *payloads)
{
    const char *tile_kinds[] = {"ground", "brick"};
    const char *entity_kinds[] = {"prickle", "swooper"};
    const char *prop_keys[] = {"contains"};
    const char *prop_values[] = {"kibble"};

    memset(payloads, 0, sizeof(*payloads));

    write_test_fixed(&payloads->header[0], P3_LEVEL_ID_CAPACITY, "test-level");
    write_test_fixed(&payloads->header[32], P3_LEVEL_THEME_CAPACITY, "overworld");
    write_test_u16(&payloads->header[48], 8u);
    write_test_u16(&payloads->header[50], 4u);
    write_test_u16(&payloads->header[52], 1u);
    write_test_u16(&payloads->header[54], 2u);
    write_test_u16(&payloads->header[56], 7u);
    write_test_u16(&payloads->header[58], 1u);
    write_test_u16(&payloads->header[60], 18u);
    write_test_u16(&payloads->header[62], 32u);
    write_test_u16(&payloads->header[64], 2u);
    write_test_u16(&payloads->header[66], 5u);
    write_test_u16(&payloads->header[68], 2u);
    write_test_u16(&payloads->header[70], 1u);

    write_test_string_table(payloads->tile_kinds, 2u, tile_kinds);
    write_test_string_table(payloads->entity_kinds, 2u, entity_kinds);
    write_test_string_table(payloads->prop_keys, 1u, prop_keys);
    write_test_string_table(payloads->prop_values, 1u, prop_values);

    write_test_u16(&payloads->tile_spans[0], 2u);
    write_test_u16(&payloads->tile_spans[2], 8u);
    write_test_u16(&payloads->tile_spans[4], 0u);
    write_test_u16(&payloads->tile_spans[6], 3u);
    write_test_u16(&payloads->tile_spans[8], 4u);
    write_test_u16(&payloads->tile_spans[10], 0u);
    write_test_u16(&payloads->tile_spans[12], 4u);
    write_test_u16(&payloads->tile_spans[14], 2u);
    write_test_u16(&payloads->tile_spans[16], 1u);
    write_test_u16(&payloads->tile_spans[18], 1u);

    write_test_u16(&payloads->entities[0], 2u);
    write_test_u16(&payloads->entities[2], 8u);
    write_test_u16(&payloads->entities[4], 3u);
    write_test_u16(&payloads->entities[6], 2u);
    write_test_u16(&payloads->entities[8], 0u);
    write_test_u16(&payloads->entities[10], 0u);
    write_test_u16(&payloads->entities[12], 5u);
    write_test_u16(&payloads->entities[14], 1u);
    write_test_u16(&payloads->entities[16], 1u);
    write_test_u16(&payloads->entities[18], 1u);

    write_test_u16(&payloads->checkpoints[0], 1u);
    write_test_u16(&payloads->checkpoints[2], 4u);
    write_test_u16(&payloads->checkpoints[4], 1u);
    write_test_u16(&payloads->checkpoints[6], 2u);

    write_test_u16(&payloads->props[0], 1u);
    write_test_u16(&payloads->props[2], 8u);
    write_test_u16(&payloads->props[4], 1u);
    write_test_u16(&payloads->props[6], 0u);
    write_test_u16(&payloads->props[8], 0u);
    write_test_u16(&payloads->props[10], 0u);

    payloads->chunks.header.data = payloads->header;
    payloads->chunks.header.size = sizeof(payloads->header);
    payloads->chunks.tile_kinds.data = payloads->tile_kinds;
    payloads->chunks.tile_kinds.size = sizeof(payloads->tile_kinds);
    payloads->chunks.entity_kinds.data = payloads->entity_kinds;
    payloads->chunks.entity_kinds.size = sizeof(payloads->entity_kinds);
    payloads->chunks.tile_spans.data = payloads->tile_spans;
    payloads->chunks.tile_spans.size = sizeof(payloads->tile_spans);
    payloads->chunks.entities.data = payloads->entities;
    payloads->chunks.entities.size = sizeof(payloads->entities);
    payloads->chunks.checkpoints.data = payloads->checkpoints;
    payloads->chunks.checkpoints.size = sizeof(payloads->checkpoints);
    payloads->chunks.props.data = payloads->props;
    payloads->chunks.props.size = sizeof(payloads->props);
    payloads->chunks.prop_keys.data = payloads->prop_keys;
    payloads->chunks.prop_keys.size = sizeof(payloads->prop_keys);
    payloads->chunks.prop_values.data = payloads->prop_values;
    payloads->chunks.prop_values.size = sizeof(payloads->prop_values);
}

static void test_level_parse_chunks(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3LevelStatus status;

    build_test_level_payloads(&payloads);
    status = p3_level_parse_chunks(&level, &payloads.chunks);

    EXPECT_TRUE(status == P3_LEVEL_OK);
    EXPECT_TRUE(level.loaded == 1u);
    EXPECT_TRUE(strcmp(level.id, "test-level") == 0);
    EXPECT_TRUE(strcmp(level.theme, "overworld") == 0);
    EXPECT_TRUE(level.width_tiles == 8u);
    EXPECT_TRUE(level.height_tiles == 4u);
    EXPECT_TRUE(level.spawn_x == 1u && level.spawn_y == 2u);
    EXPECT_TRUE(level.tile_span_count == 2u);
    EXPECT_TRUE(level.tile_cell_count == 5u);
    EXPECT_TRUE(strcmp(p3_level_tile_kind(&level, level.tile_spans[1].kind), "brick") == 0);
    EXPECT_TRUE(level.entity_count == 2u);
    EXPECT_TRUE(strcmp(p3_level_entity_kind(&level, level.entities[1].kind), "swooper") == 0);
    EXPECT_TRUE(level.entities[1].prop_count == 1u);
    EXPECT_TRUE(level.prop_count == 1u);
    EXPECT_TRUE(strcmp(level.prop_keys[level.props[0].key], "contains") == 0);
    EXPECT_TRUE(strcmp(level.prop_values[level.props[0].value], "kibble") == 0);
    EXPECT_TRUE(strcmp(p3_level_status_name(P3_LEVEL_BAD_REFERENCE), "bad_reference") == 0);
}

static void test_level_tile_solidity_metadata(void)
{
    TestLevelPayloads payloads;
    P3Level level;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);

    EXPECT_TRUE(p3_level_tile_kind_is_solid("ground"));
    EXPECT_TRUE(p3_level_tile_kind_is_solid("brick"));
    EXPECT_TRUE(p3_level_tile_kind_is_solid("pipe"));
    EXPECT_TRUE(p3_level_tile_kind_is_solid("crumble"));
    EXPECT_TRUE(!p3_level_tile_kind_is_solid("sky"));
    EXPECT_TRUE(!p3_level_tile_kind_is_solid(0));
    EXPECT_TRUE(p3_level_tile_is_solid(&level, 0u));
    EXPECT_TRUE(p3_level_tile_is_solid(&level, 1u));
    EXPECT_TRUE(!p3_level_tile_is_solid(&level, 99u));
}

static void test_level_rejects_bad_chunks(void)
{
    TestLevelPayloads payloads;
    P3Level level;

    build_test_level_payloads(&payloads);
    payloads.chunks.header.size = sizeof(payloads.header) - 1u;
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_BAD_SIZE);

    build_test_level_payloads(&payloads);
    write_test_u16(&payloads.tile_spans[18], 99u);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_BAD_REFERENCE);

    build_test_level_payloads(&payloads);
    write_test_u16(&payloads.props[4], 0u);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_BAD_COUNT);

    EXPECT_TRUE(p3_level_parse_chunks(0, &payloads.chunks) == P3_LEVEL_BAD_ARGUMENT);
}

static P3Input *input_frame(P3Input *input, uint32_t held)
{
    p3_input_update(input, held);
    return input;
}

static int render_contains_text(const P3RenderList *render, const char *id)
{
    for (uint32_t i = 0u; i < render->count; i++) {
        if (render->commands[i].type == P3_RENDER_TEXT && strcmp(render->commands[i].id, id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int render_contains_command(const P3RenderList *render, P3RenderCommandType type, const char *id)
{
    for (uint32_t i = 0u; i < render->count; i++) {
        if (render->commands[i].type == type && strcmp(render->commands[i].id, id) == 0) {
            return 1;
        }
    }
    return 0;
}

static const P3RenderCommand *render_find_command(const P3RenderList *render, P3RenderCommandType type, const char *id)
{
    for (uint32_t i = 0u; i < render->count; i++) {
        if (render->commands[i].type == type && strcmp(render->commands[i].id, id) == 0) {
            return &render->commands[i];
        }
    }
    return 0;
}

static int audio_contains_event(const P3AudioList *audio, const char *id)
{
    for (uint32_t i = 0u; i < audio->count; i++) {
        if (strcmp(audio->events[i].id, id) == 0) {
            return 1;
        }
    }
    return 0;
}

typedef struct CountingStorage {
    uint32_t loads;
    uint32_t saves;
} CountingStorage;

static P3StorageStatus counting_load(void *user, P3SaveData *out_save)
{
    CountingStorage *storage = (CountingStorage *)user;
    storage->loads++;
    p3_save_defaults(out_save);
    return P3_STORAGE_OK;
}

static P3StorageStatus counting_save(void *user, const P3SaveData *save)
{
    CountingStorage *storage = (CountingStorage *)user;
    (void)save;
    storage->saves++;
    return P3_STORAGE_OK;
}

static void test_shell_title_menu_gameplay_pause(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init(&shell);
    EXPECT_TRUE(shell.state == P3_SHELL_BOOT);

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(strcmp(p3_shell_state_name(shell.state), "title") == 0);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
    EXPECT_TRUE(shell.menu_item == P3_MENU_START_GAME);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    EXPECT_TRUE(shell.state == P3_SHELL_PAUSE);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    EXPECT_TRUE(shell.state == P3_SHELL_PAUSE);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
}

static void test_shell_boot_loads_save_data(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3SaveData save;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);
    p3_save_defaults(&save);
    save.settings.default_tier = (uint8_t)P3_FIDELITY_MONO;
    save.settings.difficulty = 7u;
    EXPECT_TRUE(p3_scores_insert(&save.scores, 1200, "AAA"));
    EXPECT_TRUE(p3_storage_save(&storage, &save) == P3_STORAGE_OK);

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_step(&shell, input_frame(&input, 0u));

    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);
    EXPECT_TRUE(shell.save.settings.default_tier == (uint8_t)P3_FIDELITY_MONO);
    EXPECT_TRUE(shell.save.settings.difficulty == 7u);
    EXPECT_TRUE(shell.save.scores.count == 1u);
    EXPECT_TRUE(shell.game.fidelity_tier == P3_FIDELITY_MONO);
    EXPECT_TRUE(shell.game.difficulty == P3_DIFFICULTY_NORMAL);
}

static void test_shell_boot_load_statuses_keep_defaults(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3SaveData save;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init(&shell);
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_NO_SAVE);
    EXPECT_TRUE(shell.game.fidelity_tier == P3_FIDELITY_INDEXED);

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);
    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_NO_SAVE);
    EXPECT_TRUE(shell.save.scores.count == 0u);
    EXPECT_TRUE(shell.game.fidelity_tier == P3_FIDELITY_INDEXED);

    p3_save_defaults(&save);
    EXPECT_TRUE(p3_scores_insert(&save.scores, 900, "BAD"));
    EXPECT_TRUE(p3_storage_save(&storage, &save) == P3_STORAGE_OK);
    p3_storage_fake_corrupt(&fake);
    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_CORRUPT);
    EXPECT_TRUE(shell.save.scores.count == 0u);

    fake.fail_load = 1;
    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_FAILED);
    EXPECT_TRUE(shell.save.scores.count == 0u);
}

static void test_shell_boot_status_banner_renders(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3SaveData save;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);
    p3_save_defaults(&save);
    EXPECT_TRUE(p3_scores_insert(&save.scores, 1500, "OK"));
    EXPECT_TRUE(p3_storage_save(&storage, &save) == P3_STORAGE_OK);

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.boot_status_visible == 1u);
    EXPECT_TRUE(render_contains_text(&render, "BOOT LOAD ok"));

    input_frame(&input, 0u);
    p3_storage_fake_init(&fake);
    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "BOOT LOAD no_save"));

    input_frame(&input, 0u);
    p3_save_defaults(&save);
    EXPECT_TRUE(p3_scores_insert(&save.scores, 900, "BAD"));
    EXPECT_TRUE(p3_storage_save(&storage, &save) == P3_STORAGE_OK);
    p3_storage_fake_corrupt(&fake);
    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "BOOT LOAD corrupt"));
}

static void test_shell_boot_status_banner_clears(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_shell_init(&shell);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.boot_status_visible == 1u);
    EXPECT_TRUE(render_contains_text(&render, "BOOT LOAD no_save"));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SELECT));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(shell.boot_status_visible == 0u);
    EXPECT_TRUE(!render_contains_text(&render, "BOOT LOAD no_save"));

    input_frame(&input, 0u);
    p3_shell_init(&shell);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
    EXPECT_TRUE(shell.boot_status_visible == 0u);
    EXPECT_TRUE(!render_contains_text(&render, "BOOT LOAD no_save"));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(!render_contains_text(&render, "BOOT LOAD no_save"));
}

static void test_shell_boot_status_banner_clears_for_attract(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_shell_init(&shell);
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.boot_status_visible == 1u);

    for (uint32_t i = 0u; i < P3_SHELL_ATTRACT_IDLE_FRAMES; i++) {
        p3_shell_step(&shell, input_frame(&input, 0u));
    }
    EXPECT_TRUE(shell.state == P3_SHELL_ATTRACT);
    EXPECT_TRUE(shell.boot_status_visible == 0u);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(!render_contains_text(&render, "BOOT LOAD no_save"));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(!render_contains_text(&render, "BOOT LOAD no_save"));
}

static void test_shell_menu_routes(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init(&shell);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_step(&shell, input_frame(&input, 0u));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.menu_item == P3_MENU_CONTINUE_GAME);
    p3_shell_step(&shell, input_frame(&input, 0u));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.menu_item == P3_MENU_LOAD_GAME);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_SAVE_LOAD);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.menu_item == P3_MENU_HIGH_SCORES);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_HIGH_SCORES);
}

static void test_shell_continue_starts_primary_progress_without_storage_io(void)
{
    CountingStorage counting = {0u, 0u};
    P3Storage storage = {&counting, counting_load, counting_save};
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_MAIN_MENU;
    shell.menu_item = P3_MENU_CONTINUE_GAME;
    shell.save.progress.last_level_slot = 9u;
    shell.save.progress.highest_unlocked_level = 12u;
    shell.save.progress.completed_level_mask = 1u;
    shell.game.frame = 99u;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));

    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(shell.game.frame == 0u);
    EXPECT_TRUE(shell.save.progress.last_level_slot == 0u);
    EXPECT_TRUE(shell.save.progress.highest_unlocked_level == 12u);
    EXPECT_TRUE(shell.save.progress.completed_level_mask == 1u);
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);
}

static void test_shell_progress_rows_render_primary_slot(void)
{
    P3Shell shell;
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_MAIN_MENU;
    shell.menu_item = P3_MENU_CONTINUE_GAME;
    shell.save.progress.last_level_slot = 99u;
    shell.save.progress.highest_unlocked_level = 99u;
    shell.save.progress.completed_level_mask = 1u;

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "> CONTINUE L01"));
    EXPECT_TRUE(render_contains_text(&render, "PROGRESS L01"));
    EXPECT_TRUE(render_contains_text(&render, "CLEAR YES"));
    EXPECT_TRUE(!render_contains_text(&render, "L100"));

    shell.state = P3_SHELL_SAVE_LOAD;
    shell.save.progress.completed_level_mask = 0u;
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "PROGRESS L01"));
    EXPECT_TRUE(render_contains_text(&render, "CLEAR NO"));
}

static void test_shell_save_load_menu_roundtrip(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);
    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_step(&shell, input_frame(&input, 0u));

    shell.state = P3_SHELL_SAVE_LOAD;
    shell.save.settings.default_tier = (uint8_t)P3_FIDELITY_GLYPH;
    EXPECT_TRUE(p3_scores_insert(&shell.save.scores, 2500, "WIN"));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);
    EXPECT_TRUE(fake.has_save);

    shell.save.settings.default_tier = (uint8_t)P3_FIDELITY_INDEXED;
    shell.save.scores.count = 0u;
    p3_game_set_fidelity_tier(&shell.game, P3_FIDELITY_INDEXED);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.save_menu_item == P3_SAVE_MENU_LOAD);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));

    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);
    EXPECT_TRUE(shell.save.settings.default_tier == (uint8_t)P3_FIDELITY_GLYPH);
    EXPECT_TRUE(shell.save.scores.count == 1u);
    EXPECT_TRUE(shell.game.fidelity_tier == P3_FIDELITY_GLYPH);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.save_menu_item == P3_SAVE_MENU_RETRY);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.save_menu_item == P3_SAVE_MENU_CONTINUE);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
}

static void test_shell_save_load_menu_failure_status(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_SAVE_LOAD;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_FAILED);

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "> SAVE"));
    EXPECT_TRUE(render_contains_text(&render, "  LOAD"));
    EXPECT_TRUE(render_contains_text(&render, "  RETRY"));
    EXPECT_TRUE(render_contains_text(&render, "  CONTINUE"));
    EXPECT_TRUE(render_contains_text(&render, "failed"));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_UP));
    EXPECT_TRUE(shell.save_menu_item == P3_SAVE_MENU_CONTINUE);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "> CONTINUE"));
}

static void test_shell_save_load_retry_load_action(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3SaveData save;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_SAVE_LOAD;
    shell.save_menu_item = P3_SAVE_MENU_RETRY;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_SAVE_LOAD);
    EXPECT_TRUE(shell.save_retry_menu_item == P3_SAVE_MENU_LOAD);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_NO_SAVE);

    p3_save_defaults(&save);
    save.settings.default_tier = (uint8_t)P3_FIDELITY_GLYPH;
    EXPECT_TRUE(p3_storage_save(&storage, &save) == P3_STORAGE_OK);
    fake.fail_load = 1;
    shell.save_menu_item = P3_SAVE_MENU_LOAD;
    shell.save.settings.default_tier = (uint8_t)P3_FIDELITY_INDEXED;
    p3_game_set_fidelity_tier(&shell.game, P3_FIDELITY_INDEXED);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.save_retry_menu_item == P3_SAVE_MENU_LOAD);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_FAILED);
    EXPECT_TRUE(shell.save.settings.default_tier == (uint8_t)P3_FIDELITY_INDEXED);

    fake.fail_load = 0;
    p3_shell_step(&shell, input_frame(&input, 0u));
    shell.save_menu_item = P3_SAVE_MENU_RETRY;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.state == P3_SHELL_SAVE_LOAD);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);
    EXPECT_TRUE(shell.save.settings.default_tier == (uint8_t)P3_FIDELITY_GLYPH);
    EXPECT_TRUE(shell.game.fidelity_tier == P3_FIDELITY_GLYPH);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
}

static void test_shell_save_load_retry_save_action(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_SAVE_LOAD;
    shell.save.settings.default_tier = (uint8_t)P3_FIDELITY_MONO;
    fake.fail_save = 1;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_SAVE_LOAD);
    EXPECT_TRUE(shell.save_retry_menu_item == P3_SAVE_MENU_SAVE);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_FAILED);
    EXPECT_TRUE(!fake.has_save);

    fake.fail_save = 0;
    p3_shell_step(&shell, input_frame(&input, 0u));
    shell.save_menu_item = P3_SAVE_MENU_RETRY;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_SAVE_LOAD);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);
    EXPECT_TRUE(fake.has_save);
}

static void test_shell_submenus_idle_to_attract(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init(&shell);
    shell.state = P3_SHELL_SAVE_LOAD;
    shell.idle_frames = P3_SHELL_ATTRACT_IDLE_FRAMES - 1u;

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_ATTRACT);
    EXPECT_TRUE(shell.idle_frames == 0u);
    EXPECT_TRUE(shell.attract_frames == 0u);
    EXPECT_TRUE(shell.game.frame == 0u);

    p3_shell_init(&shell);
    shell.state = P3_SHELL_OPTIONS;
    shell.options_return_state = P3_SHELL_MAIN_MENU;
    shell.idle_frames = P3_SHELL_ATTRACT_IDLE_FRAMES - 1u;

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_ATTRACT);
    EXPECT_TRUE(shell.idle_frames == 0u);
    EXPECT_TRUE(shell.attract_frames == 0u);
    EXPECT_TRUE(shell.game.frame == 0u);

    p3_shell_init(&shell);
    shell.state = P3_SHELL_SAVE_LOAD;
    shell.idle_frames = P3_SHELL_ATTRACT_IDLE_FRAMES - 1u;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_SAVE_LOAD);
    EXPECT_TRUE(shell.idle_frames == 0u);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_FAILED);
}

static void test_shell_attract_timeout_and_exit(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init(&shell);
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);

    for (uint32_t i = 0; i < P3_SHELL_ATTRACT_IDLE_FRAMES; i++) {
        p3_shell_step(&shell, input_frame(&input, 0u));
    }
    EXPECT_TRUE(shell.state == P3_SHELL_ATTRACT);
    EXPECT_TRUE(shell.game.frame == 0u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_ATTRACT);
    EXPECT_TRUE(shell.attract_frames == 1u);
    EXPECT_TRUE(shell.game.frame == 1u);
    EXPECT_TRUE(shell.game.player_x == 34);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SELECT));
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(shell.idle_frames == 0u);
    EXPECT_TRUE(shell.attract_frames == 0u);
}

static void test_shell_attract_replay_loops_and_preserves_save(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    uint8_t before[P3_SAVE_MAX_BYTES];
    uint8_t after[P3_SAVE_MAX_BYTES];
    size_t before_size;
    size_t after_size;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_ATTRACT;
    shell.attract_frames = 0u;
    shell.save.settings.default_tier = (uint8_t)P3_FIDELITY_MONO;
    EXPECT_TRUE(p3_scores_insert(&shell.save.scores, 1200, "DOG"));
    p3_game_init(&shell.game);
    p3_game_set_fidelity_tier(&shell.game, P3_FIDELITY_MONO);

    before_size = p3_save_encode(&shell.save, before, sizeof(before));
    EXPECT_TRUE(before_size > 0u);

    for (uint32_t i = 0u; i < 24u; i++) {
        p3_shell_step(&shell, input_frame(&input, 0u));
    }
    EXPECT_TRUE(shell.state == P3_SHELL_ATTRACT);
    EXPECT_TRUE(shell.attract_frames == 24u);
    EXPECT_TRUE(shell.game.frame == 24u);
    EXPECT_TRUE(shell.game.player_x > 32);
    EXPECT_TRUE(shell.game.fidelity_tier == P3_FIDELITY_MONO);

    shell.attract_frames = P3_SHELL_ATTRACT_LOOP_FRAMES - 1u;
    shell.game.frame = 99u;
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.attract_frames == 0u);
    EXPECT_TRUE(shell.game.frame == 0u);
    EXPECT_TRUE(shell.game.fidelity_tier == P3_FIDELITY_MONO);

    after_size = p3_save_encode(&shell.save, after, sizeof(after));
    EXPECT_TRUE(after_size == before_size);
    EXPECT_TRUE(memcmp(before, after, before_size) == 0);
}

static void test_shell_attract_does_not_touch_storage(void)
{
    CountingStorage counting = {0u, 0u};
    P3Storage storage = {&counting, counting_load, counting_save};
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(counting.loads == 1u);
    EXPECT_TRUE(counting.saves == 0u);

    counting.loads = 0u;
    shell.state = P3_SHELL_MAIN_MENU;
    for (uint32_t i = 0u; i < P3_SHELL_ATTRACT_IDLE_FRAMES; i++) {
        p3_shell_step(&shell, input_frame(&input, 0u));
    }
    EXPECT_TRUE(shell.state == P3_SHELL_ATTRACT);

    for (uint32_t i = 0u; i < 60u; i++) {
        p3_shell_step(&shell, input_frame(&input, 0u));
    }

    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);
}

static void test_shell_render_hashes(void)
{
    P3Shell shell;
    P3RenderList title;
    P3RenderList menu;
    P3RenderList attract;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_TITLE;
    p3_shell_build_render_list(&shell, &title);
    EXPECT_TRUE(title.count >= 2u);

    shell.state = P3_SHELL_MAIN_MENU;
    shell.menu_item = P3_MENU_START_GAME;
    p3_shell_build_render_list(&shell, &menu);
    EXPECT_TRUE(menu.count >= 5u);
    EXPECT_TRUE(p3_render_list_hash(&title) != p3_render_list_hash(&menu));

    shell.state = P3_SHELL_ATTRACT;
    p3_shell_build_render_list(&shell, &attract);
    EXPECT_TRUE(p3_render_list_hash(&attract) != p3_render_list_hash(&menu));
    EXPECT_TRUE(attract.commands[attract.count - 1u].type == P3_RENDER_TEXT);
    EXPECT_TRUE(strcmp(attract.commands[attract.count - 1u].id, "ATTRACT MODE") == 0);
    EXPECT_TRUE(render_contains_text(&attract, "ATTRACT MODE"));
}

static void test_shell_high_scores_render_records(void)
{
    P3Shell shell;
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_HIGH_SCORES;
    EXPECT_TRUE(p3_scores_insert(&shell.save.scores, 1200, "AAA"));
    EXPECT_TRUE(p3_scores_insert(&shell.save.scores, 2500, "WIN"));

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "HIGH SCORES"));
    EXPECT_TRUE(render_contains_text(&render, "1 WIN 002500"));
    EXPECT_TRUE(render_contains_text(&render, "2 AAA 001200"));
    EXPECT_TRUE(!render_contains_text(&render, "NO RECORDS"));
}

static void test_shell_high_scores_render_empty(void)
{
    P3Shell shell;
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_HIGH_SCORES;

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "NO RECORDS"));
}

static void test_shell_options_cycles_fidelity(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_OPTIONS;
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_FIDELITY);
    EXPECT_TRUE(shell.game.fidelity_tier == P3_FIDELITY_INDEXED);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.game.fidelity_tier == P3_FIDELITY_GLYPH);
    EXPECT_TRUE(shell.save.settings.default_tier == (uint8_t)P3_FIDELITY_GLYPH);

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "TIER GLYPH"));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_LEFT));
    EXPECT_TRUE(shell.game.fidelity_tier == P3_FIDELITY_INDEXED);
    EXPECT_TRUE(shell.save.settings.default_tier == (uint8_t)P3_FIDELITY_INDEXED);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
}

static void test_shell_options_rows_render_and_navigate(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_OPTIONS;

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "TIER INDEXED"));
    EXPECT_TRUE(render_contains_text(&render, "SOUND ON"));
    EXPECT_TRUE(render_contains_text(&render, "JUMP CROSS"));
    EXPECT_TRUE(render_contains_text(&render, "CAM FOLLOW"));
    EXPECT_TRUE(render_contains_text(&render, "DIFF EASY"));
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_FIDELITY);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_SOUND);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_CONTROLS);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_CAMERA);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_DIFFICULTY);

    shell.save.settings.sound_muted = 1u;
    shell.save.settings.control_scheme = (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP;
    shell.save.settings.reduced_camera_motion = 1u;
    shell.save.settings.difficulty = 2u;
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "SOUND OFF"));
    EXPECT_TRUE(render_contains_text(&render, "JUMP SQUARE"));
    EXPECT_TRUE(render_contains_text(&render, "CAM LOCK"));
    EXPECT_TRUE(render_contains_text(&render, "DIFF HARD"));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_UP));
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_CAMERA);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_UP));
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_CONTROLS);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_UP));
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_SOUND);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_UP));
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_FIDELITY);
}

static void test_shell_options_returns_to_main_menu(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_MAIN_MENU;
    shell.menu_item = P3_MENU_OPTIONS;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.state == P3_SHELL_OPTIONS);
    EXPECT_TRUE(shell.options_return_state == P3_SHELL_MAIN_MENU);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_BACK));
}

static void test_shell_options_sound_mute_toggle_audio(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_OPTIONS;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.options_menu_item == P3_OPTIONS_MENU_SOUND);
    p3_shell_step(&shell, input_frame(&input, 0u));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.save.settings.sound_muted == 1u);
    EXPECT_TRUE(audio.count == 0u);
    EXPECT_TRUE(render_contains_text(&render, "SOUND OFF"));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.save.settings.sound_muted == 0u);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
    EXPECT_TRUE(render_contains_text(&render, "SOUND ON"));
}

static void test_shell_options_control_scheme_cycles(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_OPTIONS;
    shell.options_menu_item = P3_OPTIONS_MENU_CONTROLS;

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "JUMP CROSS"));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.save.settings.control_scheme == (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_MOVE));
    EXPECT_TRUE(render_contains_text(&render, "JUMP SQUARE"));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_LEFT));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.save.settings.control_scheme == (uint8_t)P3_CONTROL_SCHEME_CROSS_JUMP);
    EXPECT_TRUE(render_contains_text(&render, "JUMP CROSS"));

    shell.save.settings.control_scheme = 9u;
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "JUMP CROSS"));
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_RIGHT));
    EXPECT_TRUE(shell.save.settings.control_scheme == (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP);
}

static void test_shell_options_camera_motion_cycles(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_OPTIONS;
    shell.options_menu_item = P3_OPTIONS_MENU_CAMERA;

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "CAM FOLLOW"));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.save.settings.reduced_camera_motion == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_MOVE));
    EXPECT_TRUE(render_contains_text(&render, "CAM LOCK"));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_LEFT));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.save.settings.reduced_camera_motion == 0u);
    EXPECT_TRUE(render_contains_text(&render, "CAM FOLLOW"));

    shell.save.settings.reduced_camera_motion = 9u;
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "CAM LOCK"));
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_RIGHT));
    EXPECT_TRUE(shell.save.settings.reduced_camera_motion == 0u);
}

static void test_shell_options_difficulty_cycles(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_OPTIONS;
    shell.options_menu_item = P3_OPTIONS_MENU_DIFFICULTY;

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "DIFF EASY"));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.save.settings.difficulty == 1u);
    EXPECT_TRUE(shell.game.difficulty == P3_DIFFICULTY_NORMAL);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_MOVE));
    EXPECT_TRUE(render_contains_text(&render, "DIFF NORMAL"));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_RIGHT));
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.save.settings.difficulty == 2u);
    EXPECT_TRUE(shell.game.difficulty == P3_DIFFICULTY_HARD);
    EXPECT_TRUE(render_contains_text(&render, "DIFF HARD"));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_RIGHT));
    EXPECT_TRUE(shell.save.settings.difficulty == 0u);
    EXPECT_TRUE(shell.game.difficulty == P3_DIFFICULTY_EASY);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_LEFT));
    EXPECT_TRUE(shell.save.settings.difficulty == 2u);
    EXPECT_TRUE(shell.game.difficulty == P3_DIFFICULTY_HARD);

    shell.save.settings.difficulty = 9u;
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "DIFF NORMAL"));
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.save.settings.difficulty == 2u);
    EXPECT_TRUE(shell.game.difficulty == P3_DIFFICULTY_HARD);
}

static void test_shell_muted_suppresses_gameplay_and_attract_audio(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList shell_audio;
    P3AudioList game_audio;

    p3_shell_init(&shell);
    shell.save.settings.sound_muted = 1u;
    shell.state = P3_SHELL_GAMEPLAY;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &shell_audio);
    p3_game_build_audio_list(&shell.game, &game_audio);
    EXPECT_TRUE(shell_audio.count == 0u);
    EXPECT_TRUE(audio_contains_event(&game_audio, P3_AUDIO_SFX_JUMP));

    p3_shell_step(&shell, input_frame(&input, 0u));
    shell.state = P3_SHELL_ATTRACT;
    shell.attract_frames = 12u;
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_audio_list(&shell, &shell_audio);
    EXPECT_TRUE(shell_audio.count == 0u);
}

static void test_shell_boot_loaded_mute_suppresses_ui_audio(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3SaveData save;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);
    p3_save_defaults(&save);
    save.settings.sound_muted = 1u;
    EXPECT_TRUE(p3_storage_save(&storage, &save) == P3_STORAGE_OK);

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.save.settings.sound_muted == 1u);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
    EXPECT_TRUE(audio.count == 0u);
}

static void test_shell_sound_mute_save_load_persistence(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Shell loaded;
    P3Input input = {0u, 0u, 0u};

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_OPTIONS;
    shell.options_menu_item = P3_OPTIONS_MENU_SOUND;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_LEFT));
    EXPECT_TRUE(shell.save.settings.sound_muted == 1u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    shell.state = P3_SHELL_SAVE_LOAD;
    shell.save_menu_item = P3_SAVE_MENU_SAVE;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);
    EXPECT_TRUE(fake.has_save);

    p3_shell_init_with_storage(&loaded, &storage);
    p3_shell_step(&loaded, input_frame(&input, 0u));
    EXPECT_TRUE(loaded.state == P3_SHELL_TITLE);
    EXPECT_TRUE(loaded.save.settings.sound_muted == 1u);
}

static void test_shell_difficulty_save_load_persistence(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Shell loaded;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_OPTIONS;
    shell.options_menu_item = P3_OPTIONS_MENU_DIFFICULTY;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_LEFT));
    EXPECT_TRUE(shell.save.settings.difficulty == 2u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    shell.state = P3_SHELL_SAVE_LOAD;
    shell.save_menu_item = P3_SAVE_MENU_SAVE;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);

    p3_shell_init_with_storage(&loaded, &storage);
    p3_shell_step(&loaded, input_frame(&input, 0u));
    EXPECT_TRUE(loaded.save.settings.difficulty == 2u);
    loaded.state = P3_SHELL_OPTIONS;
    p3_shell_build_render_list(&loaded, &render);
    EXPECT_TRUE(render_contains_text(&render, "DIFF HARD"));
}

static void test_shell_control_scheme_save_load_persistence(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Shell loaded;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_OPTIONS;
    shell.options_menu_item = P3_OPTIONS_MENU_CONTROLS;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.save.settings.control_scheme == (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP);

    p3_shell_step(&shell, input_frame(&input, 0u));
    shell.state = P3_SHELL_SAVE_LOAD;
    shell.save_menu_item = P3_SAVE_MENU_SAVE;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);

    p3_shell_init_with_storage(&loaded, &storage);
    p3_shell_step(&loaded, input_frame(&input, 0u));
    EXPECT_TRUE(loaded.save.settings.control_scheme == (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP);
    loaded.state = P3_SHELL_OPTIONS;
    p3_shell_build_render_list(&loaded, &render);
    EXPECT_TRUE(render_contains_text(&render, "JUMP SQUARE"));
}

static void test_shell_camera_motion_save_load_persistence(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Shell loaded;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_OPTIONS;
    shell.options_menu_item = P3_OPTIONS_MENU_CAMERA;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.save.settings.reduced_camera_motion == 1u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    shell.state = P3_SHELL_SAVE_LOAD;
    shell.save_menu_item = P3_SAVE_MENU_SAVE;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);

    p3_shell_init_with_storage(&loaded, &storage);
    p3_shell_step(&loaded, input_frame(&input, 0u));
    EXPECT_TRUE(loaded.save.settings.reduced_camera_motion == 1u);
    loaded.state = P3_SHELL_OPTIONS;
    p3_shell_build_render_list(&loaded, &render);
    EXPECT_TRUE(render_contains_text(&render, "CAM LOCK"));
}

static void test_shell_camera_motion_applies_to_current_game(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    int16_t player_x;
    int16_t player_y;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.width_tiles = 64u;
    level.spawn_x = 40u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 64u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 64u;
    level.tile_spans[0].kind = 0u;

    p3_shell_init(&shell);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_MAIN_MENU;
    shell.menu_item = P3_MENU_START_GAME;
    shell.save.settings.reduced_camera_motion = 1u;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(shell.game.reduced_camera_motion == 1u);
    EXPECT_TRUE(shell.game.player_x == 640);
    EXPECT_TRUE(shell.game.camera_x == 0);

    player_x = shell.game.player_x;
    player_y = shell.game.player_y;
    p3_shell_step(&shell, input_frame(&input, 0u));
    shell.state = P3_SHELL_OPTIONS;
    shell.options_menu_item = P3_OPTIONS_MENU_CAMERA;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.save.settings.reduced_camera_motion == 0u);
    EXPECT_TRUE(shell.game.reduced_camera_motion == 0u);
    EXPECT_TRUE(shell.game.camera_x == 520);
    EXPECT_TRUE(shell.game.player_x == player_x);
    EXPECT_TRUE(shell.game.player_y == player_y);
}

static void test_shell_control_scheme_maps_gameplay_jump(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_GAMEPLAY;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SQUARE));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.game.player_on_ground == 1u);
    EXPECT_TRUE(shell.game.player_y == P3_PLAYER_GROUND_Y);
    EXPECT_TRUE(audio.count == 0u);

    p3_shell_init(&shell);
    shell.state = P3_SHELL_GAMEPLAY;
    shell.save.settings.control_scheme = (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.game.player_on_ground == 1u);
    EXPECT_TRUE(shell.game.player_y == P3_PLAYER_GROUND_Y);
    EXPECT_TRUE(audio.count == 0u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SQUARE));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.game.player_on_ground == 0u);
    EXPECT_TRUE(shell.game.player_y < P3_PLAYER_GROUND_Y);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_JUMP));

    p3_shell_init(&shell);
    shell.state = P3_SHELL_TITLE;
    shell.save.settings.control_scheme = (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
}

static void test_shell_sound_mute_does_not_affect_gameplay_or_render_hash(void)
{
    P3Shell audible;
    P3Shell muted;
    P3Input audible_input = {0u, 0u, 0u};
    P3Input muted_input = {0u, 0u, 0u};
    P3AudioList audible_audio;
    P3AudioList muted_audio;
    P3RenderList audible_render;
    P3RenderList muted_render;

    p3_shell_init(&audible);
    p3_shell_init(&muted);
    audible.state = P3_SHELL_GAMEPLAY;
    muted.state = P3_SHELL_GAMEPLAY;
    muted.save.settings.sound_muted = 1u;

    p3_shell_step(&audible, input_frame(&audible_input, P3_BUTTON_CROSS | P3_BUTTON_RIGHT));
    p3_shell_step(&muted, input_frame(&muted_input, P3_BUTTON_CROSS | P3_BUTTON_RIGHT));
    p3_shell_build_audio_list(&audible, &audible_audio);
    p3_shell_build_audio_list(&muted, &muted_audio);
    p3_shell_build_render_list(&audible, &audible_render);
    p3_shell_build_render_list(&muted, &muted_render);

    EXPECT_TRUE(audible_audio.count > 0u);
    EXPECT_TRUE(muted_audio.count == 0u);
    EXPECT_TRUE(p3_game_state_hash(&audible.game) == p3_game_state_hash(&muted.game));
    EXPECT_TRUE(p3_render_list_hash(&audible_render) == p3_render_list_hash(&muted_render));
}

static void test_shell_difficulty_applies_to_gameplay_hash(void)
{
    P3Shell easy;
    P3Shell hard;
    P3Input easy_input = {0u, 0u, 0u};
    P3Input hard_input = {0u, 0u, 0u};

    p3_shell_init(&easy);
    p3_shell_init(&hard);
    easy.save.settings.difficulty = 0u;
    hard.save.settings.difficulty = 2u;
    easy.state = P3_SHELL_MAIN_MENU;
    hard.state = P3_SHELL_MAIN_MENU;
    easy.menu_item = P3_MENU_START_GAME;
    hard.menu_item = P3_MENU_START_GAME;

    p3_shell_step(&easy, input_frame(&easy_input, P3_BUTTON_CROSS));
    p3_shell_step(&hard, input_frame(&hard_input, P3_BUTTON_CROSS));
    EXPECT_TRUE(easy.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(hard.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(easy.game.difficulty == P3_DIFFICULTY_EASY);
    EXPECT_TRUE(hard.game.difficulty == P3_DIFFICULTY_HARD);

    p3_shell_step(&easy, input_frame(&easy_input, 0u));
    p3_shell_step(&hard, input_frame(&hard_input, 0u));
    p3_shell_step(&easy, input_frame(&easy_input, P3_BUTTON_CROSS | P3_BUTTON_RIGHT));
    p3_shell_step(&hard, input_frame(&hard_input, P3_BUTTON_CROSS | P3_BUTTON_RIGHT));

    EXPECT_TRUE(p3_game_state_hash(&easy.game) != p3_game_state_hash(&hard.game));
}

static void test_shell_debug_overlay_toggle_does_not_stop_gameplay(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3DebugStats stats = {123456u, 7u, 0x42u};

    p3_shell_init(&shell);
    shell.state = P3_SHELL_GAMEPLAY;
    EXPECT_TRUE(shell.debug_overlay_enabled == 0u);

    p3_shell_set_debug_stats(&shell, &stats);
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SELECT | P3_BUTTON_RIGHT));
    EXPECT_TRUE(shell.debug_overlay_enabled == 1u);
    EXPECT_TRUE(shell.game.frame == 1u);
    EXPECT_TRUE(shell.game.player_x == 34);
    EXPECT_TRUE(shell.debug_stats.memory_high_water_bytes == 123456u);
    EXPECT_TRUE(shell.debug_stats.vram_pages_used == 7u);
    EXPECT_TRUE(shell.debug_stats.last_fatal_code == 0x42u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SELECT));
    EXPECT_TRUE(shell.debug_overlay_enabled == 0u);
    EXPECT_TRUE(shell.game.frame == 3u);

    p3_shell_set_debug_stats(&shell, 0);
    EXPECT_TRUE(shell.debug_stats.memory_high_water_bytes == 0u);
    EXPECT_TRUE(shell.debug_stats.vram_pages_used == 0u);
    EXPECT_TRUE(shell.debug_stats.last_fatal_code == 0u);
}

static void test_shell_debug_overlay_render_hash_path(void)
{
    P3Shell shell;
    P3RenderList normal;
    P3RenderList overlay;
    P3DebugStats stats = {123456u, 7u, 0x42u};

    p3_shell_init(&shell);
    shell.state = P3_SHELL_GAMEPLAY;
    shell.game.frame = 5u;
    p3_shell_build_render_list(&shell, &normal);
    EXPECT_TRUE(normal.count == 32u);
    EXPECT_TRUE(!render_contains_text(&normal, "DBG F000005 C032"));

    p3_shell_set_debug_stats(&shell, &stats);
    shell.debug_overlay_enabled = 1u;
    p3_shell_build_render_list(&shell, &overlay);
    EXPECT_TRUE(overlay.overflowed == 0u);
    EXPECT_TRUE(overlay.count == normal.count + 4u);
    EXPECT_TRUE(p3_render_list_hash(&overlay) != p3_render_list_hash(&normal));
    EXPECT_TRUE(render_contains_text(&overlay, "DBG F000005 C032"));
    EXPECT_TRUE(render_contains_text(&overlay, "TIER INDEXED CAM0000"));
    EXPECT_TRUE(render_contains_text(&overlay, "MEM123456 VR007"));
    EXPECT_TRUE(render_contains_text(&overlay, "FATAL0042"));
    EXPECT_TRUE(overlay.commands[normal.count].type == P3_RENDER_TEXT);
    EXPECT_TRUE(strcmp(overlay.commands[normal.count].id, "DBG F000005 C032") == 0);
}

static void test_shell_start_game_uses_installed_level(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);

    p3_shell_init(&shell);
    p3_shell_set_level(&shell, &level);
    EXPECT_TRUE(shell.level == &level);

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));

    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(shell.game.level == &level);
    EXPECT_TRUE(shell.game.player_x == 16);
    EXPECT_TRUE(shell.game.player_y == 32);

    p3_shell_set_level(&shell, 0);
    EXPECT_TRUE(shell.level == 0);
    EXPECT_TRUE(shell.game.level == 0);
}

static void make_goal_at_spawn_level(TestLevelPayloads *payloads, P3Level *level)
{
    build_test_level_payloads(payloads);
    EXPECT_TRUE(p3_level_parse_chunks(level, &payloads->chunks) == P3_LEVEL_OK);
    level->spawn_x = 1u;
    level->spawn_y = 2u;
    level->goal_x = 1u;
    level->goal_y = 2u;
    level->entity_count = 0u;
    level->tile_span_count = 1u;
    level->tile_cell_count = 6u;
    level->tile_spans[0].x = 0u;
    level->tile_spans[0].y = 3u;
    level->tile_spans[0].len = 6u;
    level->tile_spans[0].kind = 0u;
}

static void test_shell_goal_completion_routes_to_run_complete(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;
    CountingStorage counting = {0u, 0u};
    P3Storage storage = {&counting, counting_load, counting_save};
    const P3ScoreEntry *entry;

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_GAMEPLAY;
    shell.game.score = 1234u;

    p3_shell_step(&shell, input_frame(&input, 0u));

    EXPECT_TRUE(shell.state == P3_SHELL_NAME_ENTRY);
    EXPECT_TRUE(strcmp(p3_shell_state_name(shell.state), "name_entry") == 0);
    EXPECT_TRUE(shell.completed_score == 1234);
    EXPECT_TRUE(shell.completed_frame == shell.game.completion_frame);
    EXPECT_TRUE(shell.completed_ranked == 1u);
    EXPECT_TRUE(shell.completed_rank == 1u);
    EXPECT_TRUE(strcmp(shell.name_entry, "RUN") == 0);
    EXPECT_TRUE(shell.name_entry_cursor == 0u);
    EXPECT_TRUE(shell.save.scores.count == 0u);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "ENTER INITIALS"));
    EXPECT_TRUE(render_contains_text(&render, "SCORE 001234"));
    EXPECT_TRUE(render_contains_text(&render, "RANK 01"));
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(strcmp(p3_shell_state_name(shell.state), "run_complete") == 0);
    EXPECT_TRUE(shell.save.scores.count == 1u);
    entry = p3_scores_entry(&shell.save.scores, 0u);
    EXPECT_TRUE(entry != 0);
    if (entry != 0) {
        EXPECT_TRUE(entry->value == 1234);
        EXPECT_TRUE(strcmp(entry->name, "RUN") == 0);
    }
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(shell.save.scores.count == 1u);

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "RUN COMPLETE"));
    EXPECT_TRUE(render_contains_text(&render, "SCORE 001234"));
    EXPECT_TRUE(render_contains_text(&render, "FRAME 000000"));
    EXPECT_TRUE(render_contains_text(&render, "RANK 01"));
    EXPECT_TRUE(render_contains_text(&render, "SQUARE SAVE"));
    EXPECT_TRUE(render_contains_text(&render, "CROSS SCORES"));
    EXPECT_TRUE(render_contains_text(&render, "START RETRY"));
    EXPECT_TRUE(render_contains_text(&render, "CIRCLE TITLE"));
    EXPECT_TRUE(!render_contains_text(&render, "HIGH SCORES"));
    EXPECT_TRUE(!render_contains_text(&render, "SAVE ok"));
    EXPECT_TRUE(!render_contains_text(&render, "SAVE failed"));
}

static void test_shell_name_entry_prompt_rendering(void)
{
    P3Shell shell;
    P3RenderList render;

    p3_shell_init(&shell);
    EXPECT_TRUE(strcmp(shell.name_entry, "RUN") == 0);
    EXPECT_TRUE(shell.name_entry_cursor == 0u);

    shell.state = P3_SHELL_NAME_ENTRY;
    shell.completed_score = 321;
    shell.completed_rank = 2u;
    shell.name_entry_cursor = 1u;

    p3_shell_build_render_list(&shell, &render);

    EXPECT_TRUE(strcmp(p3_shell_state_name(shell.state), "name_entry") == 0);
    EXPECT_TRUE(render_contains_text(&render, "ENTER INITIALS"));
    EXPECT_TRUE(render_contains_text(&render, "SCORE 000321"));
    EXPECT_TRUE(render_contains_text(&render, "RANK 02"));
    EXPECT_TRUE(render_contains_text(&render, "R U N"));
    EXPECT_TRUE(render_contains_text(&render, "  ^  "));
    EXPECT_TRUE(render_contains_text(&render, "CROSS OK"));
    EXPECT_TRUE(render_contains_text(&render, "CIRCLE RUN"));
    EXPECT_TRUE(!render_contains_text(&render, "RUN COMPLETE"));
}

static void test_shell_name_entry_controls_confirm_score(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    CountingStorage counting = {0u, 0u};
    P3Storage storage = {&counting, counting_load, counting_save};
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    const P3ScoreEntry *entry;

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_GAMEPLAY;
    shell.game.score = 1357u;

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_NAME_ENTRY);
    EXPECT_TRUE(shell.save.scores.count == 0u);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_UP));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(strcmp(shell.name_entry, "SUN") == 0);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_MOVE));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_RIGHT));
    EXPECT_TRUE(shell.name_entry_cursor == 1u);
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(strcmp(shell.name_entry, "STN") == 0);
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_RIGHT));
    EXPECT_TRUE(shell.name_entry_cursor == 2u);
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_UP));
    EXPECT_TRUE(strcmp(shell.name_entry, "STO") == 0);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    p3_shell_build_audio_list(&shell, &audio);

    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(shell.completed_ranked == 1u);
    EXPECT_TRUE(shell.completed_rank == 1u);
    EXPECT_TRUE(shell.save.scores.count == 1u);
    entry = p3_scores_entry(&shell.save.scores, 0u);
    EXPECT_TRUE(entry != 0);
    if (entry != 0) {
        EXPECT_TRUE(entry->value == 1357);
        EXPECT_TRUE(strcmp(entry->name, "STO") == 0);
    }
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
}

static void test_shell_name_entry_circle_skip_uses_default_initials(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    const P3ScoreEntry *entry;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_NAME_ENTRY;
    shell.completed_score = 999;
    shell.completed_ranked = 1u;
    shell.completed_rank = 1u;
    shell.name_entry[0] = 'S';
    shell.name_entry[1] = 'T';
    shell.name_entry[2] = 'O';
    shell.name_entry[3] = '\0';

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    p3_shell_build_audio_list(&shell, &audio);

    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(shell.save.scores.count == 1u);
    entry = p3_scores_entry(&shell.save.scores, 0u);
    EXPECT_TRUE(entry != 0);
    if (entry != 0) {
        EXPECT_TRUE(entry->value == 999);
        EXPECT_TRUE(strcmp(entry->name, "RUN") == 0);
    }
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_BACK));
}

static void test_shell_name_entry_cursor_and_letter_wrap(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init(&shell);
    shell.state = P3_SHELL_NAME_ENTRY;
    shell.completed_score = 100;
    shell.completed_ranked = 1u;
    shell.completed_rank = 1u;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_LEFT));
    EXPECT_TRUE(shell.name_entry_cursor == 2u);
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(strcmp(shell.name_entry, "RUM") == 0);
    shell.name_entry[2] = 'A';
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(strcmp(shell.name_entry, "RUZ") == 0);
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_UP));
    EXPECT_TRUE(strcmp(shell.name_entry, "RUA") == 0);
}

static void test_shell_progress_updates_on_start_and_completion(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    CountingStorage counting = {0u, 0u};
    P3Storage storage = {&counting, counting_load, counting_save};
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_MAIN_MENU;
    shell.menu_item = P3_MENU_START_GAME;
    shell.save.progress.last_level_slot = 7u;
    shell.save.progress.highest_unlocked_level = 0u;
    shell.save.progress.completed_level_mask = 0u;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(shell.save.progress.last_level_slot == 0u);
    EXPECT_TRUE(shell.save.progress.highest_unlocked_level == 0u);
    EXPECT_TRUE(shell.save.progress.completed_level_mask == 0u);
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_NAME_ENTRY);
    EXPECT_TRUE(shell.save.progress.last_level_slot == 0u);
    EXPECT_TRUE(shell.save.progress.highest_unlocked_level == 0u);
    EXPECT_TRUE(shell.save.progress.completed_level_mask == 1u);
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);
}

static void test_shell_progress_persists_through_explicit_save_load(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Shell loaded_shell;
    P3Input input = {0u, 0u, 0u};

    make_goal_at_spawn_level(&payloads, &level);
    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_GAMEPLAY;
    shell.game.score = 555u;

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_NAME_ENTRY);
    EXPECT_TRUE(shell.save.progress.completed_level_mask == 1u);
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SQUARE));
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);
    EXPECT_TRUE(fake.has_save);

    p3_shell_init_with_storage(&loaded_shell, &storage);
    p3_shell_step(&loaded_shell, input_frame(&input, 0u));
    EXPECT_TRUE(loaded_shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(p3_shell_last_storage_status(&loaded_shell) == P3_STORAGE_OK);
    EXPECT_TRUE(loaded_shell.save.progress.last_level_slot == 0u);
    EXPECT_TRUE(loaded_shell.save.progress.highest_unlocked_level == 0u);
    EXPECT_TRUE(loaded_shell.save.progress.completed_level_mask == 1u);
    EXPECT_TRUE(loaded_shell.save.scores.count == 1u);
}

static void test_shell_goal_completion_clamps_score(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    const P3ScoreEntry *entry;

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init(&shell);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_GAMEPLAY;
    shell.game.score = UINT32_MAX;

    p3_shell_step(&shell, input_frame(&input, 0u));

    EXPECT_TRUE(shell.state == P3_SHELL_NAME_ENTRY);
    EXPECT_TRUE(shell.completed_score == 2147483647);
    EXPECT_TRUE(shell.save.scores.count == 0u);
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    entry = p3_scores_entry(&shell.save.scores, 0u);
    EXPECT_TRUE(entry != 0);
    if (entry != 0) {
        EXPECT_TRUE(entry->value == 2147483647);
    }
}

static void test_shell_completion_actions_route_and_audio(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Shell scores_shell;
    P3Shell retry_shell;
    P3Shell title_shell;
    P3Shell muted_shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    CountingStorage counting = {0u, 0u};
    P3Storage storage = {&counting, counting_load, counting_save};

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init_with_storage(&scores_shell, &storage);
    scores_shell.state = P3_SHELL_RUN_COMPLETE;
    p3_shell_step(&scores_shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&scores_shell, &audio);
    EXPECT_TRUE(scores_shell.state == P3_SHELL_HIGH_SCORES);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);

    input_frame(&input, 0u);
    p3_shell_init_with_storage(&retry_shell, &storage);
    p3_shell_set_level(&retry_shell, &level);
    retry_shell.state = P3_SHELL_RUN_COMPLETE;
    retry_shell.game.frame = 77u;
    retry_shell.game.score = 4321u;
    retry_shell.game.goal_reached = 1u;
    p3_shell_step(&retry_shell, input_frame(&input, P3_BUTTON_START));
    p3_shell_build_audio_list(&retry_shell, &audio);
    EXPECT_TRUE(retry_shell.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(retry_shell.game.level == &level);
    EXPECT_TRUE(retry_shell.game.frame == 0u);
    EXPECT_TRUE(retry_shell.game.score == 0u);
    EXPECT_TRUE(retry_shell.game.goal_reached == 0u);
    EXPECT_TRUE(retry_shell.game.player_x == 16);
    EXPECT_TRUE(retry_shell.game.player_y == 32);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);

    input_frame(&input, 0u);
    p3_shell_init_with_storage(&title_shell, &storage);
    title_shell.state = P3_SHELL_RUN_COMPLETE;
    title_shell.menu_item = P3_MENU_OPTIONS;
    p3_shell_step(&title_shell, input_frame(&input, P3_BUTTON_CIRCLE));
    p3_shell_build_audio_list(&title_shell, &audio);
    EXPECT_TRUE(title_shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(title_shell.menu_item == P3_MENU_START_GAME);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_BACK));
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);

    input_frame(&input, 0u);
    p3_shell_init(&muted_shell);
    muted_shell.state = P3_SHELL_RUN_COMPLETE;
    muted_shell.save.settings.sound_muted = 1u;
    p3_shell_step(&muted_shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&muted_shell, &audio);
    EXPECT_TRUE(muted_shell.state == P3_SHELL_HIGH_SCORES);
    EXPECT_TRUE(audio.count == 0u);
}

static void test_shell_completion_save_prompt_rendering(void)
{
    P3Shell shell;
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_RUN_COMPLETE;
    shell.completed_score = 321;
    shell.completed_frame = 12u;
    shell.storage_status = P3_STORAGE_OK;

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "RUN COMPLETE"));
    EXPECT_TRUE(render_contains_text(&render, "RANK --"));
    EXPECT_TRUE(render_contains_text(&render, "SQUARE SAVE"));
    EXPECT_TRUE(!render_contains_text(&render, "SAVE ok"));

    shell.completion_save_attempted = 1u;
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "SAVE ok"));

    shell.storage_status = P3_STORAGE_FAILED;
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "SAVE failed"));
}

static void test_shell_completion_save_action_persists_score(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    P3RenderList render;
    P3SaveData loaded;

    make_goal_at_spawn_level(&payloads, &level);
    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_GAMEPLAY;
    shell.game.score = 2468u;

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_NAME_ENTRY);
    EXPECT_TRUE(fake.has_save == 0);
    EXPECT_TRUE(shell.completion_save_attempted == 0u);
    EXPECT_TRUE(shell.save.scores.count == 0u);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(shell.save.scores.count == 1u);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SQUARE));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);

    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(shell.completion_save_attempted == 1u);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);
    EXPECT_TRUE(fake.has_save);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
    EXPECT_TRUE(render_contains_text(&render, "SAVE ok"));
    EXPECT_TRUE(p3_storage_load(&storage, &loaded) == P3_STORAGE_OK);
    EXPECT_TRUE(loaded.scores.count == 1u);
    if (loaded.scores.count == 1u) {
        const P3ScoreEntry *entry = p3_scores_entry(&loaded.scores, 0u);
        EXPECT_TRUE(entry != 0);
        if (entry != 0) {
            EXPECT_TRUE(entry->value == 2468);
            EXPECT_TRUE(strcmp(entry->name, "RUN") == 0);
        }
    }
}

static void test_shell_completion_save_action_failure_paths(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Shell no_storage_shell;
    P3Shell muted_shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    P3RenderList render;

    p3_storage_fake_init(&fake);
    fake.fail_save = 1;
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_RUN_COMPLETE;
    EXPECT_TRUE(p3_scores_insert(&shell.save.scores, 111, "RUN"));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SQUARE));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(shell.completion_save_attempted == 1u);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_FAILED);
    EXPECT_TRUE(fake.has_save == 0);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
    EXPECT_TRUE(render_contains_text(&render, "SAVE failed"));

    input_frame(&input, 0u);
    p3_shell_init(&no_storage_shell);
    no_storage_shell.state = P3_SHELL_RUN_COMPLETE;
    p3_shell_step(&no_storage_shell, input_frame(&input, P3_BUTTON_SQUARE));
    p3_shell_build_render_list(&no_storage_shell, &render);
    EXPECT_TRUE(no_storage_shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(no_storage_shell.completion_save_attempted == 1u);
    EXPECT_TRUE(p3_shell_last_storage_status(&no_storage_shell) == P3_STORAGE_FAILED);
    EXPECT_TRUE(render_contains_text(&render, "SAVE failed"));

    input_frame(&input, 0u);
    p3_shell_init(&muted_shell);
    muted_shell.state = P3_SHELL_RUN_COMPLETE;
    muted_shell.save.settings.sound_muted = 1u;
    p3_shell_step(&muted_shell, input_frame(&input, P3_BUTTON_SQUARE));
    p3_shell_build_audio_list(&muted_shell, &audio);
    EXPECT_TRUE(muted_shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(muted_shell.completion_save_attempted == 1u);
    EXPECT_TRUE(audio.count == 0u);
}

static void test_shell_completion_determinism_and_idle(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList first_render;
    P3RenderList second_render;
    P3AudioList first_audio;
    P3AudioList second_audio;
    uint32_t first_hash;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_RUN_COMPLETE;
    shell.completed_score = 777;
    shell.completed_frame = 42u;

    p3_shell_build_render_list(&shell, &first_render);
    p3_shell_build_render_list(&shell, &second_render);
    first_hash = p3_render_list_hash(&first_render);
    EXPECT_TRUE(first_hash == p3_render_list_hash(&second_render));
    EXPECT_TRUE(render_contains_text(&first_render, "SCORE 000777"));
    EXPECT_TRUE(render_contains_text(&first_render, "FRAME 000042"));
    EXPECT_TRUE(render_contains_text(&first_render, "RANK --"));

    shell.idle_frames = P3_SHELL_ATTRACT_IDLE_FRAMES - 1u;
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(shell.idle_frames == 0u);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &first_audio);
    p3_shell_build_audio_list(&shell, &second_audio);
    EXPECT_TRUE(p3_audio_list_hash(&first_audio) == p3_audio_list_hash(&second_audio));
    EXPECT_TRUE(audio_contains_event(&first_audio, P3_AUDIO_SFX_UI_CONFIRM));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_audio_list(&shell, &first_audio);
    EXPECT_TRUE(first_audio.count == 0u);
}

static void test_shell_completion_save_prompt_clears_between_runs(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init(&shell);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_RUN_COMPLETE;
    shell.completion_save_attempted = 1u;
    shell.storage_status = P3_STORAGE_FAILED;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(shell.completion_save_attempted == 0u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_NAME_ENTRY);
    EXPECT_TRUE(shell.completion_save_attempted == 0u);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(!render_contains_text(&render, "SAVE failed"));
    EXPECT_TRUE(!render_contains_text(&render, "SAVE ok"));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(shell.completion_save_attempted == 0u);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(!render_contains_text(&render, "SAVE failed"));
    EXPECT_TRUE(!render_contains_text(&render, "SAVE ok"));
}

static void test_shell_completion_rank_feedback(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;
    const P3ScoreEntry *entry;

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init(&shell);
    p3_shell_set_level(&shell, &level);
    EXPECT_TRUE(p3_scores_insert(&shell.save.scores, 3000, "AAA"));
    EXPECT_TRUE(p3_scores_insert(&shell.save.scores, 1000, "BBB"));
    shell.state = P3_SHELL_GAMEPLAY;
    shell.game.score = 2000u;

    p3_shell_step(&shell, input_frame(&input, 0u));

    EXPECT_TRUE(shell.state == P3_SHELL_NAME_ENTRY);
    EXPECT_TRUE(shell.completed_ranked == 1u);
    EXPECT_TRUE(shell.completed_rank == 2u);
    EXPECT_TRUE(shell.save.scores.count == 2u);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "RANK 02"));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(shell.save.scores.count == 3u);
    entry = p3_scores_entry(&shell.save.scores, 1u);
    EXPECT_TRUE(entry != 0);
    if (entry != 0) {
        EXPECT_TRUE(entry->value == 2000);
        EXPECT_TRUE(strcmp(entry->name, "RUN") == 0);
    }
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "RANK 02"));
    EXPECT_TRUE(render_contains_text(&render, "CIRCLE TITLE"));
}

static void test_shell_completion_unranked_full_table(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init(&shell);
    p3_shell_set_level(&shell, &level);
    for (uint32_t i = 0u; i < P3_SCORE_CAPACITY; i++) {
        EXPECT_TRUE(p3_scores_insert(&shell.save.scores, 1000 + (int32_t)i, "TOP"));
    }
    shell.state = P3_SHELL_GAMEPLAY;
    shell.game.score = 1u;

    p3_shell_step(&shell, input_frame(&input, 0u));

    EXPECT_TRUE(shell.state == P3_SHELL_RUN_COMPLETE);
    EXPECT_TRUE(shell.completed_ranked == 0u);
    EXPECT_TRUE(shell.completed_rank == 0u);
    EXPECT_TRUE(shell.save.scores.count == P3_SCORE_CAPACITY);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "RANK --"));
}

static void test_shell_attract_goal_does_not_insert_score(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init(&shell);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_ATTRACT;
    shell.attract_frames = 0u;
    shell.game.score = 999u;
    shell.save.progress.last_level_slot = 4u;
    shell.save.progress.highest_unlocked_level = 6u;
    shell.save.progress.completed_level_mask = 0x10u;

    p3_shell_step(&shell, input_frame(&input, 0u));

    EXPECT_TRUE(shell.state == P3_SHELL_ATTRACT);
    EXPECT_TRUE(shell.game.goal_reached == 1u);
    EXPECT_TRUE(shell.save.scores.count == 0u);
    EXPECT_TRUE(shell.save.progress.last_level_slot == 4u);
    EXPECT_TRUE(shell.save.progress.highest_unlocked_level == 6u);
    EXPECT_TRUE(shell.save.progress.completed_level_mask == 0x10u);
}

static void test_shell_audio_forwards_gameplay_jump(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_GAMEPLAY;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);

    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_JUMP));
}

static void test_shell_audio_forwards_goal_before_completion(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init(&shell);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_GAMEPLAY;

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_audio_list(&shell, &audio);

    EXPECT_TRUE(shell.state == P3_SHELL_NAME_ENTRY);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_GOAL));
}

static void test_shell_audio_forwards_attract_replay_jump(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_ATTRACT;
    shell.attract_frames = 12u;

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_audio_list(&shell, &audio);

    EXPECT_TRUE(shell.state == P3_SHELL_ATTRACT);
    EXPECT_TRUE(shell.attract_frames == 13u);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_JUMP));
}

static void test_shell_ui_audio_menu_move_confirm_back_and_idle(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    p3_shell_init(&shell);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(audio.count == 0u);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(audio.count == 0u);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.menu_item == P3_MENU_CONTINUE_GAME);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_MOVE));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_BACK));
}

static void test_shell_ui_audio_save_load_action_and_options(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_SAVE_LOAD;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_FAILED);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.save_menu_item == P3_SAVE_MENU_LOAD);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_MOVE));

    p3_shell_step(&shell, input_frame(&input, 0u));
    shell.state = P3_SHELL_OPTIONS;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_BACK));
}

static void test_shell_ui_audio_pause_resume(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_GAMEPLAY;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.state == P3_SHELL_PAUSE);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
}

static void test_shell_pause_restart_action(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    CountingStorage counting = {0u, 0u};
    P3Storage storage = {&counting, counting_load, counting_save};
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_PAUSE;
    shell.game.frame = 77u;
    shell.game.score = 555u;
    shell.game.goal_reached = 1u;
    shell.completed_ranked = 1u;
    shell.completed_rank = 3u;
    shell.completion_save_attempted = 1u;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);

    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(shell.game.level == &level);
    EXPECT_TRUE(shell.game.frame == 0u);
    EXPECT_TRUE(shell.game.score == 0u);
    EXPECT_TRUE(shell.game.goal_reached == 0u);
    EXPECT_TRUE(shell.game.player_x == 16);
    EXPECT_TRUE(shell.game.player_y == 32);
    EXPECT_TRUE(shell.completed_ranked == 0u);
    EXPECT_TRUE(shell.completed_rank == 0u);
    EXPECT_TRUE(shell.completion_save_attempted == 0u);
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
}

static void test_shell_pause_options_return_path(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    CountingStorage counting = {0u, 0u};
    P3Storage storage = {&counting, counting_load, counting_save};
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    P3RenderList render;

    make_goal_at_spawn_level(&payloads, &level);

    p3_shell_init_with_storage(&shell, &storage);
    p3_shell_set_level(&shell, &level);
    shell.state = P3_SHELL_PAUSE;
    shell.game.frame = 44u;
    shell.game.score = 222u;
    shell.game.player_x = 99;
    shell.game.player_y = 88;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_TRIANGLE));
    p3_shell_build_audio_list(&shell, &audio);
    EXPECT_TRUE(shell.state == P3_SHELL_OPTIONS);
    EXPECT_TRUE(shell.options_return_state == P3_SHELL_PAUSE);
    EXPECT_TRUE(shell.game.frame == 44u);
    EXPECT_TRUE(shell.game.score == 222u);
    EXPECT_TRUE(shell.game.player_x == 99);
    EXPECT_TRUE(shell.game.player_y == 88);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));

    shell.idle_frames = P3_SHELL_ATTRACT_IDLE_FRAMES - 1u;
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_OPTIONS);
    EXPECT_TRUE(shell.idle_frames == 0u);
    EXPECT_TRUE(shell.attract_frames == 0u);
    EXPECT_TRUE(shell.game.frame == 44u);
    EXPECT_TRUE(shell.game.score == 222u);
    EXPECT_TRUE(shell.game.player_x == 99);
    EXPECT_TRUE(shell.game.player_y == 88);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_OPTIONS);
    EXPECT_TRUE(shell.game.frame == 44u);
    EXPECT_TRUE(shell.save.settings.default_tier == (uint8_t)P3_FIDELITY_GLYPH);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.state == P3_SHELL_PAUSE);
    EXPECT_TRUE(shell.game.frame == 44u);
    EXPECT_TRUE(shell.game.score == 222u);
    EXPECT_TRUE(shell.game.player_x == 99);
    EXPECT_TRUE(shell.game.player_y == 88);
    EXPECT_TRUE(counting.loads == 0u);
    EXPECT_TRUE(counting.saves == 0u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_BACK));
    EXPECT_TRUE(render_contains_text(&render, "TRIANGLE OPTIONS"));
    EXPECT_TRUE(render_contains_text(&render, "SQUARE SAVE"));
}

static void test_shell_pause_save_prompt_rendering(void)
{
    P3Shell shell;
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_PAUSE;

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "PAUSED"));
    EXPECT_TRUE(render_contains_text(&render, "START RESUME"));
    EXPECT_TRUE(render_contains_text(&render, "CROSS RESTART"));
    EXPECT_TRUE(render_contains_text(&render, "TRIANGLE OPTIONS"));
    EXPECT_TRUE(render_contains_text(&render, "SQUARE SAVE"));
    EXPECT_TRUE(render_contains_text(&render, "CIRCLE TITLE"));
    EXPECT_TRUE(!render_contains_text(&render, "SAVE ok"));
    EXPECT_TRUE(!render_contains_text(&render, "SAVE failed"));

    shell.pause_save_attempted = 1u;
    shell.storage_status = P3_STORAGE_OK;
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "SAVE ok"));

    shell.storage_status = P3_STORAGE_FAILED;
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render_contains_text(&render, "SAVE failed"));
}

static void test_shell_pause_save_action_persists_without_resuming(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    P3RenderList render;
    P3SaveData loaded;

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_PAUSE;
    shell.save.settings.default_tier = (uint8_t)P3_FIDELITY_MONO;
    shell.save.settings.difficulty = 2u;
    EXPECT_TRUE(p3_scores_insert(&shell.save.scores, 4242, "DOG"));
    shell.game.frame = 33u;
    shell.game.score = 777u;
    shell.game.player_x = 101;
    shell.game.player_y = 144;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SQUARE));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);

    EXPECT_TRUE(shell.state == P3_SHELL_PAUSE);
    EXPECT_TRUE(shell.pause_save_attempted == 1u);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_OK);
    EXPECT_TRUE(fake.has_save);
    EXPECT_TRUE(shell.game.frame == 33u);
    EXPECT_TRUE(shell.game.score == 777u);
    EXPECT_TRUE(shell.game.player_x == 101);
    EXPECT_TRUE(shell.game.player_y == 144);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
    EXPECT_TRUE(render_contains_text(&render, "SAVE ok"));
    EXPECT_TRUE(p3_storage_load(&storage, &loaded) == P3_STORAGE_OK);
    EXPECT_TRUE(loaded.settings.default_tier == (uint8_t)P3_FIDELITY_MONO);
    EXPECT_TRUE(loaded.settings.difficulty == 2u);
    EXPECT_TRUE(loaded.scores.count == 1u);
    if (loaded.scores.count == 1u) {
        const P3ScoreEntry *entry = p3_scores_entry(&loaded.scores, 0u);
        EXPECT_TRUE(entry != 0);
        if (entry != 0) {
            EXPECT_TRUE(entry->value == 4242);
            EXPECT_TRUE(strcmp(entry->name, "DOG") == 0);
        }
    }
}

static void test_shell_pause_save_action_failure_paths(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Shell no_storage_shell;
    P3Shell muted_shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    P3RenderList render;

    p3_storage_fake_init(&fake);
    fake.fail_save = 1;
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_PAUSE;
    shell.game.frame = 55u;
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SQUARE));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(shell.state == P3_SHELL_PAUSE);
    EXPECT_TRUE(shell.pause_save_attempted == 1u);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_FAILED);
    EXPECT_TRUE(fake.has_save == 0);
    EXPECT_TRUE(shell.game.frame == 55u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
    EXPECT_TRUE(render_contains_text(&render, "SAVE failed"));

    input_frame(&input, 0u);
    p3_shell_init(&no_storage_shell);
    no_storage_shell.state = P3_SHELL_PAUSE;
    p3_shell_step(&no_storage_shell, input_frame(&input, P3_BUTTON_SQUARE));
    p3_shell_build_render_list(&no_storage_shell, &render);
    EXPECT_TRUE(no_storage_shell.state == P3_SHELL_PAUSE);
    EXPECT_TRUE(no_storage_shell.pause_save_attempted == 1u);
    EXPECT_TRUE(p3_shell_last_storage_status(&no_storage_shell) == P3_STORAGE_FAILED);
    EXPECT_TRUE(render_contains_text(&render, "SAVE failed"));

    input_frame(&input, 0u);
    p3_shell_init(&muted_shell);
    muted_shell.state = P3_SHELL_PAUSE;
    muted_shell.save.settings.sound_muted = 1u;
    p3_shell_step(&muted_shell, input_frame(&input, P3_BUTTON_SQUARE));
    p3_shell_build_audio_list(&muted_shell, &audio);
    EXPECT_TRUE(muted_shell.state == P3_SHELL_PAUSE);
    EXPECT_TRUE(muted_shell.pause_save_attempted == 1u);
    EXPECT_TRUE(audio.count == 0u);
}

static void test_shell_pause_save_prompt_clears_on_reentry(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_PAUSE;
    shell.pause_save_attempted = 1u;
    shell.storage_status = P3_STORAGE_FAILED;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(shell.pause_save_attempted == 1u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    EXPECT_TRUE(shell.state == P3_SHELL_PAUSE);
    EXPECT_TRUE(shell.pause_save_attempted == 0u);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(!render_contains_text(&render, "SAVE failed"));
    EXPECT_TRUE(!render_contains_text(&render, "SAVE ok"));
}

static void test_shell_audio_read_clear_and_held_edges(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList first;
    P3AudioList second;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_MAIN_MENU;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    p3_shell_build_audio_list(&shell, &first);
    p3_shell_build_audio_list(&shell, &second);
    p3_shell_build_audio_list(&shell, 0);
    EXPECT_TRUE(first.count == 1u);
    EXPECT_TRUE(p3_audio_list_hash(&first) == p3_audio_list_hash(&second));
    EXPECT_TRUE(audio_contains_event(&first, P3_AUDIO_SFX_UI_MOVE));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    p3_shell_build_audio_list(&shell, &first);
    EXPECT_TRUE(first.count == 0u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_build_audio_list(&shell, &first);
    EXPECT_TRUE(first.count == 0u);

    p3_shell_build_audio_list(0, &first);
    EXPECT_TRUE(first.count == 0u);
}

static void test_shell_audio_does_not_affect_render_or_game_hash(void)
{
    P3Shell shell;
    P3RenderList before_render;
    P3RenderList after_render;
    uint32_t before_game_hash;
    uint32_t after_game_hash;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_GAMEPLAY;
    shell.game.frame = 7u;

    p3_shell_build_render_list(&shell, &before_render);
    before_game_hash = p3_game_state_hash(&shell.game);
    EXPECT_TRUE(p3_audio_push_sfx(&shell.audio, "manual", 100u, 4));
    p3_shell_build_render_list(&shell, &after_render);
    after_game_hash = p3_game_state_hash(&shell.game);

    EXPECT_TRUE(p3_render_list_hash(&before_render) == p3_render_list_hash(&after_render));
    EXPECT_TRUE(before_game_hash == after_game_hash);
}

static void test_shell_audio_debug_overlay_toggle_stays_silent(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    p3_shell_init(&shell);
    shell.state = P3_SHELL_GAMEPLAY;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SELECT));
    p3_shell_build_audio_list(&shell, &audio);

    EXPECT_TRUE(shell.debug_overlay_enabled == 1u);
    EXPECT_TRUE(audio.count == 0u);
}

static void test_shell_audio_storage_failure_path_is_cosmetic(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;
    P3RenderList render;

    p3_storage_fake_init(&fake);
    fake.fail_save = 1;
    storage = p3_storage_fake_as_storage(&fake);

    p3_shell_init_with_storage(&shell, &storage);
    shell.state = P3_SHELL_SAVE_LOAD;

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_build_audio_list(&shell, &audio);
    p3_shell_build_render_list(&shell, &render);

    EXPECT_TRUE(shell.state == P3_SHELL_SAVE_LOAD);
    EXPECT_TRUE(p3_shell_last_storage_status(&shell) == P3_STORAGE_FAILED);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_UI_CONFIRM));
    EXPECT_TRUE(render_contains_text(&render, "failed"));
}

static void test_shell_vertical_slice_flow(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    p3_shell_init(&shell);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);
    EXPECT_TRUE(shell.game.frame == 0u);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_RIGHT));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_RIGHT | P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.game.frame == 3u);
    EXPECT_TRUE(shell.game.player_x == 36);
    EXPECT_TRUE(shell.game.player_y == 182);

    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render.count == 32u);
    EXPECT_TRUE(render.commands[render.count - 1u].type == P3_RENDER_SPRITE);
    EXPECT_TRUE(render.commands[render.count - 1u].x == 36);
    EXPECT_TRUE(render.commands[render.count - 1u].y == 182);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    EXPECT_TRUE(shell.state == P3_SHELL_PAUSE);
    EXPECT_TRUE(shell.game.frame == 3u);
    p3_shell_build_render_list(&shell, &render);
    EXPECT_TRUE(render.count == 39u);
    EXPECT_TRUE(render.commands[render.count - 1u].type == P3_RENDER_TEXT);
    EXPECT_TRUE(strcmp(render.commands[render.count - 1u].id, "CIRCLE TITLE") == 0);
    EXPECT_TRUE(render_contains_text(&render, "PAUSED"));
    EXPECT_TRUE(render_contains_text(&render, "START RESUME"));
    EXPECT_TRUE(render_contains_text(&render, "CROSS RESTART"));
    EXPECT_TRUE(render_contains_text(&render, "TRIANGLE OPTIONS"));
    EXPECT_TRUE(render_contains_text(&render, "SQUARE SAVE"));
    EXPECT_TRUE(render_contains_text(&render, "CIRCLE TITLE"));

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
}

static void test_scores_higher_better_stable_ties(void)
{
    P3ScoreTable table;
    const P3ScoreEntry *entry;
    uint32_t rank = 99u;

    p3_scores_init(&table, P3_SCORE_HIGHER_BETTER);
    EXPECT_TRUE(p3_scores_insert_rank(&table, 100, "AAA", &rank));
    EXPECT_TRUE(rank == 1u);
    EXPECT_TRUE(p3_scores_insert_rank(&table, 200, "BBB", &rank));
    EXPECT_TRUE(rank == 1u);
    EXPECT_TRUE(p3_scores_insert_rank(&table, 100, "CCC", &rank));
    EXPECT_TRUE(rank == 3u);
    EXPECT_TRUE(table.count == 3u);

    entry = p3_scores_entry(&table, 0u);
    EXPECT_TRUE(entry != 0 && entry->value == 200 && strcmp(entry->name, "BBB") == 0);
    entry = p3_scores_entry(&table, 1u);
    EXPECT_TRUE(entry != 0 && entry->value == 100 && strcmp(entry->name, "AAA") == 0);
    entry = p3_scores_entry(&table, 2u);
    EXPECT_TRUE(entry != 0 && entry->value == 100 && strcmp(entry->name, "CCC") == 0);
    EXPECT_TRUE(p3_scores_entry(&table, 3u) == 0);
}

static void test_scores_capacity_and_lower_better(void)
{
    P3ScoreTable table;
    const P3ScoreEntry *entry;
    uint32_t rank = 99u;

    p3_scores_init(&table, P3_SCORE_LOWER_BETTER);
    for (int32_t i = 0; i < (int32_t)P3_SCORE_CAPACITY; i++) {
        EXPECT_TRUE(p3_scores_insert(&table, 1000 + i, "DOG"));
    }
    EXPECT_TRUE(table.count == P3_SCORE_CAPACITY);
    EXPECT_TRUE(!p3_scores_insert_rank(&table, 5000, "BAD", &rank));
    EXPECT_TRUE(rank == 0u);
    EXPECT_TRUE(p3_scores_insert_rank(&table, 500, "WIN", &rank));
    EXPECT_TRUE(rank == 1u);
    EXPECT_TRUE(table.count == P3_SCORE_CAPACITY);

    entry = p3_scores_entry(&table, 0u);
    EXPECT_TRUE(entry != 0 && entry->value == 500 && strcmp(entry->name, "WIN") == 0);
    entry = p3_scores_entry(&table, P3_SCORE_CAPACITY - 1u);
    EXPECT_TRUE(entry != 0 && entry->value == 1008);
}

static void test_save_roundtrip_and_crc(void)
{
    P3SaveData save;
    P3SaveData loaded;
    uint8_t bytes[P3_SAVE_MAX_BYTES];
    size_t size;

    p3_save_defaults(&save);
    EXPECT_TRUE(save.settings.control_scheme == (uint8_t)P3_CONTROL_SCHEME_CROSS_JUMP);
    EXPECT_TRUE(save.settings.reduced_camera_motion == 0u);
    EXPECT_TRUE(save.progress.last_level_slot == 0u);
    EXPECT_TRUE(save.progress.highest_unlocked_level == 0u);
    EXPECT_TRUE(save.progress.completed_level_mask == 0u);
    size = p3_save_encode(&save, bytes, sizeof(bytes));
    EXPECT_TRUE(size > 0u);
    EXPECT_TRUE(p3_save_decode(&loaded, bytes, size) == P3_SAVE_OK);
    EXPECT_TRUE(loaded.settings.control_scheme == (uint8_t)P3_CONTROL_SCHEME_CROSS_JUMP);
    EXPECT_TRUE(loaded.settings.reduced_camera_motion == 0u);
    EXPECT_TRUE(loaded.progress.completed_level_mask == 0u);

    save.settings.sound_muted = 1u;
    save.settings.default_tier = 2u;
    save.settings.difficulty = 3u;
    save.settings.control_scheme = (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP;
    save.settings.reduced_camera_motion = 1u;
    save.progress.last_level_slot = 3u;
    save.progress.highest_unlocked_level = 4u;
    save.progress.completed_level_mask = 0x15u;
    EXPECT_TRUE(p3_scores_insert(&save.scores, 1200, "DOG"));
    EXPECT_TRUE(p3_scores_insert(&save.scores, 900, "CAT"));

    size = p3_save_encode(&save, bytes, sizeof(bytes));
    EXPECT_TRUE(size > 0u);
    EXPECT_TRUE(p3_save_decode(&loaded, bytes, size) == P3_SAVE_OK);
    EXPECT_TRUE(loaded.settings.sound_muted == 1u);
    EXPECT_TRUE(loaded.settings.default_tier == 2u);
    EXPECT_TRUE(loaded.settings.difficulty == 3u);
    EXPECT_TRUE(loaded.settings.control_scheme == (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP);
    EXPECT_TRUE(loaded.settings.reduced_camera_motion == 1u);
    EXPECT_TRUE(loaded.progress.last_level_slot == 3u);
    EXPECT_TRUE(loaded.progress.highest_unlocked_level == 4u);
    EXPECT_TRUE(loaded.progress.completed_level_mask == 0x15u);
    EXPECT_TRUE(loaded.scores.count == 2u);
    EXPECT_TRUE(loaded.scores.entries[0].value == 1200);
    EXPECT_TRUE(strcmp(loaded.scores.entries[0].name, "DOG") == 0);
    EXPECT_TRUE(loaded.scores.entries[1].value == 900);

    bytes[10] ^= 0x80u;
    EXPECT_TRUE(p3_save_decode(&loaded, bytes, size) == P3_SAVE_INVALID);
}

static size_t make_legacy_save_bytes(uint8_t *bytes, size_t capacity)
{
    uint8_t *p;
    uint32_t payload_len = 8u + 12u;
    uint32_t total = 8u + payload_len + 4u;
    uint32_t crc;

    if (capacity < total) {
        return 0u;
    }

    memset(bytes, 0, capacity);
    bytes[0] = 'P';
    bytes[1] = '3';
    bytes[2] = 'S';
    bytes[3] = 'V';
    write_test_u16(&bytes[4], (uint16_t)P3_SAVE_VERSION);
    write_test_u16(&bytes[6], (uint16_t)payload_len);

    p = &bytes[8];
    *p++ = 1u;
    *p++ = 2u;
    *p++ = 2u;
    *p++ = (uint8_t)P3_SCORE_HIGHER_BETTER;
    *p++ = 1u;
    *p++ = (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP;
    *p++ = 1u;
    *p++ = 0u;
    write_test_u32(p, 777u);
    p += 4;
    write_test_u32(p, 5u);
    p += 4;
    memcpy(p, "OLD", 4u);
    p += 4;

    crc = test_crc32_bytes(bytes, 8u + payload_len);
    write_test_u32(p, crc);
    return total;
}

static void test_save_legacy_payload_defaults_progress(void)
{
    P3SaveData loaded;
    uint8_t bytes[P3_SAVE_MAX_BYTES];
    size_t size = make_legacy_save_bytes(bytes, sizeof(bytes));

    EXPECT_TRUE(size > 0u);
    EXPECT_TRUE(p3_save_decode(&loaded, bytes, size) == P3_SAVE_OK);
    EXPECT_TRUE(loaded.settings.sound_muted == 1u);
    EXPECT_TRUE(loaded.settings.default_tier == 2u);
    EXPECT_TRUE(loaded.settings.difficulty == 2u);
    EXPECT_TRUE(loaded.settings.control_scheme == (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP);
    EXPECT_TRUE(loaded.settings.reduced_camera_motion == 1u);
    EXPECT_TRUE(loaded.progress.last_level_slot == 0u);
    EXPECT_TRUE(loaded.progress.highest_unlocked_level == 0u);
    EXPECT_TRUE(loaded.progress.completed_level_mask == 0u);
    EXPECT_TRUE(loaded.scores.count == 1u);
    EXPECT_TRUE(loaded.scores.entries[0].value == 777);
    EXPECT_TRUE(strcmp(loaded.scores.entries[0].name, "OLD") == 0);
}

static void test_save_progress_budget_and_bad_fixed_length(void)
{
    P3SaveData save;
    P3SaveData loaded;
    uint8_t bytes[P3_SAVE_MAX_BYTES];
    size_t size;
    uint16_t bad_payload_len;
    uint32_t crc;

    p3_save_defaults(&save);
    save.progress.last_level_slot = 9u;
    save.progress.highest_unlocked_level = 10u;
    save.progress.completed_level_mask = 0xFFFFFFFFu;
    for (uint32_t i = 0u; i < P3_SCORE_CAPACITY; i++) {
        EXPECT_TRUE(p3_scores_insert(&save.scores, (int32_t)(1000u + i), "MAX"));
    }

    size = p3_save_encode(&save, bytes, sizeof(bytes));
    EXPECT_TRUE(size > 0u);
    EXPECT_TRUE(size <= P3_SAVE_MAX_BYTES);
    EXPECT_TRUE(p3_save_decode(&loaded, bytes, size) == P3_SAVE_OK);
    EXPECT_TRUE(loaded.progress.last_level_slot == 9u);
    EXPECT_TRUE(loaded.progress.highest_unlocked_level == 10u);
    EXPECT_TRUE(loaded.progress.completed_level_mask == 0xFFFFFFFFu);
    EXPECT_TRUE(loaded.scores.count == P3_SCORE_CAPACITY);

    bad_payload_len = 17u;
    memset(bytes, 0, sizeof(bytes));
    bytes[0] = 'P';
    bytes[1] = '3';
    bytes[2] = 'S';
    bytes[3] = 'V';
    write_test_u16(&bytes[4], (uint16_t)P3_SAVE_VERSION);
    write_test_u16(&bytes[6], bad_payload_len);
    bytes[8] = 0u;
    crc = test_crc32_bytes(bytes, 8u + bad_payload_len);
    write_test_u32(&bytes[8u + bad_payload_len], crc);
    EXPECT_TRUE(p3_save_decode(&loaded, bytes, 8u + bad_payload_len + 4u) == P3_SAVE_INVALID);
}

static void test_save_rejects_bad_inputs(void)
{
    P3SaveData save;
    uint8_t bytes[P3_SAVE_MAX_BYTES];
    size_t size;

    p3_save_defaults(&save);
    size = p3_save_encode(&save, bytes, sizeof(bytes));
    EXPECT_TRUE(size > 0u);
    EXPECT_TRUE(p3_save_decode(&save, bytes, 3u) == P3_SAVE_TOO_SMALL);

    bytes[0] = 'X';
    EXPECT_TRUE(p3_save_decode(&save, bytes, size) == P3_SAVE_INVALID);
}

static void test_storage_fake_statuses(void)
{
    P3StorageFake fake;
    P3Storage storage;
    P3SaveData save;
    P3SaveData loaded;

    p3_storage_fake_init(&fake);
    storage = p3_storage_fake_as_storage(&fake);
    p3_save_defaults(&save);
    save.settings.default_tier = 3u;

    EXPECT_TRUE(p3_storage_load(&storage, &loaded) == P3_STORAGE_NO_SAVE);
    EXPECT_TRUE(strcmp(p3_storage_status_name(P3_STORAGE_NO_SAVE), "no_save") == 0);
    EXPECT_TRUE(strcmp(p3_storage_status_name(P3_STORAGE_NO_CARD), "no_card") == 0);
    EXPECT_TRUE(strcmp(p3_storage_status_name(P3_STORAGE_FULL), "full") == 0);

    EXPECT_TRUE(p3_storage_save(&storage, &save) == P3_STORAGE_OK);
    EXPECT_TRUE(p3_storage_load(&storage, &loaded) == P3_STORAGE_OK);
    EXPECT_TRUE(loaded.settings.default_tier == 3u);

    p3_storage_fake_corrupt(&fake);
    EXPECT_TRUE(p3_storage_load(&storage, &loaded) == P3_STORAGE_CORRUPT);

    fake.fail_load = 1;
    EXPECT_TRUE(p3_storage_load(&storage, &loaded) == P3_STORAGE_FAILED);
    fake.fail_load = 0;
    fake.fail_save = 1;
    EXPECT_TRUE(p3_storage_save(&storage, &save) == P3_STORAGE_FAILED);
}

static void test_render_list_hash_and_capacity(void)
{
    P3RenderList a;
    P3RenderList b;

    p3_render_list_init(&a);
    p3_render_list_init(&b);

    EXPECT_TRUE(p3_render_push_clear(&a, 0x0000u));
    EXPECT_TRUE(p3_render_push_text(&a, 8, 16, "PSPSPS", 0x7FFFu));
    EXPECT_TRUE(p3_render_push_sprite(&a, 100, 120, "munchii", 0u));

    EXPECT_TRUE(p3_render_push_clear(&b, 0x0000u));
    EXPECT_TRUE(p3_render_push_text(&b, 8, 16, "PSPSPS", 0x7FFFu));
    EXPECT_TRUE(p3_render_push_sprite(&b, 100, 120, "munchii", 0u));

    EXPECT_TRUE(a.count == 3u);
    EXPECT_TRUE(p3_render_list_hash(&a) == p3_render_list_hash(&b));

    EXPECT_TRUE(p3_render_push_rect(&b, 0, 0, 16, 16, 0x001Fu));
    EXPECT_TRUE(p3_render_list_hash(&a) != p3_render_list_hash(&b));

    p3_render_list_init(&a);
    for (uint32_t i = 0u; i < P3_RENDER_CAPACITY; i++) {
        EXPECT_TRUE(p3_render_push_tile(&a, (int16_t)i, 0, "ground", 0u));
    }
    EXPECT_TRUE(!p3_render_push_tile(&a, 0, 0, "overflow", 0u));
    EXPECT_TRUE(a.overflowed == 1u);
}

static void test_audio_list_hash_and_capacity(void)
{
    P3AudioList a;
    P3AudioList b;

    p3_audio_list_init(&a);
    p3_audio_list_init(&b);
    EXPECT_TRUE(a.count == 0u);
    EXPECT_TRUE(a.overflowed == 0u);
    EXPECT_TRUE(p3_audio_list_hash(&a) == p3_audio_list_hash(&b));

    EXPECT_TRUE(p3_audio_push_sfx(&a, "jump", P3_AUDIO_VOLUME_MAX, -12));
    EXPECT_TRUE(a.count == 1u);
    EXPECT_TRUE(a.events[0].type == P3_AUDIO_SFX);
    EXPECT_TRUE(a.events[0].volume == P3_AUDIO_VOLUME_MAX);
    EXPECT_TRUE(a.events[0].pan == -12);
    EXPECT_TRUE(strcmp(a.events[0].id, "jump") == 0);
    EXPECT_TRUE(p3_audio_list_hash(&a) != p3_audio_list_hash(&b));

    p3_audio_list_init(&a);
    for (uint32_t i = 0u; i < P3_AUDIO_CAPACITY; i++) {
        EXPECT_TRUE(p3_audio_push_sfx(&a, "tick", 120u, 0));
    }
    EXPECT_TRUE(!p3_audio_push_sfx(&a, "overflow", 120u, 0));
    EXPECT_TRUE(a.count == P3_AUDIO_CAPACITY);
    EXPECT_TRUE(a.overflowed == 1u);

    p3_audio_list_init(&a);
    EXPECT_TRUE(p3_audio_push_sfx(&a, "abcdefghijklmnopqrstuvwxyz0123456789", 1u, 0));
    EXPECT_TRUE(strlen(a.events[0].id) == P3_AUDIO_ID_LEN);
}

static void test_audio_sfx_slot_mapping(void)
{
    static const struct {
        const char *id;
        uint8_t slot;
    } cases[] = {
        {P3_AUDIO_SFX_UI_MOVE, P3_AUDIO_SFX_SLOT_UI_MOVE},
        {P3_AUDIO_SFX_UI_CONFIRM, P3_AUDIO_SFX_SLOT_UI_CONFIRM},
        {P3_AUDIO_SFX_UI_BACK, P3_AUDIO_SFX_SLOT_UI_BACK},
        {P3_AUDIO_SFX_JUMP, P3_AUDIO_SFX_SLOT_JUMP},
        {P3_AUDIO_SFX_PICKUP, P3_AUDIO_SFX_SLOT_PICKUP},
        {P3_AUDIO_SFX_STOMP, P3_AUDIO_SFX_SLOT_STOMP},
        {P3_AUDIO_SFX_RESPAWN, P3_AUDIO_SFX_SLOT_RESPAWN},
        {P3_AUDIO_SFX_GOAL, P3_AUDIO_SFX_SLOT_GOAL},
        {P3_AUDIO_SFX_OOPS_1950S, P3_AUDIO_SFX_SLOT_OOPS_1950S},
        {P3_AUDIO_SFX_OOPS_1980S, P3_AUDIO_SFX_SLOT_OOPS_1980S},
        {P3_AUDIO_SFX_OOPS_2000S, P3_AUDIO_SFX_SLOT_OOPS_2000S},
        {P3_AUDIO_SFX_OOPS_MODERN, P3_AUDIO_SFX_SLOT_OOPS_MODERN},
        {P3_AUDIO_SFX_GOOD_BOY_1950S, P3_AUDIO_SFX_SLOT_GOOD_BOY_1950S},
        {P3_AUDIO_SFX_GOOD_BOY_1980S, P3_AUDIO_SFX_SLOT_GOOD_BOY_1980S},
        {P3_AUDIO_SFX_GOOD_BOY_2000S, P3_AUDIO_SFX_SLOT_GOOD_BOY_2000S},
        {P3_AUDIO_SFX_GOOD_BOY_MODERN, P3_AUDIO_SFX_SLOT_GOOD_BOY_MODERN},
    };

    EXPECT_TRUE(P3_AUDIO_SFX_SLOT_COUNT == 16u);
    for (uint32_t i = 0u; i < (uint32_t)(sizeof(cases) / sizeof(cases[0])); i++) {
        EXPECT_TRUE(p3_audio_sfx_slot_for_id(cases[i].id) == cases[i].slot);
        EXPECT_TRUE(strcmp(p3_audio_sfx_id_for_slot(cases[i].slot), cases[i].id) == 0);
    }
    EXPECT_TRUE(p3_audio_sfx_slot_for_id("not_a_sound") == P3_AUDIO_SFX_SLOT_INVALID);
    EXPECT_TRUE(p3_audio_sfx_slot_for_id(0) == P3_AUDIO_SFX_SLOT_INVALID);
    EXPECT_TRUE(p3_audio_sfx_id_for_slot(P3_AUDIO_SFX_SLOT_INVALID) == 0);
    EXPECT_TRUE(p3_audio_sfx_id_for_slot(P3_AUDIO_SFX_SLOT_COUNT) == 0);
}

static void test_game_audio_list_copy_and_step_clear(void)
{
    P3Game game;
    P3AudioList audio;
    P3Input input = {0u, 0u, 0u};

    p3_game_init(&game);
    p3_game_build_audio_list(&game, &audio);
    EXPECT_TRUE(audio.count == 0u);

    EXPECT_TRUE(p3_audio_push_sfx(&game.audio, "manual", 200u, 5));
    p3_game_build_audio_list(&game, &audio);
    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(strcmp(audio.events[0].id, "manual") == 0);

    p3_game_step(&game, input_frame(&input, 0u));
    p3_game_build_audio_list(&game, &audio);
    EXPECT_TRUE(audio.count == 0u);

    p3_game_build_audio_list(0, &audio);
    EXPECT_TRUE(audio.count == 0u);
}

static void test_game_render_tiny_scene_commands(void)
{
    P3Game game;
    P3RenderList render;

    p3_game_init(&game);
    p3_game_build_render_list(&game, &render);

    EXPECT_TRUE(render.overflowed == 0u);
    EXPECT_TRUE(render.count == 32u);
    EXPECT_TRUE(render.commands[0].type == P3_RENDER_CLEAR);
    EXPECT_TRUE(render.commands[1].type == P3_RENDER_RECT);
    EXPECT_TRUE(render.commands[1].x == 0);
    EXPECT_TRUE(render.commands[1].y == 0);
    EXPECT_TRUE(render.commands[1].w == P3_SCREEN_W);
    EXPECT_TRUE(render.commands[1].h == P3_HUD_H);
    EXPECT_TRUE(render.commands[render.count - 1u].type == P3_RENDER_SPRITE);
    EXPECT_TRUE(strcmp(render.commands[render.count - 1u].id, "munchii") == 0);
    EXPECT_TRUE(p3_render_list_hash(&render) == 1901655288u);
    EXPECT_TRUE(p3_game_state_hash(&game) == 3408906972u);
}

static void test_game_level_camera_bounds(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.width_tiles = 64u;
    level.spawn_x = 40u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 64u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 64u;
    level.tile_spans[0].kind = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.player_x == 640);
    EXPECT_TRUE(game.camera_x == 520);

    for (uint32_t i = 0u; i < 400u; i++) {
        p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));
    }
    EXPECT_TRUE(game.player_x == 1008);
    EXPECT_TRUE(game.camera_x == 704);

    p3_game_set_level(&game, 0);
    EXPECT_TRUE(game.camera_x == 0);
    EXPECT_TRUE(game.camera_y == 0);
}

static void test_game_reduced_camera_motion_locks_loaded_camera(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game follow;
    P3Game locked;
    P3Input follow_input = {0u, 0u, 0u};
    P3Input locked_input = {0u, 0u, 0u};
    P3RenderList follow_render;
    P3RenderList locked_render;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.width_tiles = 64u;
    level.spawn_x = 40u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 64u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 64u;
    level.tile_spans[0].kind = 0u;

    p3_game_init(&follow);
    p3_game_init(&locked);
    p3_game_set_level(&follow, &level);
    p3_game_set_level(&locked, &level);
    p3_game_set_reduced_camera_motion(&locked, 1u);

    EXPECT_TRUE(follow.player_x == locked.player_x);
    EXPECT_TRUE(follow.player_y == locked.player_y);
    EXPECT_TRUE(follow.camera_x == 520);
    EXPECT_TRUE(locked.camera_x == 0);
    EXPECT_TRUE(p3_game_state_hash(&follow) != p3_game_state_hash(&locked));

    p3_game_build_render_list(&follow, &follow_render);
    p3_game_build_render_list(&locked, &locked_render);
    EXPECT_TRUE(p3_render_list_hash(&follow_render) != p3_render_list_hash(&locked_render));

    p3_game_step(&follow, input_frame(&follow_input, P3_BUTTON_RIGHT));
    p3_game_step(&locked, input_frame(&locked_input, P3_BUTTON_RIGHT));
    EXPECT_TRUE(follow.player_x == locked.player_x);
    EXPECT_TRUE(follow.player_y == locked.player_y);
    EXPECT_TRUE(follow.camera_x > 0);
    EXPECT_TRUE(locked.camera_x == 0);

    p3_game_set_reduced_camera_motion(&locked, 0u);
    EXPECT_TRUE(locked.camera_x == follow.camera_x);

    p3_game_set_level(&locked, 0);
    EXPECT_TRUE(locked.camera_x == 0);
    EXPECT_TRUE(locked.camera_y == 0);
}

static void test_game_render_loaded_level_commands(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.level == &level);
    EXPECT_TRUE(game.player_x == 16);
    EXPECT_TRUE(game.player_y == 32);

    p3_game_build_render_list(&game, &render);
    EXPECT_TRUE(render.overflowed == 0u);
    EXPECT_TRUE(render.count == 13u);
    EXPECT_TRUE(render_contains_command(&render, P3_RENDER_TILE, "brick"));
    EXPECT_TRUE(render_contains_command(&render, P3_RENDER_SPRITE, "flag"));
    EXPECT_TRUE(render_contains_command(&render, P3_RENDER_SPRITE, "checkpoint"));
    EXPECT_TRUE(render_contains_command(&render, P3_RENDER_SPRITE, "swooper"));
    EXPECT_TRUE(render.commands[render.count - 1u].type == P3_RENDER_SPRITE);
    EXPECT_TRUE(strcmp(render.commands[render.count - 1u].id, "munchii") == 0);
    EXPECT_TRUE(render.commands[render.count - 1u].x == 16);
    EXPECT_TRUE(render.commands[render.count - 1u].y == 32);

    p3_game_set_level(&game, 0);
    EXPECT_TRUE(game.level == 0);
}

static void test_game_render_loaded_level_camera_viewport(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.width_tiles = 64u;
    level.spawn_x = 40u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 64u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 64u;
    level.tile_spans[0].kind = 0u;
    level.entity_count = 1u;
    level.entities[0].x = 45u;
    level.entities[0].y = 2u;
    level.entities[0].kind = 1u;
    level.entities[0].prop_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.camera_x == 520);

    p3_game_build_render_list(&game, &render);
    EXPECT_TRUE(render.overflowed == 0u);
    EXPECT_TRUE(render.count == 26u);
    EXPECT_TRUE(render_contains_command(&render, P3_RENDER_TILE, "ground"));
    EXPECT_TRUE(render_contains_command(&render, P3_RENDER_SPRITE, "swooper"));
    EXPECT_TRUE(render.commands[3].type == P3_RENDER_TILE);
    EXPECT_TRUE(render.commands[3].x == -8);
    EXPECT_TRUE(render.commands[render.count - 2u].type == P3_RENDER_SPRITE);
    EXPECT_TRUE(strcmp(render.commands[render.count - 2u].id, "swooper") == 0);
    EXPECT_TRUE(render.commands[render.count - 2u].x == 200);
    EXPECT_TRUE(render.commands[render.count - 1u].type == P3_RENDER_SPRITE);
    EXPECT_TRUE(strcmp(render.commands[render.count - 1u].id, "munchii") == 0);
    EXPECT_TRUE(render.commands[render.count - 1u].x == P3_CAMERA_TARGET_X);
}

static void test_game_render_loaded_goal_camera_position(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *flag = 0;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.width_tiles = 64u;
    level.spawn_x = 40u;
    level.goal_x = 45u;
    level.goal_y = 2u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 64u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 64u;
    level.tile_spans[0].kind = 0u;
    level.entity_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.camera_x == 520);

    p3_game_build_render_list(&game, &render);
    for (uint32_t i = 0u; i < render.count; i++) {
        if (render.commands[i].type == P3_RENDER_SPRITE &&
            strcmp(render.commands[i].id, "flag") == 0) {
            flag = &render.commands[i];
            break;
        }
    }

    EXPECT_TRUE(flag != 0);
    if (flag != 0) {
        EXPECT_TRUE(flag->x == 200);
        EXPECT_TRUE(flag->y == 32);
    }
}

static void test_game_render_loaded_checkpoint_markers(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;
    const P3RenderCommand *checkpoint;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 2u;
    level.checkpoint_count = 1u;
    level.checkpoints[0].x = 2u;
    level.checkpoints[0].y = 2u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 6u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_build_render_list(&game, &render);
    checkpoint = render_find_command(&render, P3_RENDER_SPRITE, "checkpoint");

    EXPECT_TRUE(checkpoint != 0);
    if (checkpoint != 0) {
        EXPECT_TRUE(checkpoint->x == 32);
        EXPECT_TRUE(checkpoint->y == 32);
    }
    EXPECT_TRUE(!render_contains_command(&render, P3_RENDER_SPRITE, "checkpoint_active"));

    p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));
    p3_game_build_render_list(&game, &render);

    EXPECT_TRUE(!render_contains_command(&render, P3_RENDER_SPRITE, "checkpoint"));
    checkpoint = render_find_command(&render, P3_RENDER_SPRITE, "checkpoint_active");
    EXPECT_TRUE(checkpoint != 0);
    if (checkpoint != 0) {
        EXPECT_TRUE(checkpoint->x == 32);
        EXPECT_TRUE(checkpoint->y == 32);
    }
}

static void test_game_render_loaded_checkpoint_camera_position(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *checkpoint;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.width_tiles = 64u;
    level.spawn_x = 40u;
    level.checkpoint_count = 1u;
    level.checkpoints[0].x = 45u;
    level.checkpoints[0].y = 2u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 64u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 64u;
    level.tile_spans[0].kind = 0u;
    level.entity_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.camera_x == 520);

    p3_game_build_render_list(&game, &render);
    checkpoint = render_find_command(&render, P3_RENDER_SPRITE, "checkpoint");

    EXPECT_TRUE(checkpoint != 0);
    if (checkpoint != 0) {
        EXPECT_TRUE(checkpoint->x == 200);
        EXPECT_TRUE(checkpoint->y == 32);
    }
}

static void test_game_loaded_level_floor_collision(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 0u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 4u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 5u;
    level.tile_spans[0].len = 4u;
    level.tile_spans[0].kind = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.player_on_ground == 0u);

    for (uint32_t i = 0u; i < 20u; i++) {
        p3_game_step(&game, input_frame(&input, 0u));
    }

    EXPECT_TRUE(game.player_on_ground == 1u);
    EXPECT_TRUE(game.player_y == 64);
    EXPECT_TRUE(game.player_vy == 0);
}

static void test_game_loaded_level_falls_off_edge(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 0u;
    level.spawn_y = 2u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 1u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 1u;
    level.tile_spans[0].kind = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.player_on_ground == 1u);
    EXPECT_TRUE(game.player_y == 32);

    for (uint32_t i = 0u; i < 10u; i++) {
        p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));
    }

    EXPECT_TRUE(game.player_x > 16);
    EXPECT_TRUE(game.player_on_ground == 0u);
    EXPECT_TRUE(game.player_y > 32);
}

static void test_game_loaded_level_blocks_right_wall(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 2u;
    level.tile_span_count = 2u;
    level.tile_cell_count = 7u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;
    level.tile_spans[1].x = 3u;
    level.tile_spans[1].y = 2u;
    level.tile_spans[1].len = 1u;
    level.tile_spans[1].kind = 1u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.player_on_ground == 1u);

    for (uint32_t i = 0u; i < 20u; i++) {
        p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));
    }

    EXPECT_TRUE(game.player_x == 32);
    EXPECT_TRUE(game.player_vx == 0);
    EXPECT_TRUE(game.player_on_ground == 1u);
}

static void test_game_loaded_level_blocks_left_wall(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 3u;
    level.spawn_y = 2u;
    level.tile_span_count = 2u;
    level.tile_cell_count = 7u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;
    level.tile_spans[1].x = 1u;
    level.tile_spans[1].y = 2u;
    level.tile_spans[1].len = 1u;
    level.tile_spans[1].kind = 1u;
    level.entity_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.player_on_ground == 1u);

    for (uint32_t i = 0u; i < 20u; i++) {
        p3_game_step(&game, input_frame(&input, P3_BUTTON_LEFT));
    }

    EXPECT_TRUE(game.player_x == 32);
    EXPECT_TRUE(game.player_vx == 0);
    EXPECT_TRUE(game.player_on_ground == 1u);
}

static void test_game_loaded_level_wall_gap_allows_motion(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 2u;
    level.tile_span_count = 2u;
    level.tile_cell_count = 7u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;
    level.tile_spans[1].x = 3u;
    level.tile_spans[1].y = 1u;
    level.tile_spans[1].len = 1u;
    level.tile_spans[1].kind = 1u;
    level.entity_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.player_on_ground == 1u);

    for (uint32_t i = 0u; i < 20u; i++) {
        p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));
    }

    EXPECT_TRUE(game.player_x > 32);
    EXPECT_TRUE(game.player_on_ground == 1u);
}

static void test_game_loaded_level_blocks_ceiling(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 3u;
    level.tile_span_count = 2u;
    level.tile_cell_count = 7u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 4u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;
    level.tile_spans[1].x = 1u;
    level.tile_spans[1].y = 1u;
    level.tile_spans[1].len = 1u;
    level.tile_spans[1].kind = 1u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.player_on_ground == 1u);
    EXPECT_TRUE(game.player_y == 48);

    p3_game_step(&game, input_frame(&input, P3_BUTTON_CROSS));
    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.player_y == 32);
    EXPECT_TRUE(game.player_vy == 0);
    EXPECT_TRUE(game.player_on_ground == 0u);

    for (uint32_t i = 0u; i < 4u; i++) {
        p3_game_step(&game, input_frame(&input, 0u));
    }

    EXPECT_TRUE(game.player_y > 32);
    EXPECT_TRUE(game.player_on_ground == 0u);
}

static void test_game_loaded_level_ceiling_gap_allows_jump(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 3u;
    level.tile_span_count = 2u;
    level.tile_cell_count = 7u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 4u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;
    level.tile_spans[1].x = 3u;
    level.tile_spans[1].y = 1u;
    level.tile_spans[1].len = 1u;
    level.tile_spans[1].kind = 1u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.player_on_ground == 1u);

    p3_game_step(&game, input_frame(&input, P3_BUTTON_CROSS));
    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.player_y < 32);
    EXPECT_TRUE(game.player_vy < 0);
    EXPECT_TRUE(game.player_on_ground == 0u);
}

static void test_game_loaded_level_collects_pickups_once(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 2u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 6u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;
    strcpy(level.entity_kinds[0], "kibble");
    strcpy(level.entity_kinds[1], "zoomies_treat");
    level.entity_count = 2u;
    level.entities[0].x = 1u;
    level.entities[0].y = 2u;
    level.entities[0].kind = 0u;
    level.entities[0].prop_count = 0u;
    level.entities[1].x = 1u;
    level.entities[1].y = 2u;
    level.entities[1].kind = 1u;
    level.entities[1].prop_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.score == 0u);
    EXPECT_TRUE(game.treats == 0u);
    EXPECT_TRUE(game.collected_entities_mask == 0u);

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.score == 1100u);
    EXPECT_TRUE(game.treats == 2u);
    EXPECT_TRUE(game.collected_entities_mask == 3u);

    for (uint32_t i = 0u; i < 5u; i++) {
        p3_game_step(&game, input_frame(&input, 0u));
    }

    EXPECT_TRUE(game.score == 1100u);
    EXPECT_TRUE(game.treats == 2u);
    EXPECT_TRUE(game.collected_entities_mask == 3u);
}

static void test_game_loaded_level_ignores_non_pickup_overlap(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 2u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 6u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;
    strcpy(level.entity_kinds[0], "prickle");
    level.entity_count = 1u;
    level.entities[0].x = 1u;
    level.entities[0].y = 2u;
    level.entities[0].kind = 0u;
    level.entities[0].prop_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.score == 0u);
    EXPECT_TRUE(game.treats == 0u);
    EXPECT_TRUE(game.collected_entities_mask == 0u);
}

static void test_game_loaded_level_hides_collected_pickups(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3RenderList before;
    P3RenderList after;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 2u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 6u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;
    strcpy(level.entity_kinds[0], "kibble");
    strcpy(level.entity_kinds[1], "prickle");
    level.entity_count = 2u;
    level.entities[0].x = 1u;
    level.entities[0].y = 2u;
    level.entities[0].kind = 0u;
    level.entities[0].prop_count = 0u;
    level.entities[1].x = 2u;
    level.entities[1].y = 2u;
    level.entities[1].kind = 1u;
    level.entities[1].prop_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_build_render_list(&game, &before);
    EXPECT_TRUE(render_contains_command(&before, P3_RENDER_SPRITE, "kibble"));
    EXPECT_TRUE(render_contains_command(&before, P3_RENDER_SPRITE, "prickle"));

    p3_game_step(&game, input_frame(&input, 0u));
    p3_game_build_render_list(&game, &after);

    EXPECT_TRUE(!render_contains_command(&after, P3_RENDER_SPRITE, "kibble"));
    EXPECT_TRUE(render_contains_command(&after, P3_RENDER_SPRITE, "prickle"));
    EXPECT_TRUE(render_contains_text(&after, "SC 000100 TR 01"));
}

static void configure_question_block_level(P3Level *level, const char *contents)
{
    level->height_tiles = 6u;
    level->spawn_x = 1u;
    level->spawn_y = 3u;
    level->goal_x = 5u;
    level->goal_y = 3u;
    level->checkpoint_count = 0u;
    level->tile_span_count = 1u;
    level->tile_cell_count = 6u;
    level->tile_spans[0].x = 0u;
    level->tile_spans[0].y = 4u;
    level->tile_spans[0].len = 6u;
    level->tile_spans[0].kind = 0u;
    strcpy(level->entity_kinds[0], "question");
    level->entity_count = 1u;
    level->entities[0].x = 1u;
    level->entities[0].y = 1u;
    level->entities[0].kind = 0u;
    level->entities[0].prop_count = 1u;
    level->prop_count = 1u;
    level->prop_key_count = 1u;
    level->prop_value_count = 1u;
    strcpy(level->prop_keys[0], "contains");
    strcpy(level->prop_values[0], contents);
    level->props[0].entity = 0u;
    level->props[0].key = 0u;
    level->props[0].value = 0u;
}

static void jump_into_question_block(P3Game *game, P3Input *input)
{
    p3_game_step(game, input_frame(input, P3_BUTTON_CROSS));
    p3_game_step(game, input_frame(input, 0u));
}

static void test_game_loaded_level_question_block_rewards_once(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_question_block_level(&level, "kibble");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.player_on_ground == 1u);
    EXPECT_TRUE(game.activated_entities_mask == 0u);

    jump_into_question_block(&game, &input);

    EXPECT_TRUE(game.player_y == 32);
    EXPECT_TRUE(game.player_vy == 0);
    EXPECT_TRUE(game.player_on_ground == 0u);
    EXPECT_TRUE(game.score == 100u);
    EXPECT_TRUE(game.treats == 1u);
    EXPECT_TRUE(game.activated_entities_mask == 1u);
    EXPECT_TRUE(game.collected_entities_mask == 0u);

    game.player_y = 48;
    game.player_vy = 0;
    game.player_on_ground = 1u;
    jump_into_question_block(&game, &input);

    EXPECT_TRUE(game.score == 100u);
    EXPECT_TRUE(game.treats == 1u);
    EXPECT_TRUE(game.activated_entities_mask == 1u);
}

static void test_game_loaded_level_question_block_uses_big_kibble(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_question_block_level(&level, "big_kibble");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    jump_into_question_block(&game, &input);

    EXPECT_TRUE(game.score == 500u);
    EXPECT_TRUE(game.treats == 5u);
    EXPECT_TRUE(game.activated_entities_mask == 1u);
}

static void test_game_loaded_level_question_block_requires_upward_hit(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_question_block_level(&level, "kibble");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_y = 16;
    game.player_vy = 1;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.score == 0u);
    EXPECT_TRUE(game.treats == 0u);
    EXPECT_TRUE(game.activated_entities_mask == 0u);
}

static void test_game_render_loaded_question_empty_after_activation(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_question_block_level(&level, "kibble");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_build_render_list(&game, &render);

    EXPECT_TRUE(render_contains_command(&render, P3_RENDER_SPRITE, "question"));
    EXPECT_TRUE(!render_contains_command(&render, P3_RENDER_SPRITE, "question_empty"));

    jump_into_question_block(&game, &input);
    p3_game_build_render_list(&game, &render);

    EXPECT_TRUE(!render_contains_command(&render, P3_RENDER_SPRITE, "question"));
    EXPECT_TRUE(render_contains_command(&render, P3_RENDER_SPRITE, "question_empty"));
    EXPECT_TRUE(render_contains_text(&render, "SC 000100 TR 01"));
}

static void test_game_loaded_level_question_block_can_release_star_bone(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_question_block_level(&level, "star_bone");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    jump_into_question_block(&game, &input);

    EXPECT_TRUE(game.score == 0u);
    EXPECT_TRUE(game.treats == 0u);
    EXPECT_TRUE(game.star_frames == P3_STAR_BONE_FRAMES);
    EXPECT_TRUE(game.activated_entities_mask == 1u);
}

static void configure_trampoline_level(P3Level *level)
{
    level->height_tiles = 8u;
    level->spawn_x = 1u;
    level->spawn_y = 0u;
    level->goal_x = 5u;
    level->goal_y = 3u;
    level->checkpoint_count = 0u;
    level->tile_span_count = 1u;
    level->tile_cell_count = 6u;
    level->tile_spans[0].x = 0u;
    level->tile_spans[0].y = 4u;
    level->tile_spans[0].len = 6u;
    level->tile_spans[0].kind = 0u;
    strcpy(level->entity_kinds[0], "trampoline");
    level->entity_count = 1u;
    level->entities[0].x = 1u;
    level->entities[0].y = 3u;
    level->entities[0].kind = 0u;
    level->entities[0].prop_count = 0u;
    level->prop_count = 0u;
}

static void test_game_loaded_level_trampoline_bounces_from_above(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_trampoline_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.player_on_ground == 0u);

    for (uint32_t i = 0u; i < 20u && game.player_vy != P3_PLAYER_TRAMPOLINE_VELOCITY; i++) {
        p3_game_step(&game, input_frame(&input, 0u));
    }

    EXPECT_TRUE(game.player_y == 32);
    EXPECT_TRUE(game.player_vy == P3_PLAYER_TRAMPOLINE_VELOCITY);
    EXPECT_TRUE(game.player_on_ground == 0u);

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.player_y < 32);
    EXPECT_TRUE(game.player_vy < 0);
}

static void test_game_loaded_level_trampoline_uses_earliest_crossed_top(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_trampoline_level(&level);
    level.tile_span_count = 0u;
    level.tile_cell_count = 1u;
    level.entity_count = 2u;
    level.entities[0].x = 1u;
    level.entities[0].y = 2u;
    level.entities[0].kind = 0u;
    level.entities[0].prop_count = 0u;
    level.entities[1].x = 1u;
    level.entities[1].y = 3u;
    level.entities[1].kind = 0u;
    level.entities[1].prop_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_y = 0;
    game.player_vy = 50;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.player_y == 16);
    EXPECT_TRUE(game.player_vy == P3_PLAYER_TRAMPOLINE_VELOCITY);
    EXPECT_TRUE(game.player_on_ground == 0u);
}

static void test_game_loaded_level_trampoline_requires_falling_overlap(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_trampoline_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 48;

    for (uint32_t i = 0u; i < 20u && game.player_on_ground == 0u; i++) {
        p3_game_step(&game, input_frame(&input, 0u));
    }

    EXPECT_TRUE(game.player_y == 48);
    EXPECT_TRUE(game.player_vy == 0);
    EXPECT_TRUE(game.player_on_ground == 1u);

    p3_game_set_level(&game, &level);
    game.player_y = 64;
    game.player_vy = P3_PLAYER_JUMP_VELOCITY;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.player_vy != P3_PLAYER_TRAMPOLINE_VELOCITY);
    EXPECT_TRUE(game.player_y < 64);
    EXPECT_TRUE(game.player_on_ground == 0u);
}

static void test_game_render_loaded_trampoline_entity_commands(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *trampoline;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_trampoline_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_build_render_list(&game, &render);
    trampoline = render_find_command(&render, P3_RENDER_SPRITE, "trampoline");

    EXPECT_TRUE(trampoline != 0);
    if (trampoline != 0) {
        EXPECT_TRUE(trampoline->x == 16);
        EXPECT_TRUE(trampoline->y == 48);
    }

    level.width_tiles = 64u;
    level.spawn_x = 40u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 64u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 4u;
    level.tile_spans[0].len = 64u;
    level.entities[0].x = 45u;
    level.entities[0].y = 3u;

    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.camera_x == 520);

    p3_game_build_render_list(&game, &render);
    trampoline = render_find_command(&render, P3_RENDER_SPRITE, "trampoline");

    EXPECT_TRUE(trampoline != 0);
    if (trampoline != 0) {
        EXPECT_TRUE(trampoline->x == 200);
        EXPECT_TRUE(trampoline->y == 48);
    }
}

static void configure_lift_level(P3Level *level)
{
    level->height_tiles = 8u;
    level->spawn_x = 1u;
    level->spawn_y = 0u;
    level->goal_x = 6u;
    level->goal_y = 6u;
    level->checkpoint_count = 0u;
    level->tile_span_count = 0u;
    level->tile_cell_count = 0u;
    strcpy(level->entity_kinds[0], "lift");
    level->entity_count = 1u;
    level->entities[0].x = 1u;
    level->entities[0].y = 3u;
    level->entities[0].kind = 0u;
    level->entities[0].prop_count = 0u;
    level->prop_count = 0u;
}

static void test_game_loaded_level_lift_lands_from_above(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_lift_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_vy = 50;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.player_y == 32);
    EXPECT_TRUE(game.player_vy == 0);
    EXPECT_TRUE(game.player_on_ground == 1u);
    EXPECT_TRUE(game.frame == 1u);
}

static void test_game_loaded_level_lift_rides_vertical_delta(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_lift_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = 29u;
    game.player_x = 16;
    game.player_y = 17;
    game.player_vy = 0;
    game.player_on_ground = 1u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.frame == 30u);
    EXPECT_TRUE(game.player_y == 16);
    EXPECT_TRUE(game.player_vy == 0);
    EXPECT_TRUE(game.player_on_ground == 1u);

    game.frame = 90u;
    game.player_x = 16;
    game.player_y = 16;
    game.player_vy = 0;
    game.player_on_ground = 1u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.frame == 91u);
    EXPECT_TRUE(game.player_y == 17);
    EXPECT_TRUE(game.player_vy == 0);
    EXPECT_TRUE(game.player_on_ground == 1u);
}

static void test_game_loaded_level_lift_requires_top_overlap(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_lift_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 48;
    game.player_vy = 50;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.player_y == 50);
    EXPECT_TRUE(game.player_vy == P3_PLAYER_MAX_FALL_SPEED);
    EXPECT_TRUE(game.player_on_ground == 0u);

    p3_game_set_level(&game, &level);
    game.frame = 29u;
    game.player_x = 16;
    game.player_y = 17;
    game.player_vy = 0;
    game.player_on_ground = 1u;

    for (uint32_t i = 0u; i < 9u; i++) {
        p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));
    }

    EXPECT_TRUE(game.player_x > 31);
    EXPECT_TRUE(game.player_on_ground == 0u);
}

static void test_game_render_loaded_lift_entity_moves(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *lift;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_lift_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = 30u;

    p3_game_build_render_list(&game, &render);
    lift = render_find_command(&render, P3_RENDER_SPRITE, "lift");

    EXPECT_TRUE(lift != 0);
    if (lift != 0) {
        EXPECT_TRUE(lift->x == 16);
        EXPECT_TRUE(lift->y == 32);
    }

    level.width_tiles = 64u;
    level.spawn_x = 40u;
    level.entities[0].x = 45u;

    p3_game_set_level(&game, &level);
    game.frame = 30u;
    EXPECT_TRUE(game.camera_x == 520);

    p3_game_build_render_list(&game, &render);
    lift = render_find_command(&render, P3_RENDER_SPRITE, "lift");

    EXPECT_TRUE(lift != 0);
    if (lift != 0) {
        EXPECT_TRUE(lift->x == 200);
        EXPECT_TRUE(lift->y == 32);
    }
}

static void configure_hazard_level(P3Level *level, const char *hazard_kind)
{
    level->height_tiles = 6u;
    level->spawn_x = 1u;
    level->spawn_y = 2u;
    level->goal_x = 5u;
    level->goal_y = 2u;
    level->checkpoint_count = 0u;
    level->tile_span_count = 1u;
    level->tile_cell_count = 6u;
    level->tile_spans[0].x = 0u;
    level->tile_spans[0].y = 3u;
    level->tile_spans[0].len = 6u;
    level->tile_spans[0].kind = 0u;
    strcpy(level->entity_kinds[0], hazard_kind);
    level->entity_count = 1u;
    level->entities[0].x = 1u;
    level->entities[0].y = 2u;
    level->entities[0].kind = 0u;
    level->entities[0].prop_count = 0u;
    level->prop_count = 0u;
}

static void configure_moving_hazard_level(P3Level *level, const char *hazard_kind)
{
    level->height_tiles = 8u;
    level->spawn_x = 1u;
    level->spawn_y = 2u;
    level->goal_x = 7u;
    level->goal_y = 6u;
    level->checkpoint_count = 0u;
    level->tile_span_count = 1u;
    level->tile_cell_count = 8u;
    level->tile_spans[0].x = 0u;
    level->tile_spans[0].y = 3u;
    level->tile_spans[0].len = 8u;
    level->tile_spans[0].kind = 0u;
    strcpy(level->entity_kinds[0], hazard_kind);
    level->entity_count = 1u;
    level->entities[0].x = 4u;
    level->entities[0].y = 2u;
    level->entities[0].kind = 0u;
    level->entities[0].prop_count = 0u;
    level->prop_count = 0u;
}

static void test_game_loaded_level_hazard_ids_respawn_on_contact(void)
{
    const char *hazards[] = {"prickle", "boneling", "chaser", "springer", "rollo", "swooper"};

    for (uint32_t i = 0u; i < (uint32_t)(sizeof(hazards) / sizeof(hazards[0])); i++) {
        TestLevelPayloads payloads;
        P3Level level;
        P3Game game;
        P3Input input = {0u, 0u, 0u};

        build_test_level_payloads(&payloads);
        EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
        configure_hazard_level(&level, hazards[i]);

        p3_game_init(&game);
        p3_game_set_level(&game, &level);
        p3_game_step(&game, input_frame(&input, 0u));

        EXPECT_TRUE(game.player_x == 16);
        EXPECT_TRUE(game.player_y == 32);
        EXPECT_TRUE(game.player_vx == 0);
        EXPECT_TRUE(game.player_vy == 0);
        EXPECT_TRUE(game.player_on_ground == 1u);
        EXPECT_TRUE(game.respawn_count == 1u);
    }
}

static void test_game_difficulty_respawn_score_penalty(void)
{
    struct DifficultyCase {
        uint8_t difficulty;
        uint32_t expected_score;
    };
    const struct DifficultyCase cases[] = {
        {P3_DIFFICULTY_EASY, 1000u},
        {P3_DIFFICULTY_NORMAL, 900u},
        {P3_DIFFICULTY_HARD, 750u},
    };

    for (uint32_t i = 0u; i < (uint32_t)(sizeof(cases) / sizeof(cases[0])); i++) {
        TestLevelPayloads payloads;
        P3Level level;
        P3Game game;
        P3Input input = {0u, 0u, 0u};

        build_test_level_payloads(&payloads);
        EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
        configure_hazard_level(&level, "prickle");

        p3_game_init(&game);
        p3_game_set_difficulty(&game, cases[i].difficulty);
        p3_game_set_level(&game, &level);
        game.score = 1000u;
        p3_game_step(&game, input_frame(&input, 0u));

        EXPECT_TRUE(game.respawn_count == 1u);
        EXPECT_TRUE(game.score == cases[i].expected_score);
    }
}

static void test_game_difficulty_respawn_penalty_saturates_score(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_hazard_level(&level, "prickle");

    p3_game_init(&game);
    p3_game_set_difficulty(&game, P3_DIFFICULTY_HARD);
    p3_game_set_level(&game, &level);
    game.score = 50u;
    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.score == 0u);
}

static void test_game_difficulty_does_not_change_jump_velocity(void)
{
    const uint8_t difficulties[] = {P3_DIFFICULTY_EASY, P3_DIFFICULTY_NORMAL, P3_DIFFICULTY_HARD};

    for (uint32_t i = 0u; i < (uint32_t)(sizeof(difficulties) / sizeof(difficulties[0])); i++) {
        P3Game game;
        P3Input input = {0u, 0u, 0u};

        p3_game_init(&game);
        p3_game_set_difficulty(&game, difficulties[i]);
        p3_game_step(&game, input_frame(&input, P3_BUTTON_CROSS));

        EXPECT_TRUE(game.player_vy == -9);
        EXPECT_TRUE(game.player_on_ground == 0u);
    }
}

static void test_game_loaded_level_ground_hazard_patrol_contact(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.player_x == 16);
    EXPECT_TRUE(game.player_y == 32);
}

static void test_game_loaded_level_static_prickle_does_not_patrol(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "prickle");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.player_x == 32);
}

static void test_game_loaded_level_springer_hop_contact(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "springer");
    level.tile_span_count = 0u;
    level.tile_cell_count = 0u;
    level.entities[0].x = 1u;
    level.entities[0].y = 4u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_SPRINGER_HOP_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 16;
    game.player_y = 40;
    game.player_vy = 0;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 1u);
}

static void test_game_loaded_level_swooper_weave_contact(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "swooper");
    level.tile_span_count = 0u;
    level.tile_cell_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_SWOOPER_WEAVE_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 48;
    game.player_vy = 0;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 1u);
}

static void test_game_loaded_level_star_suppresses_moving_hazard(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;
    game.star_frames = 2u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.star_frames == 1u);
}

static void test_game_render_loaded_moving_hazard_entities(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *hazard;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = P3_HAZARD_PATROL_PERIOD_FRAMES / 2u;
    p3_game_build_render_list(&game, &render);
    hazard = render_find_command(&render, P3_RENDER_SPRITE, "boneling");

    EXPECT_TRUE(hazard != 0);
    if (hazard != 0) {
        EXPECT_TRUE(hazard->x == 32);
        EXPECT_TRUE(hazard->y == 32);
    }

    configure_moving_hazard_level(&level, "springer");
    level.entities[0].x = 1u;
    level.entities[0].y = 4u;
    p3_game_set_level(&game, &level);
    game.frame = P3_SPRINGER_HOP_PERIOD_FRAMES / 2u;
    p3_game_build_render_list(&game, &render);
    hazard = render_find_command(&render, P3_RENDER_SPRITE, "springer");

    EXPECT_TRUE(hazard != 0);
    if (hazard != 0) {
        EXPECT_TRUE(hazard->x == 16);
        EXPECT_TRUE(hazard->y == 40);
    }

    configure_moving_hazard_level(&level, "swooper");
    p3_game_set_level(&game, &level);
    game.frame = P3_SWOOPER_WEAVE_PERIOD_FRAMES / 2u;
    p3_game_build_render_list(&game, &render);
    hazard = render_find_command(&render, P3_RENDER_SPRITE, "swooper");

    EXPECT_TRUE(hazard != 0);
    if (hazard != 0) {
        EXPECT_TRUE(hazard->x == 32);
        EXPECT_TRUE(hazard->y == 48);
    }

    configure_moving_hazard_level(&level, "rollo");
    level.width_tiles = 64u;
    level.spawn_x = 40u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 64u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 64u;
    level.entities[0].x = 45u;
    p3_game_set_level(&game, &level);
    game.frame = P3_HAZARD_PATROL_PERIOD_FRAMES / 2u;
    EXPECT_TRUE(game.camera_x == 520);

    p3_game_build_render_list(&game, &render);
    hazard = render_find_command(&render, P3_RENDER_SPRITE, "rollo");

    EXPECT_TRUE(hazard != 0);
    if (hazard != 0) {
        EXPECT_TRUE(hazard->x == 168);
        EXPECT_TRUE(hazard->y == 32);
    }
}

static void test_game_loaded_level_chaser_lunges_left_on_alert(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "chaser");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 25;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.player_x == 16);
    EXPECT_TRUE(game.player_y == 32);
}

static void test_game_loaded_level_chaser_lunges_right_on_alert(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "chaser");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 96;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.player_x == 16);
    EXPECT_TRUE(game.player_y == 32);
}

static void test_game_render_loaded_chaser_lunge_position(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *chaser;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "chaser");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 25;
    game.player_y = 32;
    p3_game_build_render_list(&game, &render);
    chaser = render_find_command(&render, P3_RENDER_SPRITE, "chaser");

    EXPECT_TRUE(chaser != 0);
    if (chaser != 0) {
        EXPECT_TRUE(chaser->x == 40);
        EXPECT_TRUE(chaser->y == 32);
    }

    game.player_x = 96;
    p3_game_build_render_list(&game, &render);
    chaser = render_find_command(&render, P3_RENDER_SPRITE, "chaser");

    EXPECT_TRUE(chaser != 0);
    if (chaser != 0) {
        EXPECT_TRUE(chaser->x == 88);
        EXPECT_TRUE(chaser->y == 32);
    }
}

static void test_game_loaded_level_chaser_does_not_lunge_out_of_range(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *chaser;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "chaser");
    level.width_tiles = 16u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 16u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 16u;
    level.entities[0].x = 8u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 16;
    game.player_y = 32;

    p3_game_build_render_list(&game, &render);
    chaser = render_find_command(&render, P3_RENDER_SPRITE, "chaser");

    EXPECT_TRUE(chaser != 0);
    if (chaser != 0) {
        EXPECT_TRUE(chaser->x == 128);
        EXPECT_TRUE(chaser->y == 32);
    }
}

static void test_game_loaded_level_chaser_requires_vertical_band(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *chaser;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "chaser");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 25;
    game.player_y = 80;

    p3_game_build_render_list(&game, &render);
    chaser = render_find_command(&render, P3_RENDER_SPRITE, "chaser");

    EXPECT_TRUE(chaser != 0);
    if (chaser != 0) {
        EXPECT_TRUE(chaser->x == 64);
        EXPECT_TRUE(chaser->y == 32);
    }
}

static void test_game_loaded_level_chaser_lunge_does_not_affect_boneling_patrol(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *boneling;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = P3_HAZARD_PATROL_PERIOD_FRAMES / 2u;
    game.player_x = 25;
    game.player_y = 32;

    p3_game_build_render_list(&game, &render);
    boneling = render_find_command(&render, P3_RENDER_SPRITE, "boneling");

    EXPECT_TRUE(boneling != 0);
    if (boneling != 0) {
        EXPECT_TRUE(boneling->x == 32);
        EXPECT_TRUE(boneling->y == 32);
    }
}

static void configure_ledge_patrol_level(P3Level *level, const char *hazard_kind)
{
    configure_moving_hazard_level(level, hazard_kind);
    level->tile_span_count = 1u;
    level->tile_cell_count = 2u;
    level->tile_spans[0].x = 3u;
    level->tile_spans[0].y = 3u;
    level->tile_spans[0].len = 2u;
    level->tile_spans[0].kind = 0u;
    level->entities[0].x = 4u;
    level->entities[0].y = 2u;
}

static void test_game_render_ground_hazard_patrol_clamps_to_support_left_edge(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *hazard;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_ledge_patrol_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = P3_HAZARD_PATROL_PERIOD_FRAMES / 2u;

    p3_game_build_render_list(&game, &render);
    hazard = render_find_command(&render, P3_RENDER_SPRITE, "boneling");

    EXPECT_TRUE(hazard != 0);
    if (hazard != 0) {
        EXPECT_TRUE(hazard->x == 48);
        EXPECT_TRUE(hazard->y == 32);
    }
}

static void test_game_loaded_level_ground_hazard_contact_uses_support_clamp(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_ledge_patrol_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 48;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.player_x == 16);
    EXPECT_TRUE(game.player_y == 32);
}

static void test_game_render_rollo_patrol_clamps_to_support_left_edge(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *hazard;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_ledge_patrol_level(&level, "rollo");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = P3_HAZARD_PATROL_PERIOD_FRAMES / 2u;

    p3_game_build_render_list(&game, &render);
    hazard = render_find_command(&render, P3_RENDER_SPRITE, "rollo");

    EXPECT_TRUE(hazard != 0);
    if (hazard != 0) {
        EXPECT_TRUE(hazard->x == 48);
        EXPECT_TRUE(hazard->y == 32);
    }
}

static void test_game_loaded_level_ground_hazard_without_support_keeps_patrol(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *hazard;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "boneling");
    level.tile_span_count = 0u;
    level.tile_cell_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = P3_HAZARD_PATROL_PERIOD_FRAMES / 2u;

    p3_game_build_render_list(&game, &render);
    hazard = render_find_command(&render, P3_RENDER_SPRITE, "boneling");

    EXPECT_TRUE(hazard != 0);
    if (hazard != 0) {
        EXPECT_TRUE(hazard->x == 32);
        EXPECT_TRUE(hazard->y == 32);
    }
}

static void test_game_loaded_level_chaser_lunge_ignores_support_clamp(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3RenderList render;
    const P3RenderCommand *chaser;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_ledge_patrol_level(&level, "chaser");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 25;
    game.player_y = 32;

    p3_game_build_render_list(&game, &render);
    chaser = render_find_command(&render, P3_RENDER_SPRITE, "chaser");

    EXPECT_TRUE(chaser != 0);
    if (chaser != 0) {
        EXPECT_TRUE(chaser->x == 40);
        EXPECT_TRUE(chaser->y == 32);
    }
}

static void test_game_loaded_level_can_stomp_clamped_ground_hazard(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_ledge_patrol_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 48;
    game.player_y = 8;
    game.player_vy = 9;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.defeated_entities_mask == 1u);
    EXPECT_TRUE(game.score == P3_ENEMY_STOMP_SCORE);
    EXPECT_TRUE(game.player_y == 16);
    EXPECT_TRUE(game.player_vy == P3_ENEMY_STOMP_BOUNCE_VELOCITY);
}

static void test_game_loaded_level_star_suppresses_clamped_ground_hazard(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_ledge_patrol_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 48;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;
    game.star_frames = 2u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.defeated_entities_mask == 0u);
    EXPECT_TRUE(game.star_frames == 1u);
    EXPECT_TRUE(game.score == 0u);
}

static void test_game_loaded_level_can_stomp_lunging_chaser(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "chaser");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 25;
    game.player_y = 8;
    game.player_vy = 9;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.defeated_entities_mask == 1u);
    EXPECT_TRUE(game.score == P3_ENEMY_STOMP_SCORE);
    EXPECT_TRUE(game.player_y == 16);
    EXPECT_TRUE(game.player_vy == P3_ENEMY_STOMP_BOUNCE_VELOCITY);
}

static void test_game_loaded_level_star_suppresses_lunging_chaser(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "chaser");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 25;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;
    game.star_frames = 2u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.defeated_entities_mask == 0u);
    EXPECT_TRUE(game.star_frames == 1u);
    EXPECT_TRUE(game.score == 0u);
}

static void test_game_loaded_level_stomps_ground_hazard(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 8;
    game.player_vy = 9;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.defeated_entities_mask == 1u);
    EXPECT_TRUE(game.score == P3_ENEMY_STOMP_SCORE);
    EXPECT_TRUE(game.player_x == 32);
    EXPECT_TRUE(game.player_y == 16);
    EXPECT_TRUE(game.player_vy == P3_ENEMY_STOMP_BOUNCE_VELOCITY);
    EXPECT_TRUE(game.player_on_ground == 0u);
}

static void test_game_loaded_level_stomps_springer_hop(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "springer");
    level.tile_span_count = 0u;
    level.tile_cell_count = 0u;
    level.entities[0].x = 1u;
    level.entities[0].y = 4u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_SPRINGER_HOP_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 16;
    game.player_y = 16;
    game.player_vy = 9;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.defeated_entities_mask == 1u);
    EXPECT_TRUE(game.score == P3_ENEMY_STOMP_SCORE);
    EXPECT_TRUE(game.player_y == 24);
    EXPECT_TRUE(game.player_vy == P3_ENEMY_STOMP_BOUNCE_VELOCITY);
}

static void test_game_loaded_level_stomps_swooper_weave(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "swooper");
    level.tile_span_count = 0u;
    level.tile_cell_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_SWOOPER_WEAVE_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 24;
    game.player_vy = 9;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.defeated_entities_mask == 1u);
    EXPECT_TRUE(game.score == P3_ENEMY_STOMP_SCORE);
    EXPECT_TRUE(game.player_y == 32);
    EXPECT_TRUE(game.player_vy == P3_ENEMY_STOMP_BOUNCE_VELOCITY);
}

static void test_game_loaded_level_defeated_hazard_hides_and_stays_inactive(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 8;
    game.player_vy = 9;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    p3_game_build_render_list(&game, &render);
    EXPECT_TRUE(!render_contains_command(&render, P3_RENDER_SPRITE, "boneling"));

    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;
    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.defeated_entities_mask == 1u);
    EXPECT_TRUE(game.score == P3_ENEMY_STOMP_SCORE);
}

static void test_game_loaded_level_prickle_cannot_be_stomped(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_hazard_level(&level, "prickle");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 16;
    game.player_y = 8;
    game.player_vy = 9;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.defeated_entities_mask == 0u);
    EXPECT_TRUE(game.score == 0u);
}

static void test_game_loaded_level_side_contact_still_respawns(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "chaser");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.defeated_entities_mask == 0u);
    EXPECT_TRUE(game.score == 0u);
}

static void test_game_loaded_level_star_immunity_does_not_defeat_hazard(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 8;
    game.player_vy = 9;
    game.player_on_ground = 0u;
    game.star_frames = 2u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.defeated_entities_mask == 0u);
    EXPECT_TRUE(game.score == 0u);
    EXPECT_TRUE(game.star_frames == 1u);
}

static void configure_audio_pickup_level(P3Level *level)
{
    level->height_tiles = 6u;
    level->spawn_x = 1u;
    level->spawn_y = 2u;
    level->goal_x = 5u;
    level->goal_y = 2u;
    level->checkpoint_count = 0u;
    level->tile_span_count = 1u;
    level->tile_cell_count = 6u;
    level->tile_spans[0].x = 0u;
    level->tile_spans[0].y = 3u;
    level->tile_spans[0].len = 6u;
    level->tile_spans[0].kind = 0u;
    strcpy(level->entity_kinds[0], "kibble");
    level->entity_count = 1u;
    level->entities[0].x = 1u;
    level->entities[0].y = 2u;
    level->entities[0].kind = 0u;
    level->entities[0].prop_count = 0u;
    level->prop_count = 0u;
}

static void test_game_audio_events_jump_then_pickup_order(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_audio_pickup_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_step(&game, input_frame(&input, P3_BUTTON_CROSS));
    p3_game_build_audio_list(&game, &audio);

    EXPECT_TRUE(audio.count == 2u);
    if (audio.count >= 2u) {
        EXPECT_TRUE(strcmp(audio.events[0].id, P3_AUDIO_SFX_JUMP) == 0);
        EXPECT_TRUE(strcmp(audio.events[1].id, P3_AUDIO_SFX_PICKUP) == 0);
    }
    EXPECT_TRUE(game.score == 100u);
    EXPECT_TRUE(game.collected_entities_mask == 1u);
}

static void test_game_audio_event_stomp(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 8;
    game.player_vy = 9;
    game.player_on_ground = 0u;
    p3_game_step(&game, input_frame(&input, 0u));
    p3_game_build_audio_list(&game, &audio);

    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_STOMP));
}

static void test_game_audio_event_respawn(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_hazard_level(&level, "prickle");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_step(&game, input_frame(&input, 0u));
    p3_game_build_audio_list(&game, &audio);

    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_RESPAWN));
}

static void test_game_audio_event_goal(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 2u;
    level.goal_x = 1u;
    level.goal_y = 2u;
    level.entity_count = 0u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 6u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_step(&game, input_frame(&input, 0u));
    p3_game_build_audio_list(&game, &audio);

    EXPECT_TRUE(audio.count == 1u);
    EXPECT_TRUE(audio_contains_event(&audio, P3_AUDIO_SFX_GOAL));
}

static void test_game_audio_suppressed_and_repeat_paths_stay_silent(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3AudioList audio;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_moving_hazard_level(&level, "boneling");

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.frame = (P3_HAZARD_PATROL_PERIOD_FRAMES / 2u) - 1u;
    game.player_x = 32;
    game.player_y = 32;
    game.player_vy = 0;
    game.player_on_ground = 1u;
    game.star_frames = 2u;
    p3_game_step(&game, input_frame(&input, 0u));
    p3_game_build_audio_list(&game, &audio);

    EXPECT_TRUE(audio.count == 0u);

    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_audio_pickup_level(&level);
    p3_game_set_level(&game, &level);
    p3_game_step(&game, input_frame(&input, 0u));
    p3_game_step(&game, input_frame(&input, 0u));
    p3_game_build_audio_list(&game, &audio);

    EXPECT_TRUE(audio.count == 0u);
}

static void test_game_audio_read_does_not_clear_until_next_step(void)
{
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3AudioList first;
    P3AudioList second;

    p3_game_init(&game);
    p3_game_step(&game, input_frame(&input, P3_BUTTON_CROSS));
    p3_game_build_audio_list(&game, &first);
    p3_game_build_audio_list(&game, &second);

    EXPECT_TRUE(first.count == 1u);
    EXPECT_TRUE(second.count == 1u);
    if (first.count == 1u && second.count == 1u) {
        EXPECT_TRUE(strcmp(first.events[0].id, P3_AUDIO_SFX_JUMP) == 0);
        EXPECT_TRUE(strcmp(second.events[0].id, P3_AUDIO_SFX_JUMP) == 0);
    }

    p3_game_step(&game, input_frame(&input, 0u));
    p3_game_build_audio_list(&game, &first);
    EXPECT_TRUE(first.count == 0u);
}

static void test_game_audio_does_not_affect_state_or_render_hash(void)
{
    P3Game game;
    P3RenderList before_render;
    P3RenderList after_render;
    uint32_t before_state;
    uint32_t before_render_hash;

    p3_game_init(&game);
    before_state = p3_game_state_hash(&game);
    p3_game_build_render_list(&game, &before_render);
    before_render_hash = p3_render_list_hash(&before_render);

    EXPECT_TRUE(p3_audio_push_sfx(&game.audio, "manual", 100u, 3));
    EXPECT_TRUE(p3_game_state_hash(&game) == before_state);
    p3_game_build_render_list(&game, &after_render);
    EXPECT_TRUE(p3_render_list_hash(&after_render) == before_render_hash);
}

static void test_game_loaded_audio_does_not_affect_state_hash(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    uint32_t before_state;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_audio_pickup_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    before_state = p3_game_state_hash(&game);

    EXPECT_TRUE(p3_audio_push_sfx(&game.audio, "manual", 100u, -3));
    EXPECT_TRUE(p3_game_state_hash(&game) == before_state);
}

static void test_game_loaded_level_hazard_respawns_at_checkpoint_preserving_state(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_hazard_level(&level, "prickle");
    level.checkpoint_count = 1u;
    level.checkpoints[0].x = 2u;
    level.checkpoints[0].y = 2u;
    level.entities[0].x = 2u;
    level.entities[0].y = 2u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.score = 700u;
    game.treats = 3u;
    game.collected_entities_mask = 8u;
    game.activated_entities_mask = 4u;

    p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));

    EXPECT_TRUE(game.active_checkpoint == 0u);
    EXPECT_TRUE(game.player_x == 32);
    EXPECT_TRUE(game.player_y == 32);
    EXPECT_TRUE(game.player_vx == 0);
    EXPECT_TRUE(game.player_vy == 0);
    EXPECT_TRUE(game.player_on_ground == 1u);
    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.score == 700u);
    EXPECT_TRUE(game.treats == 3u);
    EXPECT_TRUE(game.collected_entities_mask == 8u);
    EXPECT_TRUE(game.activated_entities_mask == 4u);
}

static void test_game_loaded_level_non_hazard_overlap_does_not_respawn(void)
{
    const char *non_hazards[] = {"kibble", "question", "trampoline", "lift", "star_bone", "flutter_collar"};

    for (uint32_t i = 0u; i < (uint32_t)(sizeof(non_hazards) / sizeof(non_hazards[0])); i++) {
        TestLevelPayloads payloads;
        P3Level level;
        P3Game game;
        P3Input input = {0u, 0u, 0u};

        build_test_level_payloads(&payloads);
        EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
        configure_hazard_level(&level, non_hazards[i]);

        p3_game_init(&game);
        p3_game_set_level(&game, &level);
        p3_game_step(&game, input_frame(&input, 0u));

        EXPECT_TRUE(game.respawn_count == 0u);
    }
}

static void configure_star_bone_hazard_level(P3Level *level)
{
    level->height_tiles = 6u;
    level->spawn_x = 1u;
    level->spawn_y = 2u;
    level->goal_x = 5u;
    level->goal_y = 2u;
    level->checkpoint_count = 0u;
    level->tile_span_count = 1u;
    level->tile_cell_count = 6u;
    level->tile_spans[0].x = 0u;
    level->tile_spans[0].y = 3u;
    level->tile_spans[0].len = 6u;
    level->tile_spans[0].kind = 0u;
    strcpy(level->entity_kinds[0], "star_bone");
    strcpy(level->entity_kinds[1], "prickle");
    level->entity_count = 2u;
    level->entities[0].x = 1u;
    level->entities[0].y = 2u;
    level->entities[0].kind = 0u;
    level->entities[0].prop_count = 0u;
    level->entities[1].x = 1u;
    level->entities[1].y = 2u;
    level->entities[1].kind = 1u;
    level->entities[1].prop_count = 0u;
    level->prop_count = 0u;
}

static void test_game_loaded_level_star_bone_suppresses_hazards_until_expiry(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_star_bone_hazard_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.star_frames == P3_STAR_BONE_FRAMES);
    EXPECT_TRUE(game.collected_entities_mask == 1u);
    EXPECT_TRUE(game.respawn_count == 0u);
    EXPECT_TRUE(game.score == 0u);
    EXPECT_TRUE(game.treats == 0u);

    p3_game_build_render_list(&game, &render);
    EXPECT_TRUE(!render_contains_command(&render, P3_RENDER_SPRITE, "star_bone"));
    EXPECT_TRUE(render_contains_command(&render, P3_RENDER_SPRITE, "prickle"));

    game.star_frames = 1u;
    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.star_frames == 0u);
    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.player_x == 16);
    EXPECT_TRUE(game.player_y == 32);
    EXPECT_TRUE(game.player_vx == 0);
    EXPECT_TRUE(game.player_vy == 0);
    EXPECT_TRUE(game.player_on_ground == 1u);
}

static void configure_flutter_collar_level(P3Level *level)
{
    level->height_tiles = 8u;
    level->spawn_x = 1u;
    level->spawn_y = 2u;
    level->goal_x = 5u;
    level->goal_y = 2u;
    level->checkpoint_count = 0u;
    level->tile_span_count = 1u;
    level->tile_cell_count = 6u;
    level->tile_spans[0].x = 0u;
    level->tile_spans[0].y = 6u;
    level->tile_spans[0].len = 6u;
    level->tile_spans[0].kind = 0u;
    strcpy(level->entity_kinds[0], "flutter_collar");
    level->entity_count = 1u;
    level->entities[0].x = 1u;
    level->entities[0].y = 2u;
    level->entities[0].kind = 0u;
    level->entities[0].prop_count = 0u;
    level->prop_count = 0u;
}

static void test_game_loaded_level_flutter_collar_unlocks_glide(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_flutter_collar_level(&level);

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.flutter_unlocked == 1u);
    EXPECT_TRUE(game.collected_entities_mask == 1u);

    p3_game_build_render_list(&game, &render);
    EXPECT_TRUE(!render_contains_command(&render, P3_RENDER_SPRITE, "flutter_collar"));

    game.player_y = 0;
    game.player_vy = P3_PLAYER_MAX_FALL_SPEED;
    game.player_on_ground = 0u;
    p3_game_step(&game, input_frame(&input, P3_BUTTON_CROSS));

    EXPECT_TRUE(game.player_y == P3_PLAYER_GLIDE_FALL_SPEED);
    EXPECT_TRUE(game.player_vy == P3_PLAYER_GLIDE_FALL_SPEED);
    EXPECT_TRUE(game.player_on_ground == 0u);
}

static void test_game_loaded_level_glide_requires_collar_and_held_jump(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    configure_flutter_collar_level(&level);
    level.entity_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_y = 0;
    game.player_vy = P3_PLAYER_MAX_FALL_SPEED;
    game.player_on_ground = 0u;
    p3_game_step(&game, input_frame(&input, P3_BUTTON_CROSS));

    EXPECT_TRUE(game.flutter_unlocked == 0u);
    EXPECT_TRUE(game.player_y == P3_PLAYER_MAX_FALL_SPEED);
    EXPECT_TRUE(game.player_vy == P3_PLAYER_MAX_FALL_SPEED);

    p3_game_set_level(&game, &level);
    game.flutter_unlocked = 1u;
    game.player_y = 0;
    game.player_vy = P3_PLAYER_MAX_FALL_SPEED;
    game.player_on_ground = 0u;
    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.player_y == P3_PLAYER_MAX_FALL_SPEED);
    EXPECT_TRUE(game.player_vy == P3_PLAYER_MAX_FALL_SPEED);
}

static void test_game_loaded_level_latches_goal_once(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 2u;
    level.goal_x = 1u;
    level.goal_y = 2u;
    level.entity_count = 0u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 6u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.goal_reached == 0u);
    EXPECT_TRUE(game.completion_frame == 0u);

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.goal_reached == 1u);
    EXPECT_TRUE(game.completion_frame == 0u);

    for (uint32_t i = 0u; i < 5u; i++) {
        p3_game_step(&game, input_frame(&input, 0u));
    }

    EXPECT_TRUE(game.goal_reached == 1u);
    EXPECT_TRUE(game.completion_frame == 0u);

    p3_game_set_level(&game, 0);
    EXPECT_TRUE(game.goal_reached == 0u);
    EXPECT_TRUE(game.completion_frame == 0u);
}

static void test_game_loaded_level_initializes_spawn_respawn(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 2u;
    level.spawn_y = 2u;
    level.checkpoint_count = 0u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 6u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);

    EXPECT_TRUE(game.respawn_x == 32);
    EXPECT_TRUE(game.respawn_y == 32);
    EXPECT_TRUE(game.active_checkpoint == UINT16_MAX);
    EXPECT_TRUE(game.respawn_count == 0u);
}

static void test_game_loaded_level_activates_checkpoint(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 2u;
    level.checkpoint_count = 1u;
    level.checkpoints[0].x = 2u;
    level.checkpoints[0].y = 2u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 6u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    EXPECT_TRUE(game.active_checkpoint == UINT16_MAX);

    p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));

    EXPECT_TRUE(game.active_checkpoint == 0u);
    EXPECT_TRUE(game.respawn_x == 32);
    EXPECT_TRUE(game.respawn_y == 32);
    EXPECT_TRUE(game.respawn_count == 0u);
}

static void test_game_loaded_level_respawns_at_spawn_after_fall(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 2u;
    level.spawn_y = 2u;
    level.checkpoint_count = 0u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 6u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    game.player_x = 70;
    game.player_y = 100;
    game.player_vx = P3_PLAYER_RUN_SPEED;
    game.player_vy = P3_PLAYER_MAX_FALL_SPEED;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.player_x == 32);
    EXPECT_TRUE(game.player_y == 32);
    EXPECT_TRUE(game.player_vx == 0);
    EXPECT_TRUE(game.player_vy == 0);
    EXPECT_TRUE(game.player_on_ground == 1u);
    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.camera_x == 0);
}

static void test_game_loaded_level_respawns_at_checkpoint_preserving_state(void)
{
    TestLevelPayloads payloads;
    P3Level level;
    P3Game game;
    P3Input input = {0u, 0u, 0u};

    build_test_level_payloads(&payloads);
    EXPECT_TRUE(p3_level_parse_chunks(&level, &payloads.chunks) == P3_LEVEL_OK);
    level.spawn_x = 1u;
    level.spawn_y = 2u;
    level.checkpoint_count = 1u;
    level.checkpoints[0].x = 2u;
    level.checkpoints[0].y = 2u;
    level.tile_span_count = 1u;
    level.tile_cell_count = 6u;
    level.tile_spans[0].x = 0u;
    level.tile_spans[0].y = 3u;
    level.tile_spans[0].len = 6u;
    level.tile_spans[0].kind = 0u;
    strcpy(level.entity_kinds[0], "kibble");
    level.entity_count = 1u;
    level.entities[0].x = 1u;
    level.entities[0].y = 2u;
    level.entities[0].kind = 0u;
    level.entities[0].prop_count = 0u;

    p3_game_init(&game);
    p3_game_set_level(&game, &level);
    p3_game_step(&game, input_frame(&input, 0u));
    EXPECT_TRUE(game.score == 100u);
    EXPECT_TRUE(game.treats == 1u);
    EXPECT_TRUE(game.collected_entities_mask == 1u);

    p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));
    EXPECT_TRUE(game.active_checkpoint == 0u);

    game.player_x = 90;
    game.player_y = 100;
    game.player_vx = P3_PLAYER_RUN_SPEED;
    game.player_vy = P3_PLAYER_MAX_FALL_SPEED;
    game.player_on_ground = 0u;

    p3_game_step(&game, input_frame(&input, 0u));

    EXPECT_TRUE(game.player_x == 32);
    EXPECT_TRUE(game.player_y == 32);
    EXPECT_TRUE(game.respawn_count == 1u);
    EXPECT_TRUE(game.score == 100u);
    EXPECT_TRUE(game.treats == 1u);
    EXPECT_TRUE(game.collected_entities_mask == 1u);
    EXPECT_TRUE(game.active_checkpoint == 0u);
}

static void test_game_player_controller_replay(void)
{
    P3Game game;
    P3Input input = {0u, 0u, 0u};
    int16_t peak_y;

    p3_game_init(&game);
    p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));
    EXPECT_TRUE(game.player_x == 34);
    EXPECT_TRUE(game.player_vx == P3_PLAYER_RUN_SPEED);
    EXPECT_TRUE(game.player_on_ground == 1u);

    p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT | P3_BUTTON_CROSS));
    EXPECT_TRUE(game.player_x == 36);
    EXPECT_TRUE(game.player_y == 182);
    EXPECT_TRUE(game.player_vy == -9);
    EXPECT_TRUE(game.player_on_ground == 0u);

    peak_y = game.player_y;
    for (uint32_t i = 0u; i < 20u; i++) {
        p3_game_step(&game, input_frame(&input, P3_BUTTON_RIGHT));
        if (game.player_y < peak_y) {
            peak_y = game.player_y;
        }
    }

    EXPECT_TRUE(peak_y <= 137);

    for (uint32_t i = 0u; i < 40u; i++) {
        p3_game_step(&game, input_frame(&input, 0u));
    }

    EXPECT_TRUE(game.player_on_ground == 1u);
    EXPECT_TRUE(game.player_y == P3_PLAYER_GROUND_Y);
    EXPECT_TRUE(p3_game_state_hash(&game) == 1397336926u);
}

static void test_game_fidelity_switching_changes_render_only(void)
{
    P3Game game;
    P3RenderList glyph;
    P3RenderList indexed;
    uint32_t state_hash;

    p3_game_init(&game);
    state_hash = p3_game_state_hash(&game);

    p3_game_set_fidelity_tier(&game, P3_FIDELITY_GLYPH);
    p3_game_build_render_list(&game, &glyph);

    p3_game_set_fidelity_tier(&game, P3_FIDELITY_INDEXED);
    p3_game_build_render_list(&game, &indexed);

    EXPECT_TRUE(p3_game_state_hash(&game) == state_hash);
    EXPECT_TRUE(p3_render_list_hash(&glyph) != p3_render_list_hash(&indexed));
    EXPECT_TRUE(glyph.commands[glyph.count - 1u].flags == (uint16_t)P3_FIDELITY_GLYPH);
    EXPECT_TRUE(indexed.commands[indexed.count - 1u].flags == (uint16_t)P3_FIDELITY_INDEXED);
    EXPECT_TRUE(strcmp(p3_game_fidelity_name(P3_FIDELITY_MONO), "mono") == 0);
    p3_game_set_fidelity_tier(&game, P3_FIDELITY_COUNT);
    EXPECT_TRUE(game.fidelity_tier == P3_FIDELITY_INDEXED);
}

static void test_game_difficulty_state_hash_and_clamp(void)
{
    P3Game easy;
    P3Game hard;
    uint32_t easy_hash;

    p3_game_init(&easy);
    p3_game_init(&hard);
    EXPECT_TRUE(easy.difficulty == P3_DIFFICULTY_EASY);

    easy_hash = p3_game_state_hash(&easy);
    p3_game_set_difficulty(&hard, P3_DIFFICULTY_HARD);
    EXPECT_TRUE(hard.difficulty == P3_DIFFICULTY_HARD);
    EXPECT_TRUE(easy_hash != p3_game_state_hash(&hard));

    p3_game_set_difficulty(&hard, 99u);
    EXPECT_TRUE(hard.difficulty == P3_DIFFICULTY_NORMAL);
    EXPECT_TRUE(easy_hash != p3_game_state_hash(&hard));

    p3_game_set_difficulty(&hard, P3_DIFFICULTY_EASY);
    EXPECT_TRUE(easy_hash == p3_game_state_hash(&hard));
}

int main(void)
{
    test_version_string();
    test_input_edges();
    test_p2d_parse_header();
    test_p2d_rejects_bad_headers();
    test_level_parse_chunks();
    test_level_tile_solidity_metadata();
    test_level_rejects_bad_chunks();
    test_shell_title_menu_gameplay_pause();
    test_shell_boot_loads_save_data();
    test_shell_boot_load_statuses_keep_defaults();
    test_shell_boot_status_banner_renders();
    test_shell_boot_status_banner_clears();
    test_shell_boot_status_banner_clears_for_attract();
    test_shell_menu_routes();
    test_shell_continue_starts_primary_progress_without_storage_io();
    test_shell_progress_rows_render_primary_slot();
    test_shell_save_load_menu_roundtrip();
    test_shell_save_load_menu_failure_status();
    test_shell_save_load_retry_load_action();
    test_shell_save_load_retry_save_action();
    test_shell_submenus_idle_to_attract();
    test_shell_attract_timeout_and_exit();
    test_shell_attract_replay_loops_and_preserves_save();
    test_shell_attract_does_not_touch_storage();
    test_shell_render_hashes();
    test_shell_high_scores_render_records();
    test_shell_high_scores_render_empty();
    test_shell_options_cycles_fidelity();
    test_shell_options_rows_render_and_navigate();
    test_shell_options_returns_to_main_menu();
    test_shell_options_sound_mute_toggle_audio();
    test_shell_options_control_scheme_cycles();
    test_shell_options_camera_motion_cycles();
    test_shell_options_difficulty_cycles();
    test_shell_muted_suppresses_gameplay_and_attract_audio();
    test_shell_boot_loaded_mute_suppresses_ui_audio();
    test_shell_sound_mute_save_load_persistence();
    test_shell_difficulty_save_load_persistence();
    test_shell_control_scheme_save_load_persistence();
    test_shell_camera_motion_save_load_persistence();
    test_shell_camera_motion_applies_to_current_game();
    test_shell_control_scheme_maps_gameplay_jump();
    test_shell_sound_mute_does_not_affect_gameplay_or_render_hash();
    test_shell_difficulty_applies_to_gameplay_hash();
    test_shell_debug_overlay_toggle_does_not_stop_gameplay();
    test_shell_debug_overlay_render_hash_path();
    test_shell_start_game_uses_installed_level();
    test_shell_goal_completion_routes_to_run_complete();
    test_shell_name_entry_prompt_rendering();
    test_shell_name_entry_controls_confirm_score();
    test_shell_name_entry_circle_skip_uses_default_initials();
    test_shell_name_entry_cursor_and_letter_wrap();
    test_shell_progress_updates_on_start_and_completion();
    test_shell_progress_persists_through_explicit_save_load();
    test_shell_goal_completion_clamps_score();
    test_shell_completion_actions_route_and_audio();
    test_shell_completion_save_prompt_rendering();
    test_shell_completion_save_action_persists_score();
    test_shell_completion_save_action_failure_paths();
    test_shell_completion_determinism_and_idle();
    test_shell_completion_save_prompt_clears_between_runs();
    test_shell_completion_rank_feedback();
    test_shell_completion_unranked_full_table();
    test_shell_attract_goal_does_not_insert_score();
    test_shell_audio_forwards_gameplay_jump();
    test_shell_audio_forwards_goal_before_completion();
    test_shell_audio_forwards_attract_replay_jump();
    test_shell_ui_audio_menu_move_confirm_back_and_idle();
    test_shell_ui_audio_save_load_action_and_options();
    test_shell_ui_audio_pause_resume();
    test_shell_pause_restart_action();
    test_shell_pause_options_return_path();
    test_shell_pause_save_prompt_rendering();
    test_shell_pause_save_action_persists_without_resuming();
    test_shell_pause_save_action_failure_paths();
    test_shell_pause_save_prompt_clears_on_reentry();
    test_shell_audio_read_clear_and_held_edges();
    test_shell_audio_does_not_affect_render_or_game_hash();
    test_shell_audio_debug_overlay_toggle_stays_silent();
    test_shell_audio_storage_failure_path_is_cosmetic();
    test_shell_vertical_slice_flow();
    test_scores_higher_better_stable_ties();
    test_scores_capacity_and_lower_better();
    test_save_roundtrip_and_crc();
    test_save_legacy_payload_defaults_progress();
    test_save_progress_budget_and_bad_fixed_length();
    test_save_rejects_bad_inputs();
    test_storage_fake_statuses();
    test_render_list_hash_and_capacity();
    test_audio_list_hash_and_capacity();
    test_audio_sfx_slot_mapping();
    test_game_audio_list_copy_and_step_clear();
    test_game_render_tiny_scene_commands();
    test_game_level_camera_bounds();
    test_game_reduced_camera_motion_locks_loaded_camera();
    test_game_render_loaded_level_commands();
    test_game_render_loaded_level_camera_viewport();
    test_game_render_loaded_goal_camera_position();
    test_game_render_loaded_checkpoint_markers();
    test_game_render_loaded_checkpoint_camera_position();
    test_game_loaded_level_floor_collision();
    test_game_loaded_level_falls_off_edge();
    test_game_loaded_level_blocks_right_wall();
    test_game_loaded_level_blocks_left_wall();
    test_game_loaded_level_wall_gap_allows_motion();
    test_game_loaded_level_blocks_ceiling();
    test_game_loaded_level_ceiling_gap_allows_jump();
    test_game_loaded_level_collects_pickups_once();
    test_game_loaded_level_ignores_non_pickup_overlap();
    test_game_loaded_level_hides_collected_pickups();
    test_game_loaded_level_question_block_rewards_once();
    test_game_loaded_level_question_block_uses_big_kibble();
    test_game_loaded_level_question_block_requires_upward_hit();
    test_game_render_loaded_question_empty_after_activation();
    test_game_loaded_level_question_block_can_release_star_bone();
    test_game_loaded_level_trampoline_bounces_from_above();
    test_game_loaded_level_trampoline_uses_earliest_crossed_top();
    test_game_loaded_level_trampoline_requires_falling_overlap();
    test_game_render_loaded_trampoline_entity_commands();
    test_game_loaded_level_lift_lands_from_above();
    test_game_loaded_level_lift_rides_vertical_delta();
    test_game_loaded_level_lift_requires_top_overlap();
    test_game_render_loaded_lift_entity_moves();
    test_game_loaded_level_hazard_ids_respawn_on_contact();
    test_game_difficulty_respawn_score_penalty();
    test_game_difficulty_respawn_penalty_saturates_score();
    test_game_difficulty_does_not_change_jump_velocity();
    test_game_loaded_level_ground_hazard_patrol_contact();
    test_game_loaded_level_static_prickle_does_not_patrol();
    test_game_loaded_level_springer_hop_contact();
    test_game_loaded_level_swooper_weave_contact();
    test_game_loaded_level_star_suppresses_moving_hazard();
    test_game_render_loaded_moving_hazard_entities();
    test_game_loaded_level_chaser_lunges_left_on_alert();
    test_game_loaded_level_chaser_lunges_right_on_alert();
    test_game_render_loaded_chaser_lunge_position();
    test_game_loaded_level_chaser_does_not_lunge_out_of_range();
    test_game_loaded_level_chaser_requires_vertical_band();
    test_game_loaded_level_chaser_lunge_does_not_affect_boneling_patrol();
    test_game_render_ground_hazard_patrol_clamps_to_support_left_edge();
    test_game_loaded_level_ground_hazard_contact_uses_support_clamp();
    test_game_render_rollo_patrol_clamps_to_support_left_edge();
    test_game_loaded_level_ground_hazard_without_support_keeps_patrol();
    test_game_loaded_level_chaser_lunge_ignores_support_clamp();
    test_game_loaded_level_can_stomp_clamped_ground_hazard();
    test_game_loaded_level_star_suppresses_clamped_ground_hazard();
    test_game_loaded_level_can_stomp_lunging_chaser();
    test_game_loaded_level_star_suppresses_lunging_chaser();
    test_game_audio_events_jump_then_pickup_order();
    test_game_audio_event_stomp();
    test_game_audio_event_respawn();
    test_game_audio_event_goal();
    test_game_audio_suppressed_and_repeat_paths_stay_silent();
    test_game_audio_read_does_not_clear_until_next_step();
    test_game_audio_does_not_affect_state_or_render_hash();
    test_game_loaded_audio_does_not_affect_state_hash();
    test_game_loaded_level_stomps_ground_hazard();
    test_game_loaded_level_stomps_springer_hop();
    test_game_loaded_level_stomps_swooper_weave();
    test_game_loaded_level_defeated_hazard_hides_and_stays_inactive();
    test_game_loaded_level_prickle_cannot_be_stomped();
    test_game_loaded_level_side_contact_still_respawns();
    test_game_loaded_level_star_immunity_does_not_defeat_hazard();
    test_game_loaded_level_hazard_respawns_at_checkpoint_preserving_state();
    test_game_loaded_level_non_hazard_overlap_does_not_respawn();
    test_game_loaded_level_star_bone_suppresses_hazards_until_expiry();
    test_game_loaded_level_flutter_collar_unlocks_glide();
    test_game_loaded_level_glide_requires_collar_and_held_jump();
    test_game_loaded_level_latches_goal_once();
    test_game_loaded_level_initializes_spawn_respawn();
    test_game_loaded_level_activates_checkpoint();
    test_game_loaded_level_respawns_at_spawn_after_fall();
    test_game_loaded_level_respawns_at_checkpoint_preserving_state();
    test_game_player_controller_replay();
    test_game_fidelity_switching_changes_render_only();
    test_game_difficulty_state_hash_and_clamp();

    if (failures != 0) {
        fprintf(stderr, "%d test failure(s)\n", failures);
        return 1;
    }

    puts("p3_unit_tests: ok");
    return 0;
}
