#ifndef P3_STORAGE_H
#define P3_STORAGE_H

#include "p3_save.h"

typedef enum P3StorageStatus {
    P3_STORAGE_OK = 0,
    P3_STORAGE_NO_SAVE,
    P3_STORAGE_CORRUPT,
    P3_STORAGE_FAILED,
    P3_STORAGE_NO_CARD,
    P3_STORAGE_FULL
} P3StorageStatus;

typedef struct P3Storage {
    void *user;
    P3StorageStatus (*load)(void *user, P3SaveData *out_save);
    P3StorageStatus (*save)(void *user, const P3SaveData *save);
} P3Storage;

P3StorageStatus p3_storage_load(P3Storage *storage, P3SaveData *out_save);
P3StorageStatus p3_storage_save(P3Storage *storage, const P3SaveData *save);
const char *p3_storage_status_name(P3StorageStatus status);

#endif
