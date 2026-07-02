#include "p3_storage.h"

P3StorageStatus p3_storage_load(P3Storage *storage, P3SaveData *out_save)
{
    if (storage == 0 || storage->load == 0 || out_save == 0) {
        return P3_STORAGE_FAILED;
    }
    return storage->load(storage->user, out_save);
}

P3StorageStatus p3_storage_save(P3Storage *storage, const P3SaveData *save)
{
    if (storage == 0 || storage->save == 0 || save == 0) {
        return P3_STORAGE_FAILED;
    }
    return storage->save(storage->user, save);
}

const char *p3_storage_status_name(P3StorageStatus status)
{
    switch (status) {
    case P3_STORAGE_OK: return "ok";
    case P3_STORAGE_NO_SAVE: return "no_save";
    case P3_STORAGE_CORRUPT: return "corrupt";
    case P3_STORAGE_FAILED: return "failed";
    case P3_STORAGE_NO_CARD: return "no_card";
    case P3_STORAGE_FULL: return "full";
    default: return "unknown";
    }
}
