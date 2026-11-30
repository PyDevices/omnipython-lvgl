# SPDX-FileCopyrightText: 2026 Brad Barnett
#
# SPDX-License-Identifier: MIT
"""Draw a button with LVGL and check what it rendered.

Creates an LVGL display in memory, puts a labelled button on it, clicks
the button from code and renders one frame. It needs no screen: the flush
callback counts the pixels LVGL hands it, so the program prints the
label, the click and how many pixels the frame covered.

Needs: lvgl, which OmniPython firmware has built in; on CPython,
pip install omnipython-lvgl.

Run it:

    python examples/lvgl_simpletest.py

Tested on: CPython 3.12, the unix port of MicroPython 1.30 preview and
the unix port of CircuitPython 11.0 alpha, on Linux.
"""

import lvgl as lv

# Change these to match your setup.
WIDTH = 240
HEIGHT = 120

# Make a display with one full-frame RGB565 buffer.
lv.init()
display = lv.display_create(WIDTH, HEIGHT)
display.set_color_format(lv.COLOR_FORMAT.RGB565)
buffer = bytearray(WIDTH * HEIGHT * 2)
display.set_buffers(buffer, None, len(buffer), lv.DISPLAY_RENDER_MODE.FULL)

# Count the pixels LVGL flushes, in place of sending them to a screen.
flushed = [0]


def flush(disp, area, pixels):
    flushed[0] += area.get_width() * area.get_height()
    disp.flush_ready()


display.set_flush_cb(flush)

# Put a labelled button in the middle and print when it's clicked.
button = lv.button(lv.screen_active())
button.center()
label = lv.label(button)
label.set_text("Hello from LVGL")
button.add_event_cb(lambda event: print("clicked"), lv.EVENT.CLICKED, None)

# Click it from code, then render one frame.
button.send_event(lv.EVENT.CLICKED, None)
lv.tick_inc(50)
lv.refr_now(display)
print("%s: drew %d of %d pixels" % (label.get_text(), flushed[0], WIDTH * HEIGHT))
