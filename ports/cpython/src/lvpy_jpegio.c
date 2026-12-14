// CPython registers jpegio's pinned LVGL decoder at lv.init(). Decoding the
// whole image at open makes it available for contain, scale and rotation.
// The generated module calls this through its LVPY_AFTER_LV_INIT hook.

#include "jpegio/lvgl_decoder.h"

void lvpy_register_jpegio(void) {
    (void)jpegio_lvgl_decoder_register();
}
