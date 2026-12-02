# SPDX-FileCopyrightText: 2026 Brad Barnett
#
# SPDX-License-Identifier: MIT
"""Memory LVGL keeps a pointer to lives as long as the widget, not its wrapper.

``line.set_points`` and ``buttonmatrix.set_map`` hand LVGL a pointer it keeps
and reads at every layout and draw. The binding holds what that pointer points
into until the widget is deleted. It used to hold it on the Python wrapper, so
a widget reached only through its parent read freed memory once its wrapper
was collected (omnipython-lvgl#52).

The checks run in one subprocess with Python's allocator switched to the C
one and glibc's MALLOC_PERTURB_ set, so freed memory is overwritten and a
use-after-free shows up as wrong values or a crash rather than luck. An
AddressSanitizer build reports it directly.
"""

import json
import os
import subprocess
import sys
import unittest


_SCRIPT = r"""
import gc
import json
import sys

import lvgl as lv

lv.init()
disp = lv.display_create(128, 64)
disp.set_color_format(lv.COLOR_FORMAT.RGB565)
buf = lv.draw_buf_create(128, 64, lv.COLOR_FORMAT.RGB565, 0)
disp.set_draw_buffers(buf, None)
disp.set_render_mode(lv.DISPLAY_RENDER_MODE.PARTIAL)
scr = lv.screen_active()
out = {}

XY = [(0, 0), (40, 20), (80, 0)]


def churn():
    # Drop every wrapper made so far, then reuse the memory they freed.
    gc.collect()
    junk = [bytearray(64) for _ in range(2000)]
    junk += [{"x": i, "y": i} for i in range(2000)]
    del junk


def line_size(index):
    line = scr.get_child(index)
    line.invalidate()
    scr.update_layout()
    return [line.get_width(), line.get_height()]


# A line whose points came from a list, its wrapper dropped at once.
def line_from_list():
    line = lv.line(scr)
    line.set_points([{"x": x, "y": y} for x, y in XY], len(XY))

line_from_list()
churn()
out["list_size"] = line_size(0)


# A line whose points came from a point array: the array is held until the
# line is deleted, and let go then.
point_type = lv.point_precise_t
points = point_type(len(XY))
for i, (x, y) in enumerate(XY):
    p = point_type()
    p.x, p.y = x, y
    points[i] = p
spare = [points] * 4
base = sys.getrefcount(points)

def line_from_array():
    line = lv.line(scr)
    line.set_points(points, len(XY))

line_from_array()
churn()
out["array_held"] = sys.getrefcount(points) - base
out["array_size"] = line_size(1)
scr.get_child(1).delete()
gc.collect()
out["array_after_delete"] = sys.getrefcount(points) - base


# A button matrix map: the strings LVGL reads at every draw.
def matrix_from_list():
    btnm = lv.buttonmatrix(scr)
    btnm.set_map(["one", "two", "three", ""])

matrix_from_list()
churn()
btnm = scr.get_child(1)
out["map_texts"] = [btnm.get_button_text(i) for i in range(3)]
lv.refr_now(None)

print(json.dumps(out))
lv.deinit()
"""


class KeptPointerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        env = dict(os.environ, PYTHONMALLOC="malloc", MALLOC_PERTURB_="165")
        result = subprocess.run(
            [sys.executable, "-c", _SCRIPT],
            env=env,
            capture_output=True,
            text=True,
            timeout=60,
        )
        if result.returncode != 0:
            raise AssertionError(
                "the checks crashed (rc=%r): %s" % (result.returncode, result.stderr[-2000:])
            )
        cls.out = json.loads(result.stdout.strip().splitlines()[-1])

    def test_points_from_a_list_outlive_the_wrapper(self):
        self.assertEqual(self.out["list_size"], [80, 20])

    def test_point_array_is_held_while_the_line_lives(self):
        self.assertEqual(self.out["array_held"], 1)
        self.assertEqual(self.out["array_size"], [80, 20])

    def test_point_array_is_released_when_the_line_is_deleted(self):
        self.assertEqual(self.out["array_after_delete"], 0)

    def test_button_map_outlives_the_wrapper(self):
        self.assertEqual(self.out["map_texts"], ["one", "two", "three"])


if __name__ == "__main__":
    unittest.main()
