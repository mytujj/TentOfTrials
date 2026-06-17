#include "buddy.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <errno.h>

static inline size_t round_up_pow2(size_t x)
{
    if (x == 0) return 1;
    x--;
    x |= x >> 1;
    x |= x >> 2;
    x |= x >> 4;
    x |= x >> 8;
    x |= x >> 16;
#if SIZE_MAX > 0xFFFFFFFF
    x |= x >> 32;
#endif
    return x + 1;
}

static inline size_t order_of(size_t x)
{
    size_t order = 0;
    while (x > 1) {
        x >>= 1;
        order++;
    }
    return order;
}

static inline size_t block_size(size_t order)
{
    return (size_t)1 << order;
}

static inline void *buddy_ptr(buddy_t *buddy, void *ptr)
{
    size_t offset = (size_t)((unsigned char *)ptr - (unsigned char *)buddy->pool);
    size_t order = ((buddy_block_t *)ptr)->order;
    size_t blk_size = block_size(order);
    return (unsigned char *)buddy->pool + (offset ^ blk_size);
}

static size_t largest_free(buddy_t *buddy)
{
    for (int i = (int)buddy->max_order; i >= (int)BUDDY_MIN_ORDER; i--) {
        if (buddy->free_lists[i]) {
            return block_size((size_t)i);
        }
    }
    return 0;
}

static int split_block(buddy_t *buddy, size_t target_order)
{
    for (size_t order = target_order + 1; order <= buddy->max_order; order++) {
        if (!buddy->free_lists[order]) continue;

        buddy_block_t *block = buddy->free_lists[order];
        buddy->free_lists[order] = block->next;

        while (order > target_order) {
            size_t half = block_size(order) / 2;

            buddy_block_t *right = (buddy_block_t *)((unsigned char *)block + half);
            right->order = order - 1;
            right->free = 1;
            right->magic = BUDDY_MAGIC;
            right->next = buddy->free_lists[order - 1];
            buddy->free_lists[order - 1] = right;

            order--;
        }

        block->order = target_order;
        block->free = 1;
        block->magic = BUDDY_MAGIC;
        block->next = buddy->free_lists[target_order];
        buddy->free_lists[target_order] = block;

        return 1;
    }
    return 0;
}

buddy_t *buddy_create(size_t total_size)
{
    if (total_size == 0) {
        total_size = (size_t)1 << BUDDY_DEFAULT_ORDER;
    }

    total_size = round_up_pow2(total_size);
    if (total_size < block_size(BUDDY_MIN_ORDER)) {
        total_size = block_size(BUDDY_MIN_ORDER);
    }

    buddy_t *buddy = calloc(1, sizeof(buddy_t));
    if (!buddy) return NULL;

    int mmap_flags = MAP_PRIVATE | MAP_ANONYMOUS;
    int mmap_prot = PROT_READ | PROT_WRITE;

#ifdef MAP_HUGETLB
    /* try huge pages for large pools */
    if (total_size >= (size_t)2 * 1024 * 1024) {
        mmap_flags |= MAP_HUGETLB;
    }
#endif

    void *pool = mmap(NULL, total_size, mmap_prot, mmap_flags, -1, 0);
    if (pool == MAP_FAILED) {
#ifdef MAP_HUGETLB
        mmap_flags &= ~MAP_HUGETLB;
        pool = mmap(NULL, total_size, mmap_prot, mmap_flags, -1, 0);
        if (pool == MAP_FAILED) {
            free(buddy);
            return NULL;
        }
#else
        free(buddy);
        return NULL;
#endif
    }

    buddy->pool = pool;
    buddy->pool_size = total_size;
    buddy->max_order = order_of(total_size);

    memset(buddy->free_lists, 0, sizeof(buddy->free_lists));

    buddy_block_t *initial = (buddy_block_t *)pool;
    initial->magic = BUDDY_MAGIC;
    initial->order = buddy->max_order;
    initial->free = 1;
    initial->next = NULL;
    buddy->free_lists[buddy->max_order] = initial;

    buddy->stats.total_size = total_size;
    buddy->stats.free_size = total_size;
    buddy->stats.allocated_size = 0;
    buddy->stats.alloc_count = 0;
    buddy->stats.free_count = 0;
    buddy->stats.largest_free_block = total_size;
    buddy->stats.fragmentation_percent = 0.0f;

    return buddy;
}

void buddy_destroy(buddy_t *buddy)
{
    if (!buddy) return;
    if (buddy->pool) {
        munmap(buddy->pool, buddy->pool_size);
    }
    memset(&buddy->stats, 0, sizeof(buddy_stats_t));
    free(buddy);
}

