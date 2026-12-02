#!/usr/bin/env python3
"""mkcmd.py <fbs.bin> <fbs.map> <nioclient.bin | -> <out.CMD>

Make FBS/CMD, an LS-DOS load module, from the program linked at 3000h and, for
fujinet-nio, the FujiNet client assembled for D000h ("-" for none: the build
for FujiNet's RS-232 firmware has fujinet-lib linked in instead). The
program's file stops where bss starts (crt0 clears bss), and the memory it
needs, stack included, must end below D000h, where crt0 puts the stack in
both builds. Prints how much room is left.
"""
import sys

PROG = 0x3000
CLIENT = 0xD000
CLIENT_END = 0xE000  # FUJIDRV, when LS-DOS was booted from the FujiNet
# The stack grows down from D000h into the top of bss with no guard. The
# shared code's deepest calls plus LS-DOS SVCs and interrupts share it.
STACK_RESERVE = 512


def symbols(path):
    syms = {}
    with open(path) as f:
        for line in f:
            parts = line.split()
            # "__tail = $9A3C ; addr, public, , , , ..."
            if len(parts) >= 3 and parts[1] == "=" and parts[2].startswith("$"):
                syms[parts[0]] = int(parts[2][1:], 16)
    return syms


def lmf(segments, entry):
    """Type 01 records of 240 bytes, as boot-trs80-4p's tools/zcc_cmd.py writes
    them (a full 254 would need the length byte's 0-means-256 case), then the
    type 02 entry record."""
    out = bytearray()
    for addr, data in segments:
        for i in range(0, len(data), 240):
            chunk = data[i:i + 240]
            a = addr + i
            out += bytes([0x01, (len(chunk) + 2) & 0xFF, a & 0xFF, a >> 8]) + chunk
    out += bytes([0x02, 0x02, entry & 0xFF, entry >> 8])
    return bytes(out)


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    bin_path, map_path, client_path, out_path = sys.argv[1:]
    prog = open(bin_path, "rb").read()
    client = b"" if client_path == "-" else open(client_path, "rb").read()
    syms = symbols(map_path)

    bss = syms["__bss_compiler_head"]
    tail = syms["__tail"]

    # Every stored section must end at or before bss: the file stops there and
    # crt0 clears the rest, so anything linked after bss would be zeroed.
    for name, head in syms.items():
        if not name.endswith("_head") or not name.startswith(("__code_", "__rodata_", "__data_")):
            continue
        sec = name[2:-5]
        end = syms.get(f"__{sec}_tail", head)
        if end != head and end > bss:
            sys.exit(f"mkcmd: section {sec} ({head:04X}-{end:04X}) lies after bss at {bss:04X}: "
                     f"add SECTION {sec} to src/model4/crt0.asm before the bss sections")

    if tail > CLIENT - STACK_RESERVE:
        sys.exit(f"mkcmd: the program ends at {tail:04X}: less than {STACK_RESERVE} bytes "
                 f"of stack below {CLIENT:04X}")
    if CLIENT + len(client) > CLIENT_END:
        sys.exit(f"mkcmd: the FujiNet client ({len(client)} bytes) runs past {CLIENT_END:04X}")

    stored = prog[:bss - PROG]
    with open(out_path, "wb") as f:
        f.write(lmf([(PROG, stored)] + ([(CLIENT, client)] if client else []), PROG))

    free = CLIENT - STACK_RESERVE - tail
    print(f"{out_path}: code+data {PROG:04X}-{bss - 1:04X}, bss to {tail - 1:04X}, "
          f"stack {CLIENT - STACK_RESERVE:04X}-{CLIENT - 1:04X}; "
          f"{free} bytes free of {CLIENT - PROG}")


if __name__ == "__main__":
    main()
