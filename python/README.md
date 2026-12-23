# Hand-written Python helpers

Pure-Python modules that ship with the LVGL bindings. These are **not**
generator output: edit them here, and every build picks up the change.

| File | Import | Notes |
|------|--------|-------|
| `fs_driver.py` | `import fs_driver` | Python-backed `lv_fs` driver: `fs_driver.register("S")`, then `lv.binfont_create("S:fonts/x.bin")` streams from the platform filesystem. Pairs with the runtime-loadable fonts in [`../fonts/`](../fonts/) |

`appdev/lvgl.py`, the coordinator that wires LVGL to a PyDevices
`board_config`, lives in
[PyDevices/omnipython `lib/`](https://github.com/PyDevices/omnipython/blob/main/lib/appdev/lvgl.py)
and ships in the `appdev` package. It uses `inputevents` and `keycodes` from
`omnipython`, and `multimer` for its timers.

## How it ships

| Build | How it ships |
|------|--------------|
| MicroPython | Frozen by [`ports/micropython/manifest.py`](../ports/micropython/manifest.py) |
| CircuitPython | Frozen by [`ports/circuitpython/manifest.py`](../ports/circuitpython/manifest.py), when the build passes it as `FROZEN_MANIFEST` |
| CPython | `py_modules` in the `omnipython-lvgl` wheel |

## MIP (optional)

```text
mip.install("github:PyDevices/omnipython-lvgl/packages/fs_driver.json")
```

On a board with LVGL firmware, `omip.install("appdev")` installs `appdev.lvgl`
and its Python dependencies.
