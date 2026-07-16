#ifndef TEST_PSXSPU_H
#define TEST_PSXSPU_H

#include <stdint.h>

#define SPU_TRANSFER_BY_DMA 1
#define SPU_TRANSFER_WAIT 1

extern uint16_t test_spu_key_off_1;
extern uint16_t test_spu_key_off_2;
extern uint16_t test_spu_key_on_1;
extern uint16_t test_spu_key_on_2;
extern uint16_t test_spu_freq[8];
extern uint16_t test_spu_addr[8];
extern uint16_t test_spu_vol_l[8];
extern uint16_t test_spu_vol_r[8];
extern uint16_t test_spu_adsr_1[8];
extern uint16_t test_spu_adsr_2[8];
extern uint32_t test_spu_dma_chcr;

#define SPU_KEY_OFF1 test_spu_key_off_1
#define SPU_KEY_OFF2 test_spu_key_off_2
#define SPU_KEY_ON1 test_spu_key_on_1
#define SPU_KEY_ON2 test_spu_key_on_2
#define SPU_CH_FREQ(voice) test_spu_freq[(voice)]
#define SPU_CH_ADDR(voice) test_spu_addr[(voice)]
#define SPU_CH_VOL_L(voice) test_spu_vol_l[(voice)]
#define SPU_CH_VOL_R(voice) test_spu_vol_r[(voice)]
#define SPU_CH_ADSR1(voice) test_spu_adsr_1[(voice)]
#define SPU_CH_ADSR2(voice) test_spu_adsr_2[(voice)]
#define DMA_CHCR(channel) test_spu_dma_chcr

#define getSPUAddr(address) ((uint16_t)((address) >> 3u))
#define getSPUSampleRate(rate) ((uint16_t)(((uint32_t)(rate) << 12u) / 44100u))

void SpuInit(void);
void SpuSetCommonMasterVolume(int16_t left, int16_t right);
void SpuSetCommonCDVolume(int16_t left, int16_t right);
int SpuSetTransferMode(int mode);
uint32_t SpuSetTransferStartAddr(uint32_t address);
int SpuWrite(const uint32_t *data, uint32_t size);
int SpuIsTransferCompleted(int mode);

#endif
