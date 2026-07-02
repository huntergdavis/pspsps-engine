#include "p3_storage_fake.h"

#include <string.h>

static P3StorageStatus fake_load(void *user, P3SaveData *out_save)
{
    P3StorageFake *fake = (P3StorageFake *)user;
    P3SaveStatus status;

    if (fake->fail_load) {
        return P3_STORAGE_FAILED;
    }
    if (!fake->has_save) {
        return P3_STORAGE_NO_SAVE;
    }

    status = p3_save_decode(out_save, fake->bytes, fake->size);
    if (status == P3_SAVE_OK) {
        return P3_STORAGE_OK;
    }
    if (status == P3_SAVE_INVALID || status == P3_SAVE_TOO_SMALL) {
        return P3_STORAGE_CORRUPT;
    }
    return P3_STORAGE_FAILED;
}

static P3StorageStatus fake_save(void *user, const P3SaveData *save)
{
    P3StorageFake *fake = (P3StorageFake *)user;
    size_t size;

    if (fake->fail_save) {
        return P3_STORAGE_FAILED;
    }

    size = p3_save_encode(save, fake->bytes, sizeof(fake->bytes));
    if (size == 0u) {
        return P3_STORAGE_FAILED;
    }

    fake->size = size;
    fake->has_save = 1;
    return P3_STORAGE_OK;
}

void p3_storage_fake_init(P3StorageFake *fake)
{
    memset(fake, 0, sizeof(*fake));
}

P3Storage p3_storage_fake_as_storage(P3StorageFake *fake)
{
    P3Storage storage;
    storage.user = fake;
    storage.load = fake_load;
    storage.save = fake_save;
    return storage;
}

void p3_storage_fake_corrupt(P3StorageFake *fake)
{
    if (fake->size > 0u) {
        fake->bytes[fake->size - 1u] ^= 0x01u;
    }
}

