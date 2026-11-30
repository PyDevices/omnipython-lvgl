/**
 * @file lv_assert_micropython.c
 *
 * What a failed LVGL assertion does on MicroPython (lv_conf.h names this
 * function in LV_ASSERT_HANDLER for MicroPython builds). LVGL's default is
 * to spin forever, and on a board that locks the MicroPython scheduler out:
 * USB serial and WebREPL go silent and only a power cycle brings it back.
 *
 * Instead this raises RuntimeError("LVGL assert failed at <file>:<line>").
 * LVGL's log is off in MicroPython builds, so the file and line are how to
 * find the assertion's message in LVGL's source.
 *
 * Where the exception lands decides what LVGL state needs repair:
 *
 *  - Inside a Python callback (a flush callback, an event, a timer), the
 *    binding's callback wrapper catches it, prints it and returns to LVGL,
 *    which carries on with its pass. The call that asserted is abandoned and
 *    nothing else changes. This is the usual case: Python code changing a
 *    widget while LVGL renders.
 *  - With no Python callback in between, it unwinds out of every LVGL frame
 *    to whoever called LVGL from Python. A pass in progress is abandoned, so
 *    the flags LVGL holds for its length are cleared first: otherwise
 *    lv_timer_handler() would return at once forever after, or every later
 *    invalidation would assert again, and neither resets on a soft reset.
 *    A draw task the software renderer was in the middle of is marked failed
 *    and the renderer freed: otherwise it stays busy with a task it will
 *    never finish, and the next refresh waits for it forever. LVGL's list of
 *    events in progress is emptied: each entry is an lv_event_t on the stack
 *    of a frame being abandoned, and deleting an object or input device later
 *    walks that list and writes into it. The screens are invalidated so the
 *    abandoned frame is drawn again.
 *
 * A failed assert that follows an allocation LVGL couldn't get (LVGL checks
 * most of them with LV_ASSERT_MALLOC) raises MemoryError for that size
 * instead, as an allocation failing anywhere else in MicroPython does.
 *
 * With no Python frame at all to catch it, nlr_jump() ends in the port's
 * nlr_jump_fail(), the port's own fatal path.
 */
#include <string.h>

#include "py/runtime.h"

#include "lvgl/lvgl.h"
#include "lvgl/src/core/lv_global.h"
#include "lvgl/src/display/lv_display_private.h"
#include "lvgl/src/draw/lv_draw_private.h"
#include "lvgl/src/draw/sw/lv_draw_sw_private.h"


MP_NORETURN void lv_micropython_assert_failed(const char *file, int line);

// From the generated binding: how many Python callbacks LVGL is inside.
int mp_lv_nesting_depth(void);

// From lv_mem_core_micropython.c: the size of the last allocation that
// failed, or 0.
extern size_t lvmp_failed_alloc_size;

static void lv_micropython_end_draw(void) {
    #if LV_USE_OS == LV_OS_NONE
    lv_draw_global_info_t *info = &LV_GLOBAL_DEFAULT()->draw_info;
    for (lv_draw_unit_t *u = info->unit_head; u != NULL; u = u->next) {
        if (u->name == NULL || strncmp(u->name, "SW", 2) != 0) {
            continue;
        }
        lv_draw_sw_unit_t *sw = (lv_draw_sw_unit_t *)u;
        if (sw->task_act != NULL) {
            sw->task_act->state = LV_DRAW_TASK_STATE_FAILED;
            sw->task_act = NULL;
        }
    }
    info->dispatch_req = 1;
    #endif
}

static void lv_micropython_end_pass(void) {
    if (!lv_is_initialized()) {
        return;
    }
    LV_GLOBAL_DEFAULT()->timer_state.already_running = false;
    LV_GLOBAL_DEFAULT()->event_header = NULL;
    lv_micropython_end_draw();
    for (lv_display_t *disp = lv_display_get_next(NULL); disp != NULL; disp = lv_display_get_next(disp)) {
        disp->rendering_in_progress = 0;
        if (disp->act_scr != NULL) {
            lv_obj_invalidate(disp->act_scr);
        }
    }
}

void lv_micropython_assert_failed(const char *file, int line) {
    // Keep only the file's own name, for a compiler without __FILE_NAME__
    // (lv_conf.h passes __FILE__ there). A loop, not strrchr: some ports'
    // C libraries (stm32's) don't provide it.
    const char *base = file;
    for (const char *p = file; *p; p++) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }
    if (mp_lv_nesting_depth() == 0) {
        lv_micropython_end_pass();
    }
    size_t failed = lvmp_failed_alloc_size;
    if (failed != 0) {
        lvmp_failed_alloc_size = 0;
        mp_raise_msg_varg(&mp_type_MemoryError,
            MP_ERROR_TEXT("memory allocation failed, allocating %u bytes (LVGL, at %s:%d)"),
            (unsigned)failed, base, line);
    }
    mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("LVGL assert failed at %s:%d"), base, line);
}
