#include "p3_audio.h"
#include "p3_ps1_audio.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <psxspu.h>

#define TEST_MAX_UPLOADS 32

typedef struct TestUpload {
    const uint32_t *data;
    uint32_t address;
    uint32_t size;
} TestUpload;

uint16_t test_spu_key_off_1;
uint16_t test_spu_key_off_2;
uint16_t test_spu_key_on_1;
uint16_t test_spu_key_on_2;
uint16_t test_spu_freq[8];
uint16_t test_spu_addr[8];
uint16_t test_spu_vol_l[8];
uint16_t test_spu_vol_r[8];
uint16_t test_spu_adsr_1[8];
uint16_t test_spu_adsr_2[8];
uint32_t test_spu_dma_chcr;

static TestUpload uploads[TEST_MAX_UPLOADS];
static uint32_t transfer_address;
static int upload_count;
static int transfer_mode_calls;
static int transfer_wait_calls;
static int init_calls;
static int failures;
static int fake_transfer_mode_result;
static uint32_t fake_transfer_start_result;
static int fake_write_result;
static int fake_transfer_wait_result;

#define EXPECT_TRUE(expression) do { \
    if (!(expression)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expression); \
        failures++; \
    } \
} while (0)

#define EXPECT_EQ(actual, expected) do { \
    unsigned long actual_value = (unsigned long)(actual); \
    unsigned long expected_value = (unsigned long)(expected); \
    if (actual_value != expected_value) { \
        fprintf( \
            stderr, "FAIL %s:%d: %s=%lu, expected %lu\n", \
            __FILE__, __LINE__, #actual, actual_value, expected_value \
        ); \
        failures++; \
    } \
} while (0)

static void fake_reset(void)
{
    memset(uploads, 0, sizeof(uploads));
    memset(test_spu_freq, 0, sizeof(test_spu_freq));
    memset(test_spu_addr, 0, sizeof(test_spu_addr));
    memset(test_spu_vol_l, 0, sizeof(test_spu_vol_l));
    memset(test_spu_vol_r, 0, sizeof(test_spu_vol_r));
    memset(test_spu_adsr_1, 0, sizeof(test_spu_adsr_1));
    memset(test_spu_adsr_2, 0, sizeof(test_spu_adsr_2));
    test_spu_key_off_1 = 0u;
    test_spu_key_off_2 = 0u;
    test_spu_key_on_1 = 0u;
    test_spu_key_on_2 = 0u;
    transfer_address = 0u;
    upload_count = 0;
    transfer_mode_calls = 0;
    transfer_wait_calls = 0;
    init_calls = 0;
    test_spu_dma_chcr = 0u;
    fake_transfer_mode_result = SPU_TRANSFER_BY_DMA;
    fake_transfer_start_result = UINT32_MAX;
    fake_write_result = -1;
    fake_transfer_wait_result = 1;
}

void SpuInit(void)
{
    init_calls++;
}

void SpuSetCommonMasterVolume(int16_t left, int16_t right)
{
    EXPECT_EQ(left, 0x3fff);
    EXPECT_EQ(right, 0x3fff);
}

void SpuSetCommonCDVolume(int16_t left, int16_t right)
{
    EXPECT_EQ(left, 0);
    EXPECT_EQ(right, 0);
}

int SpuSetTransferMode(int mode)
{
    EXPECT_EQ(mode, SPU_TRANSFER_BY_DMA);
    transfer_mode_calls++;
    return fake_transfer_mode_result;
}

uint32_t SpuSetTransferStartAddr(uint32_t address)
{
    transfer_address = address;
    return fake_transfer_start_result == UINT32_MAX ? address : fake_transfer_start_result;
}

int SpuWrite(const uint32_t *data, uint32_t size)
{
    EXPECT_TRUE(upload_count < TEST_MAX_UPLOADS);
    if (upload_count < TEST_MAX_UPLOADS) {
        uploads[upload_count].data = data;
        uploads[upload_count].address = transfer_address;
        uploads[upload_count].size = size;
    }
    upload_count++;
    return fake_write_result < 0 ? (int)size : fake_write_result;
}

int SpuIsTransferCompleted(int mode)
{
    EXPECT_EQ(mode, SPU_TRANSFER_WAIT);
    transfer_wait_calls++;
    return fake_transfer_wait_result;
}

static void test_bank_upload_contract(void)
{
    P3Ps1Audio audio;
    uint32_t expected_address = P3_PS1_AUDIO_SPU_DATA_START;
    uint32_t expected_bytes = 0u;
    uint8_t slot;

    fake_reset();
    p3_ps1_audio_init(&audio);
    p3_ps1_audio_upload(&audio);

    EXPECT_EQ(init_calls, 1);
    EXPECT_EQ(test_spu_key_off_1, 0xffffu);
    EXPECT_EQ(test_spu_key_off_2, 0x00ffu);
    EXPECT_EQ(audio.initialized, 1u);
    EXPECT_EQ(audio.uploaded, 1u);
    EXPECT_EQ(upload_count, 1);
    EXPECT_EQ(transfer_mode_calls, 1);
    EXPECT_EQ(transfer_wait_calls, 1);
    EXPECT_TRUE(uploads[0].data == p3_ps1_audio_bank_words);
    EXPECT_EQ(uploads[0].address, P3_PS1_AUDIO_SPU_DATA_START);
    EXPECT_EQ(uploads[0].size, P3_PS1_AUDIO_BANK_BYTES);

    for (slot = 0u; slot < (uint8_t)P3_AUDIO_SFX_SLOT_COUNT; slot++) {
        const P3Ps1AudioResidentSample *sample = &p3_ps1_audio_resident_bank[slot];
        EXPECT_EQ(sample->bank_offset, expected_bytes);
        EXPECT_EQ(audio.sample_spu_addr[slot], expected_address);
        EXPECT_EQ(audio.sample_pitch[slot], getSPUSampleRate(sample->sample_rate));
        EXPECT_EQ(audio.sample_loaded[slot], 1u);
        expected_address += sample->byte_count;
        expected_bytes += sample->byte_count;
    }
    EXPECT_EQ(expected_bytes, P3_PS1_AUDIO_BANK_BYTES);
    EXPECT_EQ(audio.bank_bytes, P3_PS1_AUDIO_BANK_BYTES);
    EXPECT_EQ(audio.spu_end, P3_PS1_AUDIO_SPU_DATA_START + P3_PS1_AUDIO_BANK_BYTES);
}

