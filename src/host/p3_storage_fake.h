#ifndef P3_STORAGE_FAKE_H
#define P3_STORAGE_FAKE_H

#include "p3_storage.h"

typedef struct P3StorageFake {
    uint8_t bytes[P3_SAVE_MAX_BYTES];
    size_t size;
    int has_save;
    int fail_load;
    int fail_save;
} P3StorageFake;

void p3_storage_fake_init(P3StorageFake *fake);
P3Storage p3_storage_fake_as_storage(P3StorageFake *fake);
void p3_storage_fake_corrupt(P3StorageFake *fake);

#endif

