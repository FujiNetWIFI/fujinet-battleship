#!/usr/bin/env python3
"""Create an auto-booting PMD 85 ROM module image (.rmm) from a binary that is
loaded to and started at 0000h.

On model 2 and up the monitor copies the first BOOT_BUF_SIZE bytes of the ROM
module to its tape header buffer at BOOT_BUF (C1B2h, in the invisible part of
video RAM, where C030h..C1FFh hold monitor variables) and, if the first byte
is 0xCD (CALL), runs them there.

Model 1 does not auto-boot a ROM module. The user loads and runs it with the
JOB command (ROM address, transfer size argument, RAM load and start address,
no commas):

    JOB 000001100000

which loads the first 16 bytes to 0000h and runs them there (0110h is the
size argument for 16 bytes on model 1, see transfer_count()).

The boot code must therefore fit into BOOT_BUF_SIZE bytes and must not depend
on where it runs. It calls the monitor's ROM transfer routine, which copies
data from the module to RAM and returns right behind its arguments:

    call 8C00h      ; monitor ROM transfer routine
    dw   source     ; address in ROM module
    dw   count      ; transfer size, see transfer_count()
    dw   dest       ; address in RAM

Two layouts are used:

Single stage (z88dk binaries, used when possible): the binary starts with
"di / jp program" at 0000 followed by unused RST vectors. The boot code takes
bytes 0..8 and loads the whole module to 0000h, the original 4 bytes move to
9..12 so the routine returns right into "di / jp program", the rest of the
binary (from offset 13) stays where it is.

    0000  CD 00 8C  0000  count  0000   call 8C00h (module -> 0000h)
    0009  F3 C3 xx xx                   di / jp program
    000D  rest of the binary

Two stage (any other binary, or --two-stage): stage 1 loads stage 2 to 0010h
and jumps there. Stage 1 runs in the monitor's buffer at C1B2h (auto-boot), or
at 0000h when started by JOB (0000h..000Fh are kept for it, stage 2 does not
overwrite it). Stage 2 copies a small transfer stub into the
same monitor buffer at C1B2h, where the loaded binary cannot overwrite it,
adjusts the transfer size there for the first model and jumps to it. The stub
loads exactly the binary to 0000h and jumps to 0000h.

    0000  stage 1: call 8C00h (0010h -> 0010h) / jp 0010h
    0010  stage 2: copy stub to C1B2h, if [8C1Bh] = B7h (first model)
                   add 256 to its transfer size, jp C1B2h
          stub:    call 8C00h (BIN_ROM -> 0000h, size - 1) / jp 0000h
    0040  the binary (BIN_ROM), up to STACK_LOW bytes

Two stage with label (--two-stage-label): the same, but stage 2 first prints
a text label on screen using the monitor's character routine M_WRCHAR. The
text follows the stub, the binary starts at BIN_ROM_LABEL.

    0010  stage 2: print text at the label position, then as above
          stub
          text (upper case, characters 20h..5Fh, up to label_max() bytes)
    0070  the binary (BIN_ROM_LABEL), up to STACK_LOW bytes

The label text defaults to "LOADING <NAME>...", NAME being the output file
name without extension. --label-pos=X,Y gives the position in characters on
the 48x32 text screen: N counts from the left/top, -N from the right/bottom
(for X from the end of the label, so -0,-0 is the bottom right corner), "-"
centers. The default is "-,-".
"""

import argparse
import os
import re
import sys

ROM_TRANSFER = 0x8C00
BOOT_SIZE = 9            # call + 3 words
ENTRY_SIZE = 4           # di / jp program
FIRST_MODEL_FIX = 0x100  # see transfer_count()
ROM_MODULE_SIZE = 0x8000 # 32 KB
RAM_TOP = 0x8000         # monitor ROM starts here, module is loaded to 0000h

BOOT_BUF = 0xC1B2        # monitor's tape header buffer, boot code runs here
BOOT_BUF_SIZE = 14       # bytes copied there from the ROM module on boot

