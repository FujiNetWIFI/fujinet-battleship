#!/usr/bin/env python3
"""mkimg.py <boot-trs80-4p dir> <L631NEW.DSK> <out.img> <FBS.CMD>

An LS-DOS 6.3.1 data disk holding FBS/CMD, as a raw 256-byte-sector image
for fujinet-nio (FMOUNT :1 host:/<path>/fbs.img SS=256). It is
boot-trs80-4p's tools/make_data_image.py, started from the given LS-DOS
disk: that disk is not in the boot-trs80-4p repository, so a fresh checkout
does not have it.
"""
import os
import sys


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    boot, dsk, out, cmd = sys.argv[1:]
    sys.path.insert(0, os.path.abspath(boot))
    from tools import make_data_image  # noqa: E402

    make_data_image.BASE = os.path.abspath(dsk)
    with open(cmd, "rb") as f:
        raw = make_data_image.build([("FBS/CMD", f.read())])
    with open(out, "wb") as f:
        f.write(raw)
    print(f"{out}: {len(raw)} bytes, holding FBS/CMD")


if __name__ == "__main__":
    main()
