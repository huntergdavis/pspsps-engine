#ifndef P3_PS1_STORAGE_H
#define P3_PS1_STORAGE_H

#include "p3_storage.h"

typedef struct P3Ps1Storage {
    const char *last_message;
} P3Ps1Storage;

void p3_ps1_storage_init(P3Ps1Storage *storage);
P3Storage p3_ps1_storage_as_storage(P3Ps1Storage *storage);
const char *p3_ps1_storage_last_message(const P3Ps1Storage *storage);

#endif
