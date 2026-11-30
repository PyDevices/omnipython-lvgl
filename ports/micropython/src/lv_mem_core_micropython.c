/**
 * @file lv_malloc_core.c
 */

/*********************
 *      INCLUDES
 *********************/
#include "lvgl/lvgl.h"
#if LV_USE_STDLIB_MALLOC == LV_STDLIB_MICROPYTHON_OVERRIDE
#include <py/mpconfig.h>
#include <py/misc.h>
#include <py/gc.h>
#include <py/mpstate.h>
#include <string.h>

// LVGL's allocations come from TLSF pools kept inside GC-heap blocks, not
// from gc_alloc() one by one, when the build sets LVMP_POOL_TLSF to 1
// (lvmp_pool.h).
//
// gc_alloc() finds room by walking the allocation table from the first free
// block, and LVGL's thousands of small, long-lived blocks leave the table
// full of one-block holes. On an ESP32-S3 with its heap in PSRAM a 64-byte
// allocation took ~90 us and a 2 KB one ~1.3 ms, and creating one LVGL
// widget ~1-2.5 ms: a 30-row list took 2 s to build (Waveshare LCD-7,
// 2026-09-25). TLSF allocates in O(1).
//
// The pools are ordinary GC blocks, reachable through a root pointer, so the
// collector still scans every byte of LVGL's memory: a Python wrapper or
// callback that only lv_obj_t.user_data refers to stays alive, as with
// gc_alloc(). Allocations of LVMP_POOL_BIG bytes or more, and anything that
// does not fit, still go to gc_alloc().
//
// The allocator is LVGL's own TLSF (lv_tlsf.c, built for this in lvmp_tlsf.c).
// STM32H743 with a 28 MB GC heap in SDRAM: a full-screen refresh of 48 buttons
// took 54 ms with a fresh heap and 575 ms once 2 MB of bytearrays sat behind a
// free block, every LVGL allocation walking the table past them
// (mpy-lvgl-boards, 2026-11-02).
#include "lvmp_pool.h"

#if LVMP_POOL
// lv_tlsf.h declares these only with LV_STDLIB_BUILTIN.
typedef void * lv_tlsf_t;
lv_tlsf_t lv_tlsf_create_with_pool(void * mem, size_t bytes);
void * lv_tlsf_malloc(lv_tlsf_t tlsf, size_t bytes);
void * lv_tlsf_realloc(lv_tlsf_t tlsf, void * ptr, size_t size);
size_t lv_tlsf_free(lv_tlsf_t tlsf, const void * ptr);
size_t lv_tlsf_block_size(void * ptr);
typedef lv_tlsf_t lvmp_heap_t;
#define lvmp_heap_register(mem, bytes) lv_tlsf_create_with_pool((mem), (bytes))
#define lvmp_heap_malloc lv_tlsf_malloc
#define lvmp_heap_realloc lv_tlsf_realloc
#define lvmp_heap_free(h, p) ((void)lv_tlsf_free((h), (p)))
#define lvmp_heap_size(h, p) lv_tlsf_block_size(p)
#endif

#if LVMP_POOL

// The pools' GC blocks are kept reachable (and so everything LVGL stores in
// them) by the root pointer lvmp_pool_mem, registered in lvgl_micropython_build.c:
// make builds do not scan this file (SRC_USERMOD_LIB_C) for root pointers.

static lvmp_heap_t lvmp_heaps[LVMP_POOL_MAX];
static uint8_t *lvmp_start[LVMP_POOL_MAX];
static uint8_t *lvmp_end[LVMP_POOL_MAX];
static int lvmp_n;

static void lvmp_pools_reset(void)
{
    for (int i = 0; i < LVMP_POOL_MAX; i++) {
        MP_STATE_VM(lvmp_pool_mem)[i] = NULL;
        lvmp_heaps[i] = NULL;
        lvmp_start[i] = lvmp_end[i] = NULL;
    }
    lvmp_n = 0;
}

static int lvmp_pool_of(const void * p)
{
    const uint8_t *b = p;
    for (int i = 0; i < lvmp_n; i++) {
        if (b >= lvmp_start[i] && b < lvmp_end[i]) {
            return i;
        }
    }
    return -1;
}

static bool lvmp_pool_add(void)
{
    if (lvmp_n >= LVMP_POOL_MAX) {
        return false;
    }
    size_t bytes = (size_t)LVMP_POOL_FIRST << lvmp_n;
    if (bytes > LVMP_POOL_BYTES) {
        bytes = LVMP_POOL_BYTES;
    }
    void *mem = gc_alloc(bytes, 0);
    if (mem == NULL) {
        return false;
    }
    lvmp_heap_t h = lvmp_heap_register(mem, bytes);
    if (h == NULL) {
        gc_free(mem);
        return false;
    }
    MP_STATE_VM(lvmp_pool_mem)[lvmp_n] = mem;
    lvmp_heaps[lvmp_n] = h;
    lvmp_start[lvmp_n] = mem;
    lvmp_end[lvmp_n] = (uint8_t *)mem + bytes;
    lvmp_n++;
    return true;
}