static void expect_upload_failed(P3Ps1Audio *audio)
{
    EXPECT_EQ(audio->uploaded, 0u);
    EXPECT_EQ(audio->dropped_events, 1u);
    for (uint8_t slot = 0u; slot < (uint8_t)P3_AUDIO_SFX_SLOT_COUNT; slot++) {
        EXPECT_EQ(audio->sample_loaded[slot], 0u);
    }
}

static void test_bank_upload_failures_are_not_marked_loaded(void)
{
    P3Ps1Audio audio;

    fake_reset();
    p3_ps1_audio_init(&audio);
    fake_transfer_start_result = 0u;
    p3_ps1_audio_upload(&audio);
    expect_upload_failed(&audio);
    EXPECT_EQ(upload_count, 0);

    fake_reset();
    p3_ps1_audio_init(&audio);
    fake_write_result = (int)P3_PS1_AUDIO_BANK_BYTES - 64;
    p3_ps1_audio_upload(&audio);
    expect_upload_failed(&audio);
    EXPECT_EQ(upload_count, 1);

    fake_reset();
    p3_ps1_audio_init(&audio);
    fake_transfer_wait_result = 0;
    p3_ps1_audio_upload(&audio);
    expect_upload_failed(&audio);
    EXPECT_EQ(upload_count, 1);

    fake_reset();
    p3_ps1_audio_init(&audio);
    test_spu_dma_chcr = 1u << 24u;
    p3_ps1_audio_upload(&audio);
    expect_upload_failed(&audio);
    EXPECT_EQ(test_spu_dma_chcr, 0x00000201u);
}

static void test_all_takeover_slots_key_expected_voices(void)
{
    static const char *const ids[] = {
        P3_AUDIO_SFX_OOPS_MODERN,
        P3_AUDIO_SFX_OOPS_2000S,
        P3_AUDIO_SFX_OOPS_1980S,
        P3_AUDIO_SFX_OOPS_1950S,
        P3_AUDIO_SFX_GOOD_BOY_1950S,
        P3_AUDIO_SFX_GOOD_BOY_1980S,
        P3_AUDIO_SFX_GOOD_BOY_2000S,
        P3_AUDIO_SFX_GOOD_BOY_MODERN,
    };
    static const uint8_t slots[] = {11u, 10u, 9u, 8u, 12u, 13u, 14u, 15u};
    P3Ps1Audio audio;
    P3AudioList list;
    uint8_t index;

    fake_reset();
    p3_ps1_audio_init(&audio);
    p3_ps1_audio_upload(&audio);

    for (index = 0u; index < 8u; index++) {
        uint8_t voice = index;
        uint8_t slot = slots[index];
        uint16_t voice_mask = (uint16_t)(1u << voice);

        p3_audio_list_init(&list);
        EXPECT_TRUE(p3_audio_push_sfx(&list, ids[index], P3_AUDIO_VOLUME_MAX, 0));
        p3_ps1_audio_play_list(&audio, &list);

        EXPECT_EQ(test_spu_key_off_1, voice_mask);
        EXPECT_EQ(test_spu_key_on_1, voice_mask);
        EXPECT_EQ(test_spu_key_off_2, 0u);
        EXPECT_EQ(test_spu_key_on_2, 0u);
        EXPECT_EQ(test_spu_freq[voice], audio.sample_pitch[slot]);
        EXPECT_EQ(test_spu_addr[voice], getSPUAddr(audio.sample_spu_addr[slot]));
        EXPECT_EQ(test_spu_vol_l[voice], P3_PS1_AUDIO_MAX_VOLUME);
        EXPECT_EQ(test_spu_vol_r[voice], P3_PS1_AUDIO_MAX_VOLUME);
        EXPECT_EQ(test_spu_adsr_1[voice], 0x00ffu);
        EXPECT_EQ(test_spu_adsr_2[voice], 0u);
        EXPECT_EQ(audio.played_events, (uint32_t)index + 1u);
    }
    EXPECT_EQ(audio.next_voice, 0u);
    EXPECT_EQ(audio.dropped_events, 0u);
}

int main(void)
{
    test_bank_upload_contract();
    test_bank_upload_failures_are_not_marked_loaded();
    test_all_takeover_slots_key_expected_voices();

    if (failures != 0) {
        fprintf(stderr, "%d PS1 audio test(s) failed\n", failures);
        return 1;
    }
    printf("all PS1 audio tests passed\n");
    return 0;
}
