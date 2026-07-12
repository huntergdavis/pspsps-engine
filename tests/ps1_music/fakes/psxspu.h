#ifndef TEST_PSXSPU_H
#define TEST_PSXSPU_H

#include <stdint.h>

extern uint16_t test_spu_ctrl;

#define SPU_CTRL test_spu_ctrl
#define SpuSetCommonCDVolume(left, right) test_spu_set_common_cd_volume((left), (right))

void test_spu_set_common_cd_volume(int16_t left, int16_t right);

#endif