static void *lvmp_pool_malloc(size_t size)
{
    if (size >= LVMP_POOL_BIG) {
        return NULL;
    }
    for (int i = 0; i < lvmp_n; i++) {
        void *p = lvmp_heap_malloc(lvmp_heaps[i], size);
        if (p != NULL) {
            return p;
        }
    }
    if (lvmp_pool_add()) {
        return lvmp_heap_malloc(lvmp_heaps[lvmp_n - 1], size);
    }
    return NULL;
}
#endif /* LVMP_POOL */
/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_mem_init(void)
{
#if LVMP_POOL
    // A fresh LVGL lifetime (first import, or lv.init() after lv.deinit() or
    // a soft reset): the previous pools, if any, were GC memory that is gone
    // or about to be.
    lvmp_pools_reset();
#endif
}

void lv_mem_deinit(void)
{
#if LVMP_POOL
    lvmp_pools_reset();
#endif
}

lv_mem_pool_t lv_mem_add_pool(void * mem, size_t bytes)
{
    /*Not supported*/
    LV_UNUSED(mem);
    LV_UNUSED(bytes);
    return NULL;
}

void lv_mem_remove_pool(lv_mem_pool_t pool)
{
    /*Not supported*/
    LV_UNUSED(pool);
    return;
}

// The size of the last allocation that failed, or 0. LVGL is given NULL, as
// its allocator contract says, and its own checks decide what happens next;
// when one of them is a failed assert, lv_assert_micropython.c raises
// MemoryError for this size rather than a bare RuntimeError.
size_t lvmp_failed_alloc_size;

static void *lvmp_note(void *p, size_t size)
{
    lvmp_failed_alloc_size = (p == NULL && size != 0) ? size : 0;
    return p;
}

// gc_alloc(), gc_realloc() and gc_free() on every build, never m_malloc()
// and m_realloc(): those raise MemoryError, and a raise from here unwinds
// through LVGL's C frames in the middle of a render. On an RP2040 that left
// the software draw unit marked busy with a task it would never finish, and
// the next refresh waited for it forever with the scheduler, and so USB,
// stopped. LVGL handles NULL itself: a layer buffer it can't allocate fails
// that one draw task.

void * lv_malloc_core(size_t size)
{
#if LVMP_POOL
    void *pooled = lvmp_pool_malloc(size);
    if (pooled != NULL) {
        return lvmp_note(pooled, size);
    }
#endif
    // 0, not true: gc_alloc()'s second argument is alloc_flags, and 1 is
    // GC_ALLOC_FLAG_HAS_FINALISER. An LVGL struct is not an mp_obj_base_t, so
    // flagging it made gc_sweep_run_finalisers read its first word as a type
    // pointer and call mp_load_method_maybe() on whatever that happened to be
    // -- SIGBUS in gc.collect() after an lv.deinit()/lv.init() cycle, once a
    // block freed in the first lifetime came back with a different first word
    // (PyDevices/lvgl-micropython#10).
    return lvmp_note(gc_alloc(size, 0), size);
}

void * lv_realloc_core(void * p, size_t new_size)
{
#if LVMP_POOL
    int pool = p != NULL ? lvmp_pool_of(p) : -1;
    if (pool >= 0) {
        void *q = lvmp_heap_realloc(lvmp_heaps[pool], p, new_size);
        if (q != NULL || new_size == 0) {
            return lvmp_note(q, 0);
        }
        // Did not fit in its pool: move it (another pool, or the GC heap).
        size_t old_size = lvmp_heap_size(lvmp_heaps[pool], p);
        q = lv_malloc_core(new_size);
        if (q != NULL) {
            memcpy(q, p, old_size < new_size ? old_size : new_size);
            lvmp_heap_free(lvmp_heaps[pool], p);
        }
        return q;
    }
    if (p == NULL) {
        return lv_malloc_core(new_size);
    }
#endif

    // true here is gc_realloc()'s allow_move, which is what we want -- unlike
    // the flags argument to gc_alloc() above, it is not a finaliser bit.
    return lvmp_note(gc_realloc(p, new_size, true), new_size);
}

void lv_free_core(void * p)
{
#if LVMP_POOL
    int pool = p != NULL ? lvmp_pool_of(p) : -1;
    if (pool >= 0) {
        lvmp_heap_free(lvmp_heaps[pool], p);
        return;
    }
#endif

    gc_free(p);
}

void lv_mem_monitor_core(lv_mem_monitor_t * mon_p)
{
    /*Not supported*/
    LV_UNUSED(mon_p);
    return;
}

lv_result_t lv_mem_test_core(void)
{
    /*Not supported*/
    return LV_RESULT_OK;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

#endif /*LV_STDLIB_MICROPYTHON*/