# two stage loader
STAGE1_SIZE = 0x0010     # kept for stage 1 at 0000h (JOB), stage 2 is behind it
STAGE2_ROM = 0x0010      # stage 2 in ROM module
STAGE2_ADDR = 0x0010     # stage 2 in RAM, right behind stage 1
BIN_ROM = 0x0040         # binary in ROM module
STUB_ADDR = BOOT_BUF     # transfer stub reuses the monitor's boot buffer
STUB_COUNT_HI = 6        # offset of the transfer size high byte in the stub
MODEL_ID_ADDR = 0x8C1B   # monitor ROM byte identifying the first model
MODEL1_ID = 0xB7
STACK_LOW = 0x7F80       # lowest address allowed for the monitor's stack, the
                         # transfers must stay below it. Checked in an emulator:
                         # SP is 7FFxh at the call 8C00h (monitor sets it to the
                         # top of RAM), so this leaves a wide margin.

# two stage loader with label
BIN_ROM_LABEL = 0x0070   # binary in ROM module, behind stage 2, stub and text
LABEL_MIN_MAX = 32       # at least this many label characters must fit
M_WRCHAR = 0x8584        # monitor: draw character A at VRAM address HL
VRAM = 0xC000
VRAM_LINE = 64           # bytes per pixel line, 48 visible + 16 hidden
CHAR_HEIGHT = 8          # pixel lines per character
SCREEN_COLS = 48         # text screen 48x32 characters (6x8 pixel font)
SCREEN_ROWS = 32
LABEL_CHAR_MIN = 0x20    # characters M_WRCHAR can draw, others become "."
LABEL_CHAR_MAX = 0x5F


def transfer_count(size):
    """Transfer size argument for the monitor's ROM transfer routine.

    The routine expects the number of bytes to transfer minus 1. The monitor
    of the first PMD 85 model has a bug and transfers 256 bytes less, so 256
    is added: the first model then copies exactly `size` bytes, later models
    copy 256 bytes more.
    """
    return size - 1 + FIRST_MODEL_FIX


def word(value):
    return bytes((value & 0xFF, value >> 8))


def transfer(src, size, dst, count=None):
    """call 8C00h with arguments, copies size bytes from ROM src to RAM dst.

    The transfer size argument is transfer_count(size) unless count is given.
    """
    if count is None:
        count = transfer_count(size)
    return b"\xcd" + word(ROM_TRANSFER) + word(src) + word(count) + word(dst)


def jump(addr):
    return b"\xc3" + word(addr)


def stage2_code(stub, label=None):
    """Stage 2 running at STAGE2_ADDR, followed by the stub it copies.

    With label = (text, vram) stage 2 first prints text at the VRAM address,
    the text follows the stub.
    """
    text, vram = label if label else (b"", 0)

    def print_code(loop, text_src):
        if not label:
            return b""
        return (
            b"\x11" + word(text_src)           # lxi d, text
            + b"\x21" + word(vram)             # lxi h, vram
            + b"\x06" + bytes((len(text),))    # mvi b, len(text)
            # loop:
            + b"\x1a"                          # ldax d
            + b"\xc5"                          # push b
            + b"\xcd" + word(M_WRCHAR)         # call M_WRCHAR
            + b"\xc1"                          # pop b
            + b"\x23"                          # inx h
            + b"\x13"                          # inx d
            + b"\x05"                          # dcr b
            + b"\xc2" + word(loop))            # jnz loop

    def copy_code(loop, stub_src):
        return (
            b"\x21" + word(stub_src)           # lxi h, stub
            + b"\x11" + word(STUB_ADDR)        # lxi d, STUB_ADDR
            + b"\x0e" + bytes((len(stub),))    # mvi c, len(stub)
            # loop:
            + b"\x7e"                          # mov a, m
            + b"\x12"                          # stax d
            + b"\x23"                          # inx h
            + b"\x13"                          # inx d
            + b"\x0d"                          # dcr c
            + b"\xc2" + word(loop)             # jnz loop
            + b"\x3a" + word(MODEL_ID_ADDR)    # lda MODEL_ID_ADDR
            + b"\xfe" + bytes((MODEL1_ID,))    # cpi MODEL1_ID
            + b"\xc2" + word(STUB_ADDR)        # jnz STUB_ADDR (not first model)
            + b"\x21" + word(STUB_ADDR + STUB_COUNT_HI)  # lxi h, size high byte
            + b"\x34"                          # inr m (+256, first model)
            + jump(STUB_ADDR))                 # jmp STUB_ADDR

    print_size = len(print_code(0, 0))
    stub_src = STAGE2_ADDR + print_size + len(copy_code(0, 0))
    text_src = stub_src + len(stub)
    return (print_code(STAGE2_ADDR + 8, text_src)
            + copy_code(STAGE2_ADDR + print_size + 8, stub_src)
            + stub + text)


