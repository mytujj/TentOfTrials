#ifndef FRAILBOX_BUDDY_H
#define FRAILBOX_BUDDY_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BUDDY_MAGIC 0xB0D4C0DE
#define BUDDY_MIN_ORDER 5
#define BUDDY_DEFAULT_ORDER 24

typedef struct buddy_block {
    size_t magic;
    size_t order;
    int free;
    struct buddy_block *next;
} buddy_block_t;

typedef struct buddy_stats {
    size_t total_size;
    size_t free_size;
    size_t allocated_size;
    size_t alloc_count;
    size_t free_count;
    size_t largest_free_block;
    float fragmentation_percent;
} buddy_stats_t;

typedef struct buddy {
    void *pool;
    size_t pool_size;
    size_t max_order;
    buddy_block_t *free_lists[32];
    buddy_stats_t stats;
} buddy_t;

buddy_t *buddy_create(size_t total_size);
void     buddy_destroy(buddy_t *buddy);

void   *buddy_alloc(buddy_t *buddy, size_t size);
void   *buddy_calloc(buddy_t *buddy, size_t nmemb, size_t size);
void    buddy_free(buddy_t *buddy, void *ptr);

buddy_stats_t buddy_get_stats(const buddy_t *buddy);
void          buddy_reset(buddy_t *buddy);

#ifdef __cplusplus
}
#endif

#endif
