#ifndef TEST_PSXCD_H
#define TEST_PSXCD_H

#include <stdint.h>

typedef enum CdlCommand {
    CdlNop = 0x01,
    CdlSetloc = 0x02,
    CdlReadN = 0x06,
    CdlDemute = 0x0c,
    CdlSetfilter = 0x0d,
    CdlSetmode = 0x0e,
    CdlGetparam = 0x0f,
    CdlReadS = 0x1b
} CdlCommand;

typedef enum CdlStatFlag {
    CdlStatError = 1 << 0,
    CdlStatStandby = 1 << 1,
    CdlStatRead = 1 << 5
} CdlStatFlag;

typedef enum CdlModeFlag {
    CdlModeSF = 1 << 3,
    CdlModeSize = 1 << 5,
    CdlModeRT = 1 << 6,
    CdlModeSpeed = 1 << 7
} CdlModeFlag;

typedef enum CdlIntrResult {
    CdlNoIntr = 0,
    CdlDataReady = 1,
    CdlComplete = 2,
    CdlAcknowledge = 3,
    CdlDataEnd = 4,
    CdlDiskError = 5
} CdlIntrResult;

typedef struct CdlLOC {
    uint8_t minute;
    uint8_t second;
    uint8_t sector;
    uint8_t track;
} CdlLOC;

typedef struct CdlATV {
    uint8_t val0;
    uint8_t val1;
    uint8_t val2;
    uint8_t val3;
} CdlATV;

typedef struct CdlFILE {
    CdlLOC pos;
    int size;
    char name[16];
} CdlFILE;

typedef struct CdlFILTER {
    uint8_t file;
    uint8_t chan;
    uint16_t pad;
} CdlFILTER;

typedef void (*CdlCB)(CdlIntrResult, uint8_t *);

int CdControlB(CdlCommand cmd, const void *param, uint8_t *result);
int CdStatus(void);
int CdGetSector(void *madr, int size);
int CdMix(const CdlATV *vol);
int CdSearchFile(CdlFILE *file, const char *name);
int CdPosToInt(CdlLOC *loc);
CdlCB CdReadyCallback(CdlCB func);
CdlCB CdAutoPauseCallback(CdlCB func);

#endif
