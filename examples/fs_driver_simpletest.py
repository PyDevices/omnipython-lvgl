# SPDX-FileCopyrightText: 2026 Brad Barnett
#
# SPDX-License-Identifier: MIT
"""Load an LVGL font from a file through fs_driver.

Registers the filesystem as LVGL drive S:, loads one of this repository's
binary fonts from it, and uses that font for a label. LVGL reads the file
as it needs it, so the whole font never sits in memory at once. The
program prints the font's line height and the label's size in pixels.

Needs: lvgl and fs_driver, which OmniPython firmware has built in (on
CPython, pip install omnipython-lvgl), and the font file. On a board,
copy fonts/montserrat_20.bin to a fonts folder on it first.

Run it:

    python examples/fs_driver_simpletest.py

Tested on: CPython 3.12, the unix port of MicroPython 1.30 preview and
the unix port of CircuitPython 11.0 alpha, on Linux.
"""

import fs_driver
import lvgl as lv

# Change these to match your setup.
FONT = "S:fonts/montserrat_20.bin"  # S: then a path open() can read
WIDTH = 240
HEIGHT = 120

# Make a display in memory; nothing is drawn to a screen.
lv.init()
display = lv.display_create(WIDTH, HEIGHT)
display.set_color_format(lv.COLOR_FORMAT.RGB565)
buffer = bytearray(WIDTH * HEIGHT * 2)
display.set_buffers(buffer, None, len(buffer), lv.DISPLAY_RENDER_MODE.FULL)
display.set_flush_cb(lambda disp, area, pixels: disp.flush_ready())

# Let LVGL open files on drive S:, then load the font from it.
fs_driver.register("S")
font = lv.binfont_create(FONT)
if not font:
    raise OSError("could not load " + FONT)

# Set a label in that font and render it, so LVGL reads the glyphs.
label = lv.label(lv.screen_active())
label.set_style_text_font(font, 0)
label.set_text("Loaded from a file")
label.center()
lv.refr_now(display)
print("line height %d, label %dx%d" % (font.line_height, label.get_width(), label.get_height()))
