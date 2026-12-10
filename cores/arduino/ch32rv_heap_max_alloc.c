/* The largest block one malloc() can hand out now (internal/ch32rv_ram.h):
 * worked out from picolibc's malloc (malloc.c and local-malloc.h, picolibc
 * 1.8, built without the small-block buckets) as it would serve the
 * request - from the free list, by growing the free chunk that ends at the
 * heap's top, or from fresh heap - without allocating anything. */
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

#include "internal/ch32rv_heap.h"
#include "internal/ch32rv_ram.h"

/* picolibc's own (local-malloc.h): a chunk is a size word (bit 0: free)
 * followed by the block malloc returns, which is aligned to max_align_t; the
 * free list is in address order. */
typedef struct chunk {
    struct chunk *next;
} chunk_t;
extern chunk_t *__malloc_free_list;
extern char *__malloc_sbrk_top;

#define HEAD sizeof(size_t)
#define ALIGN _Alignof(max_align_t)
#define ALIGN_UP(x) (((x) + ALIGN - 1u) & ~(uintptr_t)(ALIGN - 1u))
#define ALIGN_DOWN(x) ((x) & ~(uintptr_t)(ALIGN - 1u))
/* The smallest chunk: the size word and the free list's link. */
#define CHUNK_MIN ALIGN_UP(sizeof(chunk_t) + HEAD)

extern char _end[];
extern char _heap_end[];

#if defined(CH32RV_RUN_V5F)
void ch32rv_heap_lock(void);
void ch32rv_heap_unlock(void);
#else
static inline void ch32rv_heap_lock(void) {}
static inline void ch32rv_heap_unlock(void) {}
#endif

static inline size_t chunk_bytes(const chunk_t *c)
{
    return ((const size_t *)c)[-1] & ~(size_t)1;
}

/* How far sbrk() lets the heap's top go (ch32rv_sbrk.c). With a stack margin
 * set the stack pointer of this call stands in for malloc's, a few dozen bytes
 * deeper. */
static uintptr_t heap_limit(void)
{
    uintptr_t limit = (uintptr_t)_heap_end;
    if (ch32rv_heap_stack_margin) {
        uintptr_t sp;
        __asm__ volatile("mv %0, sp" : "=r"(sp));
        if (sp > (uintptr_t)_end && sp - ch32rv_heap_stack_margin < limit) {
            limit = sp - ch32rv_heap_stack_margin;
        }
    }
    return limit;
}

uint32_t ch32rv_heap_max_alloc(void)
{
    size_t best = 0;
    ch32rv_heap_lock();
    const uintptr_t brk = (uintptr_t)sbrk(0);
    const uintptr_t limit = heap_limit();
    const uintptr_t room = limit > brk ? limit - brk : 0u;
    const chunk_t *last = NULL;
    for (const chunk_t *c = __malloc_free_list; c != NULL; c = c->next) {
        const size_t n = chunk_bytes(c) - HEAD;
        if (n > best) {
            best = n;
        }
        last = c;
    }
    /* The last free chunk, if it ends at the heap's top, grows by what is
     * missing (at least a smallest chunk). */
    if (last != NULL && (const char *)last - HEAD + chunk_bytes(last) == __malloc_sbrk_top) {
        const uintptr_t add = ALIGN_DOWN(room);
        if (add >= CHUNK_MIN && chunk_bytes(last) + add - HEAD > best) {
            best = chunk_bytes(last) + add - HEAD;
        }
    }
    /* A fresh chunk from sbrk(), its block aligned. */
    const uintptr_t adjust = ALIGN_UP(brk + HEAD) - HEAD - brk;
    if (room >= adjust) {
        const uintptr_t fresh = ALIGN_DOWN(room - adjust);
        if (fresh >= CHUNK_MIN && fresh - HEAD > best) {
            best = fresh - HEAD;
        }
    }
    ch32rv_heap_unlock();
    return (uint32_t)best;
}