void *buddy_alloc(buddy_t *buddy, size_t size)
{
    if (!buddy || size == 0) return NULL;

    size_t header_size = sizeof(buddy_block_t);

    if (size < 1) size = 1;

    size_t required = size + header_size;
    if (required < header_size) return NULL;
    if (required > buddy->pool_size) return NULL;

    size_t block_sz = round_up_pow2(required);
    if (block_sz < block_size(BUDDY_MIN_ORDER)) {
        block_sz = block_size(BUDDY_MIN_ORDER);
    }

    size_t target_order = order_of(block_sz);
    if (target_order > buddy->max_order) return NULL;

    if (!buddy->free_lists[target_order]) {
        if (!split_block(buddy, target_order)) return NULL;
    }

    if (!buddy->free_lists[target_order]) return NULL;

    buddy_block_t *block = buddy->free_lists[target_order];
    buddy->free_lists[target_order] = block->next;

    block->free = 0;
    block->next = NULL;

    buddy->stats.free_size -= block_size(target_order);
    buddy->stats.allocated_size += block_size(target_order);
    buddy->stats.alloc_count++;
    buddy->stats.largest_free_block = largest_free(buddy);
    if (buddy->stats.total_size > 0) {
        buddy->stats.fragmentation_percent =
            100.0f * (1.0f - (float)buddy->stats.largest_free_block /
                              (float)buddy->stats.free_size);
    }

    return (unsigned char *)block + header_size;
}

void *buddy_calloc(buddy_t *buddy, size_t nmemb, size_t size)
{
    size_t total = nmemb * size;
    if (nmemb && total / nmemb != size) return NULL;
    void *ptr = buddy_alloc(buddy, total);
    if (ptr) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void buddy_free(buddy_t *buddy, void *ptr)
{
    if (!buddy || !ptr) return;
    if ((unsigned char *)ptr < (unsigned char *)buddy->pool ||
        (unsigned char *)ptr >= (unsigned char *)buddy->pool + buddy->pool_size) {
        return;
    }

    buddy_block_t *block = (buddy_block_t *)((unsigned char *)ptr - sizeof(buddy_block_t));
    if (block->magic != BUDDY_MAGIC || block->free) {
        return;
    }

    size_t original_order = block->order;
    size_t order = original_order;
    size_t blk_size = block_size(order);

    block->free = 1;
    block->next = NULL;

    while (order < buddy->max_order) {
        buddy_block_t *bud = (buddy_block_t *)buddy_ptr(buddy, block);

        if ((unsigned char *)bud < (unsigned char *)buddy->pool ||
            (unsigned char *)bud + blk_size >
                (unsigned char *)buddy->pool + buddy->pool_size) {
            break;
        }

        if (bud->magic != BUDDY_MAGIC || !bud->free || bud->order != order) {
            break;
        }

        buddy_block_t *prev = NULL;
        buddy_block_t *curr = buddy->free_lists[order];
        while (curr) {
            if (curr == bud) {
                if (prev) {
                    prev->next = curr->next;
                } else {
                    buddy->free_lists[order] = curr->next;
                }
                break;
            }
            prev = curr;
            curr = curr->next;
        }

        if (!curr) break;

        if ((unsigned char *)bud < (unsigned char *)block) {
            block = bud;
        }

        block->order = order + 1;
        block->free = 1;
        block->magic = BUDDY_MAGIC;
        block->next = NULL;

        order++;
        blk_size = block_size(order);
    }

    block->next = buddy->free_lists[order];
    buddy->free_lists[order] = block;

    buddy->stats.allocated_size -= block_size(original_order);
    buddy->stats.free_size += block_size(original_order);
    buddy->stats.free_count++;
    buddy->stats.largest_free_block = largest_free(buddy);
    if (buddy->stats.total_size > 0) {
        buddy->stats.fragmentation_percent =
            100.0f * (1.0f - (float)buddy->stats.largest_free_block /
                              (float)buddy->stats.free_size);
    }
}

buddy_stats_t buddy_get_stats(const buddy_t *buddy)
{
    return buddy->stats;
}

void buddy_reset(buddy_t *buddy)
{
    if (!buddy) return;

    memset(buddy->free_lists, 0, sizeof(buddy->free_lists));

    buddy_block_t *initial = (buddy_block_t *)buddy->pool;
    initial->magic = BUDDY_MAGIC;
    initial->order = buddy->max_order;
    initial->free = 1;
    initial->next = NULL;
    buddy->free_lists[buddy->max_order] = initial;

    buddy->stats.free_size = buddy->pool_size;
    buddy->stats.allocated_size = 0;
    buddy->stats.alloc_count = 0;
    buddy->stats.free_count = 0;
    buddy->stats.largest_free_block = buddy->pool_size;
    buddy->stats.fragmentation_percent = 0.0f;
}