def label_max():
    """Longest label text fitting between the loader and BIN_ROM_LABEL."""
    stub = transfer(0, 0, 0, 0) + jump(0)
    limit = BIN_ROM_LABEL - STAGE2_ROM - len(stage2_code(stub, (b"", 0)))
    assert limit >= LABEL_MIN_MAX
    return limit


def make_label_text(text):
    """Label text as drawn: upper case, unsupported characters as "."."""
    text = "".join(c if LABEL_CHAR_MIN <= ord(c) <= LABEL_CHAR_MAX else "."
                   for c in text.upper())
    if not text:
        raise ValueError("label text is empty")
    limit = label_max()
    if len(text) > limit:
        print(f"warning: label text truncated to {limit} characters",
              file=sys.stderr)
        text = text[:limit]
    return text.encode("ascii")


def label_position(pos, length):
    """(x, y) in characters from --label-pos "X,Y", see the module doc."""
    parts = pos.split(",")
    if len(parts) != 2:
        raise ValueError(f"label position '{pos}' is not X,Y")

    def coord(value, size, width, name):
        value = value.strip()
        if not re.fullmatch(r"-|-?\d+", value):
            raise ValueError(f"label {name} '{value}' is not N, -N or -")
        if value == "-":
            return (size - width) // 2
        if value.startswith("-"):
            return size - width - int(value[1:])
        return int(value)

    x = coord(parts[0], SCREEN_COLS, length, "X")
    y = coord(parts[1], SCREEN_ROWS, 1, "Y")
    if x < 0 or x + length > SCREEN_COLS:
        raise ValueError(f"label of {length} characters at X={x} does not fit, "
                         f"X must be 0..{SCREEN_COLS - length}")
    if not 0 <= y < SCREEN_ROWS:
        raise ValueError(f"label Y={y} is off screen, Y must be 0..{SCREEN_ROWS - 1}")
    return x, y


def label_vram(x, y):
    return VRAM + x + y * CHAR_HEIGHT * VRAM_LINE


def single_stage_problem(data):
    """None if the binary can use the single stage layout, otherwise why not."""
    if data[0] != 0xF3 or data[1] != 0xC3:
        return "does not start with 'di / jp nnnn'"
    dropped = data[ENTRY_SIZE:BOOT_SIZE + ENTRY_SIZE]
    if dropped.strip(b"\x00\xc9"):
        return (f"bytes {ENTRY_SIZE}..{BOOT_SIZE + ENTRY_SIZE - 1} are in use "
                f"({dropped.hex(' ')})")
    return None


def single_stage(src, data):
    if len(data) > ROM_MODULE_SIZE:
        sys.exit(f"{src}: {len(data)} bytes do not fit into a "
                 f"{ROM_MODULE_SIZE // 1024} KB ROM module")
    if len(data) + FIRST_MODEL_FIX > RAM_TOP:
        # not a problem in general, writes to the ROM area are ignored
        print(f"warning: {src}: later models copy {FIRST_MODEL_FIX} bytes more, "
              f"the transfer will run into the ROM area at {RAM_TOP:#06x}",
              file=sys.stderr)
    boot = transfer(0x0000, len(data), 0x0000)
    assert len(boot) == BOOT_SIZE
    return boot + data[:ENTRY_SIZE] + data[BOOT_SIZE + ENTRY_SIZE:], transfer_count(len(data))


