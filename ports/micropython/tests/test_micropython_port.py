# SPDX-FileCopyrightText: 2026 Brad Barnett
#
# SPDX-License-Identifier: MIT

from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]


def test_make_and_cmake_build_the_binding_in_this_tree():
    make = (ROOT / "micropython.mk").read_text()
    cmake = (ROOT / "micropython.cmake").read_text()
    for text in (make, cmake):
        assert "generated/lvgl_micropython.c" in text
        assert "LVGL_BINDINGS_COMMIT" not in text
        assert "fetch_bindings.sh" not in text
        assert "regenerate_lvmp.sh" not in text
    assert "$(abspath $(LVMP_DIR)/../..)" in make
    assert "${LVMP_DIR}/../.. ABSOLUTE" in cmake
    assert (REPO / "generated" / "lvgl_micropython.c").is_file()
    assert (REPO / "lv_conf.h").is_file()


def test_fs_driver_is_frozen_from_the_one_copy():
    manifest = (ROOT / "manifest.py").read_text()
    assert 'module("fs_driver.py", base_path="../../python"' in manifest
    assert (REPO / "python" / "fs_driver.py").is_file()
    assert not (ROOT / "lib" / "fs_driver.py").exists()


def test_no_consumer_smoke_wrapper_remains():
    assert not (ROOT / "tools" / "test_lvgl_unix.py").exists()


def test_stm32_single_float_builds_get_a_double_sqrt():
    make = (ROOT / "micropython.mk").read_text()
    assert "src/lv_sqrt_single.c" in make
    assert "/ports/stm32" in make
    shim = (ROOT / "src" / "lv_sqrt_single.c").read_text()
    assert "MICROPY_FLOAT_IMPL == MICROPY_FLOAT_IMPL_FLOAT" in shim


def test_lodepng_can_be_disabled_by_the_build_and_wires_pngio():
    lv_conf = (REPO / "lv_conf.h").read_text()
    assert "#ifndef LV_USE_LODEPNG\n    #define LV_USE_LODEPNG 1\n#endif" in lv_conf

    for gen in ("lvgl_micropython.c", "lvgl_circuitpython.c", "lvgl_python.c"):
        text = (REPO / "generated" / gen).read_text()
        assert "#if !LV_USE_LODEPNG\nstatic void lv_lodepng_init(void) {}\nstatic void lv_lodepng_deinit(void) {}\n#endif" in text

    mp_gen = (REPO / "generated" / "lvgl_micropython.c").read_text()
    assert "#ifdef LVMP_AFTER_LV_INIT\n    LVMP_AFTER_LV_INIT();\n#endif" in mp_gen

    make = (ROOT / "micropython.mk").read_text()
    cmake = (ROOT / "micropython.cmake").read_text()
    assert "-DLVMP_AFTER_LV_INIT=lvmp_after_lv_init" in make
    assert "LVMP_AFTER_LV_INIT=lvmp_after_lv_init" in cmake

    hook = (ROOT / "src" / "lvgl_micropython_build.c").read_text()
    assert "void lvmp_after_lv_init(void)" in hook
    assert "#if !LV_USE_LODEPNG" in hook
    assert "mp_import_name(MP_QSTR_pngio" in hook
    assert "MP_QSTR_register_lvgl_decoder" in hook


def c_function(text, name):
    """The body of a C function in `text`, up to its closing brace."""
    _, found, rest = text.partition(name)
    while rest and rest.lstrip()[0] != "{":  # a declaration
        _, found, rest = rest.partition(name)
    assert found, "no %s" % name
    return rest.partition("\n}\n")[0]


def test_a_soft_reset_clears_lvgl_through_a_rooted_finaliser():
    text = (REPO / "generated" / "lvgl_micropython.c").read_text()
    assert "#if !MICROPY_ENABLE_FINALISER\n#error" in text
    # Rooted, so only the heap's final sweep collects it.
    assert "MP_REGISTER_ROOT_POINTER(mp_obj_t lvgl_guard);" in text

    # lv.init() makes it before anything of LVGL's is in the heap.
    init = c_function(text, "static mp_obj_t lvgl_mod_init(void)")
    made = init.index("mp_obj_malloc_with_finaliser(mp_obj_base_t, &lvgl_guard_type)")
    kept = init.index("MP_STATE_VM(lvgl_guard) = MP_OBJ_FROM_PTR(guard);")
    assert made < kept < init.index("mp_lv_init_gc();") < init.index("lv_init();")

    # Its __del__ is the function that forgets LVGL's roots and its own.
    assert "{ MP_ROM_QSTR(MP_QSTR___del__), MP_ROM_PTR(&lvgl_guard_del_obj) }" in text
    assert "MP_DEFINE_CONST_FUN_OBJ_1(lvgl_guard_del_obj, lvgl_guard_del);" in text
    guard_type = text.partition("    lvgl_guard_type,\n")[2].partition(");")[0]
    assert "locals_dict, &lvgl_guard_locals" in guard_type
    delete = c_function(text, "static mp_obj_t lvgl_guard_del(mp_obj_t self_in)")
    assert "    mp_lv_deinit_gc();" in delete
    assert "    MP_STATE_VM(lvgl_guard) = MP_OBJ_NULL;" in delete
    clear = c_function(text, "void mp_lv_deinit_gc(void)")
    assert "MP_STATE_VM(mp_lv_roots) = NULL;" in clear
