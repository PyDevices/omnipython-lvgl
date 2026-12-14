// lvgl_micropython.__revision__: which omnipython-lvgl commit this firmware
// was built from. The `lvgl` module itself is generated, so the stamp lives in
// this small module, the way pygraphics and audiodsp carry theirs. The build
// passes LVMP_REVISION (git describe) as a compile definition; a build with no
// git says "unknown".
#include "lvgl/lvgl.h"
#include "py/obj.h"
#include "py/objstr.h"
#include "py/runtime.h"
#include "lvmp_pool.h"

// Called at the end of every lv.init() (LVMP_AFTER_LV_INIT). When LodePNG
// is compiled out (LV_USE_LODEPNG 0), pngio is LVGL's PNG decoder: import it
// and register its decoder so `lv.init()` alone draws PNGs, including after an
// lv.deinit() / lv.init() cycle and on ports without MICROPY_MODULE_BUILTIN_INIT.
// If pngio is missing from the firmware, mp_import_name raises ImportError.
void lvmp_after_lv_init(void) {
    #if !LV_USE_LODEPNG
    mp_obj_t mod = mp_import_name(MP_QSTR_pngio, mp_const_none, MP_OBJ_NEW_SMALL_INT(0));
    mp_obj_t dest[2];
    mp_load_method(mod, MP_QSTR_register_lvgl_decoder, dest);
    mp_call_method_n_kw(0, 0, dest);
    #endif
}

#if LVMP_POOL
// The GC blocks of lv_mem_core_micropython.c's pools: this root pointer keeps
// them, and so everything LVGL stores in them, reachable.
MP_REGISTER_ROOT_POINTER(void *lvmp_pool_mem[LVMP_POOL_MAX]);
#endif

#ifndef LVMP_REVISION
#define LVMP_REVISION "unknown"
#endif
static const MP_DEFINE_STR_OBJ(lvmp_revision_obj, LVMP_REVISION);

static const mp_rom_map_elem_t lvmp_build_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_lvgl_micropython) },
    { MP_ROM_QSTR(MP_QSTR___revision__), MP_ROM_PTR(&lvmp_revision_obj) },
};
static MP_DEFINE_CONST_DICT(lvmp_build_globals, lvmp_build_globals_table);

const mp_obj_module_t lvgl_micropython_build_module = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&lvmp_build_globals,
};
MP_REGISTER_MODULE(MP_QSTR_lvgl_micropython, lvgl_micropython_build_module);
