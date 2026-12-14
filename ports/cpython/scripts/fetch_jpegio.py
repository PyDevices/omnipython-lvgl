# SPDX-FileCopyrightText: 2026 Brad Barnett
#
# SPDX-License-Identifier: MIT

"""Fetch the LVGL JPEG decoder and its TJpgDec sources at JPEGIO_COMMIT."""

import re
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.request import urlopen

PORT = Path(__file__).resolve().parent.parent
PIN = PORT / "JPEGIO_COMMIT"
DEST = PORT / "src" / "jpegio"
REPO = "https://raw.githubusercontent.com/PyDevices/omnipython-builds"
FILES = {
    "lvgl_decoder.c": "src/lvgl_decoder.c",
    "lvgl_decoder.h": "src/lvgl_decoder.h",
    **{
        f"tjpgd/{name}": f"third_party/tjpgd/{name}"
        for name in ("LICENSE", "ORIGIN.txt", "tjpgd.c", "tjpgd.h", "tjpgdcnf.h")
    },
}
STAMP = "SOURCE_COMMIT"


def fetch() -> None:
    ref = PIN.read_text(encoding="ascii").strip()
    if not re.fullmatch(r"[0-9a-fA-F]{40}", ref):
        raise ValueError(f"{PIN} must contain a full commit SHA")
    stamp = DEST / STAMP
    if (stamp.is_file() and stamp.read_text(encoding="ascii").strip() == ref
            and all((DEST / path).is_file() for path in FILES)):
        return

    print(f"Fetching jpegio at {ref}", flush=True)
    with TemporaryDirectory(dir=DEST.parent) as directory:
        temp = Path(directory)
        for filename, source in FILES.items():
            path = temp / filename
            path.parent.mkdir(parents=True, exist_ok=True)
            with urlopen(f"{REPO}/{ref}/modules/jpegio/{source}", timeout=30) as response:
                path.write_bytes(response.read())

        # Publish the pin after all the files are in place, so a failed fetch
        # can be retried and an sdist can be built without reaching GitHub.
        (temp / STAMP).write_text(f"{ref}\n", encoding="ascii")
        for filename in (*FILES, STAMP):
            path = DEST / filename
            path.parent.mkdir(parents=True, exist_ok=True)
            (temp / filename).replace(path)


if __name__ == "__main__":
    try:
        fetch()
    except (OSError, ValueError) as error:
        raise SystemExit(
            f"Could not fetch the pinned jpegio sources: {error}\n"
            "Run: python ports/cpython/scripts/fetch_jpegio.py"
        ) from None
