#include "p3_scores.h"

#include <string.h>

static int score_is_better(P3ScoreSort sort, int32_t a, int32_t b)
{
    if (sort == P3_SCORE_LOWER_BETTER) {
        return a < b;
    }
    return a > b;
}

static void score_copy_name(char out[P3_SCORE_NAME_LEN + 1u], const char *name)
{
    uint32_t i;

    for (i = 0u; i < P3_SCORE_NAME_LEN; i++) {
        char ch = (name != 0 && name[i] != '\0') ? name[i] : ' ';
        out[i] = ch;
        if (name == 0 || name[i] == '\0') {
            i++;
            break;
        }
    }
    for (; i < P3_SCORE_NAME_LEN; i++) {
        out[i] = ' ';
    }
    out[P3_SCORE_NAME_LEN] = '\0';
}

void p3_scores_init(P3ScoreTable *table, P3ScoreSort sort)
{
    memset(table, 0, sizeof(*table));
    table->sort = sort;
}

int p3_scores_insert_rank(P3ScoreTable *table, int32_t value, const char *name, uint32_t *out_rank)
{
    uint32_t insert_at = table->count;
    uint32_t i;
    P3ScoreEntry entry;

    if (out_rank != 0) {
        *out_rank = 0u;
    }

    for (i = 0u; i < table->count; i++) {
        if (score_is_better(table->sort, value, table->entries[i].value)) {
            insert_at = i;
            break;
        }
    }

    if (insert_at >= P3_SCORE_CAPACITY) {
        return 0;
    }

    entry.value = value;
    entry.order = table->next_order++;
    score_copy_name(entry.name, name);

    if (table->count < P3_SCORE_CAPACITY) {
        table->count++;
    }

    for (i = table->count - 1u; i > insert_at; i--) {
        table->entries[i] = table->entries[i - 1u];
    }
    table->entries[insert_at] = entry;
    if (out_rank != 0) {
        *out_rank = insert_at + 1u;
    }
    return 1;
}

int p3_scores_insert(P3ScoreTable *table, int32_t value, const char *name)
{
    return p3_scores_insert_rank(table, value, name, 0);
}

const P3ScoreEntry *p3_scores_entry(const P3ScoreTable *table, uint32_t index)
{
    if (index >= table->count) {
        return 0;
    }
    return &table->entries[index];
}