def two_stage(src, data, label=None):
    """Two stage image, label = (text, vram) prints text before loading."""
    bin_rom = BIN_ROM_LABEL if label else BIN_ROM
    # the binary transfer is exact (stage 2 fixes the size for the first
    # model), it must stay below the stack
    if len(data) > STACK_LOW:
        sys.exit(f"{src}: {len(data)} bytes, two stage loader allows at most "
                 f"{STACK_LOW} (must end below the stack at {STACK_LOW:#06x})")
    if bin_rom + len(data) > ROM_MODULE_SIZE:
        sys.exit(f"{src}: {len(data)} bytes do not fit into a "
                 f"{ROM_MODULE_SIZE // 1024} KB ROM module with the loader")

    count = len(data) - 1
    stub = transfer(bin_rom, len(data), 0x0000, count) + jump(0x0000)
    assert stub[STUB_COUNT_HI] == count >> 8
    assert len(stub) <= BOOT_BUF_SIZE
    stage2 = stage2_code(stub, label)
    stage1 = transfer(STAGE2_ROM, len(stage2), STAGE2_ADDR) + jump(STAGE2_ADDR)
    assert len(stage1) <= BOOT_BUF_SIZE <= STAGE1_SIZE == STAGE2_ADDR
    assert STAGE2_ROM + len(stage2) <= bin_rom
    # stage 1 transfer, later models copy 256 bytes more: keep off the stack
    assert STAGE2_ADDR + len(stage2) + FIRST_MODEL_FIX <= STACK_LOW

    image = (stage1.ljust(STAGE2_ROM, b"\x00")
             + stage2.ljust(bin_rom - STAGE2_ROM, b"\x00")
             + data)
    return image, count


def main():
    parser = argparse.ArgumentParser(
        description="Create an auto-booting PMD 85 ROM module image from a "
                    "binary loaded to and started at 0000h.")
    parser.add_argument("input", help="binary (.bin)")
    parser.add_argument("output", help="ROM module image (.rmm)")
    loader = parser.add_mutually_exclusive_group()
    loader.add_argument("--two-stage", action="store_true",
                        help="use the two stage loader even if not needed")
    loader.add_argument("--two-stage-label", action="store_true",
                        help="use the two stage loader printing a label")
    parser.add_argument("--label-text", metavar="TEXT",
                        help='label text (default "LOADING <NAME>...", NAME '
                             'from the output file name)')
    parser.add_argument("--label-pos", metavar="X,Y",
                        help="label position in characters: N from left/top, "
                             "-N from right/bottom, - to center "
                             "(default -,-; use --label-pos=X,Y when X "
                             "starts with -)")
    args = parser.parse_args()
    src, dst = args.input, args.output

    label = None
    if args.two_stage_label:
        name = os.path.splitext(os.path.basename(dst))[0]
        text = args.label_text if args.label_text is not None else f"LOADING {name}..."
        try:
            text = make_label_text(text)
            x, y = label_position(args.label_pos or "-,-", len(text))
        except ValueError as e:
            parser.error(str(e))
        label = (text, label_vram(x, y))
    elif args.label_text is not None or args.label_pos is not None:
        parser.error("--label-text and --label-pos require --two-stage-label")

    with open(src, "rb") as f:
        data = f.read()

    if len(data) <= BOOT_SIZE + ENTRY_SIZE:
        sys.exit(f"{src}: too short ({len(data)} bytes)")

    problem = single_stage_problem(data)
    if label:
        image, count = two_stage(src, data, label)
        layout = (f"two stage with label '{label[0].decode()}' at {x},{y}, "
                  f"+{FIRST_MODEL_FIX:#x} on first model")
    elif args.two_stage or problem:
        reason = "forced" if args.two_stage else problem
        image, count = two_stage(src, data)
        layout = f"two stage ({reason}), +{FIRST_MODEL_FIX:#x} on first model"
    else:
        image, count = single_stage(src, data)
        layout = "single stage"

    with open(dst, "wb") as f:
        f.write(image)

    print(f"{dst}: {len(data)} bytes, {layout}, transfer size {count:#06x}")


if __name__ == "__main__":
    main()
