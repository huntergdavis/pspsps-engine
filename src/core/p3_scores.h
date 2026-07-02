#ifndef P3_SCORES_H
#define P3_SCORES_H

#include <stdint.h>

#define P3_SCORE_CAPACITY 10u
#define P3_SCORE_NAME_LEN 3u

typedef enum P3ScoreSort {
    P3_SCORE_HIGHER_BETTER = 0,
    P3_SCORE_LOWER_BETTER
} P3ScoreSort;

typedef struct P3ScoreEntry {
    int32_t value;
    uint32_t order;
    char name[P3_SCORE_NAME_LEN + 1u];
} P3ScoreEntry;

typedef struct P3ScoreTable {
    P3ScoreSort sort;
    uint32_t count;
    uint32_t next_order;
    P3ScoreEntry entries[P3_SCORE_CAPACITY];
} P3ScoreTable;

void p3_scores_init(P3ScoreTable *table, P3ScoreSort sort);
int p3_scores_insert(P3ScoreTable *table, int32_t value, const char *name);
int p3_scores_insert_rank(P3ScoreTable *table, int32_t value, const char *name, uint32_t *out_rank);
const P3ScoreEntry *p3_scores_entry(const P3ScoreTable *table, uint32_t index);

#endif
