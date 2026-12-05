; Drawing core for the PMD 85 (8080 code: z80asm -m8080 mnemonics).
;
; Video RAM is 0xC000-0xFFFF: 256 lines of 64 bytes, of which the first 48
; are visible. A byte is six pixels in bits 0-5 (bit 0 leftmost) and a colour
; attribute in bits 6-7. A 6x8 cell is one byte column by eight lines, so the
; screen is 48x32 cells and the cell at (x, y) starts at
;     0xC000 + y * 512 + x     (H = 0xC0 + 2y, L = x)
; with its lines 64 bytes apart. Coordinates here are whole-screen cells; the
; game's 40x26 window offset is added in C (src/pmd85/graphics.c).
;
; Text glyphs (codes 0x20-0x7F, src/pmd85/font.asm) have bits 6-7 clear and
; are drawn XORed with a mask per line parity, _pmd_text_masks: the mask is
; the colour attribute ORed with 0x3F for inverse, so one XOR applies both.
; Even and odd lines get their own mask because ColorACE takes its colour
; from a pair of lines. Codes 0x80 and up are symbols that carry their own
; colour bits, drawn with _pmd_sym_masks (0x3F for inverse, else 0).
;
; Text is capitals only, as in the other ports: a-z are drawn with the glyphs
; of A-Z, and the glyph table leaves them out, so codes from 0x7B on sit 26
; glyphs lower in it.
;
; All entry points are __z88dk_callee: the arguments are pushed left to
; right and removed here.

    SECTION code_user

    PUBLIC  _pmd_puts
    PUBLIC  _pmd_putc
    PUBLIC  _pmd_fill
    PUBLIC  _pmd_invert
    PUBLIC  _pmd_text_masks
    PUBLIC  _pmd_sym_masks
    PUBLIC  _pmd_get_sp

    EXTERN  _pmd_glyphs
    EXTERN  pmd_tick

    defc    VIDEO_HI = 0xC0

; void pmd_puts(uint8_t x, uint8_t y, const char *s) __z88dk_callee
_pmd_puts:
    pop     hl                          ; return address
    pop     de                          ; s
    pop     bc                          ; c = y
    ex      (sp), hl                    ; l = x, return address back on top
    ld      a, c
    add     a, a
    add     a, VIDEO_HI
    ld      h, a                        ; hl = cell address
    ex      de, hl                      ; hl = s, de = cell
puts_loop:
    ld      a, (hl)
    or      a
    ret     z
    inc     hl
    push    hl
    ld      h, d
    ld      l, e
    call    glyph_char                  ; hl = next cell
    ex      de, hl
    pop     hl
    jp      puts_loop

; void pmd_putc(uint8_t x, uint8_t y, uint8_t c) __z88dk_callee
_pmd_putc:
    pop     hl                          ; return address
    pop     de                          ; e = c
    pop     bc                          ; c = y
    ex      (sp), hl                    ; l = x
    ld      a, c
    add     a, a
    add     a, VIDEO_HI
    ld      h, a
    ld      a, e
    ; fall through

; Draw character a at cell hl. Exit: hl = the next cell to the right.
; Uses af, bc, de.
glyph_char:
    push    hl
    ld      hl, (_pmd_text_masks)       ; l = even mask, h = odd mask
    cp      0x80
    jp      nc, glyph_sym
    cp      'a'
    jp      c, glyph_text
    cp      'z' + 1
    jp      nc, glyph_after_az          ; { | } ~ DEL
    sub     0x20                        ; a-z: the capitals' glyphs
    jp      glyph_text
glyph_sym:
    ld      hl, (_pmd_sym_masks)
glyph_after_az:
    sub     26                          ; the table has no a-z
glyph_text:
    ld      b, l
    ld      c, h
    ld      l, a
    ld      h, 0
    add     hl, hl
    add     hl, hl
    add     hl, hl                      ; code * 8
    ld      de, _pmd_glyphs - 0x20 * 8
    add     hl, de
    ex      de, hl                      ; de = glyph
    pop     hl                          ; hl = cell
    ; fall through

; Draw the 8 bytes at de into the cell at hl, XORed with b on even lines and
; c on odd ones. Exit: hl = the next cell to the right, de = de + 8.
; Uses af. The cell's lines are at L, L+64, L+128, L+192, then the same in
; H+1; x < 48 keeps L from carrying anywhere else.
glyph:
    ld      a, (de)                     ; line 0
    inc     de
    xor     b
    ld      (hl), a
    ld      a, l
    add     a, 64
    ld      l, a
    ld      a, (de)                     ; line 1
    inc     de
    xor     c
    ld      (hl), a
    ld      a, l
    add     a, 64
    ld      l, a
    ld      a, (de)                     ; line 2
    inc     de
    xor     b
    ld      (hl), a
    ld      a, l
    add     a, 64
    ld      l, a
    ld      a, (de)                     ; line 3
    inc     de
    xor     c
    ld      (hl), a
    ld      a, l
    add     a, 64                       ; carries: back to x ...
    ld      l, a
    inc     h                           ; ... 256 bytes on
    ld      a, (de)                     ; line 4
    inc     de
    xor     b
    ld      (hl), a
    ld      a, l
    add     a, 64
    ld      l, a
    ld      a, (de)                     ; line 5
    inc     de
    xor     c
    ld      (hl), a
    ld      a, l
    add     a, 64
    ld      l, a
    ld      a, (de)                     ; line 6
    inc     de
    xor     b
    ld      (hl), a
    ld      a, l
    add     a, 64
    ld      l, a
    ld      a, (de)                     ; line 7
    inc     de
    xor     c
    ld      (hl), a
    ld      a, l                        ; L = x + 192: next cell is x + 1
    add     a, 65                       ; in the first H
    ld      l, a
    dec     h
    ret

; Shared argument handling for the region routines, entered by jp with the
; C caller's return address in region_ret, the routine's loop in
; region_cont, and (x, y, w, h) still on the stack (h on top). Puts the
; caller's return address back on the stack and jumps to region_cont with
; hl = first cell, c = number of lines (h * 8; 0 means 256), de = 64 - w
; (from the end of one line's bytes to the start of the next) and
; region_w = w. If w or h is 0 it returns to the caller instead.
region_args:
    pop     bc                          ; c = h
    pop     de                          ; e = w
    pop     hl                          ; l = y
    ld      a, l
    pop     hl                          ; l = x
    add     a, a
    add     a, VIDEO_HI
    ld      h, a                        ; hl = first cell
    push    hl
    ld      hl, (region_ret)
    ex      (sp), hl                    ; caller's return address on top
    ld      a, e
    or      a
    ret     z
    ld      (region_w), a
    ld      a, c
    or      a
    ret     z
    add     a, a
    add     a, a
    add     a, a
    ld      c, a                        ; c = lines
    ld      a, 64
    sub     e
    ld      e, a
    ld      d, 0                        ; de = 64 - w
    push    hl
    ld      hl, (region_cont)
    ex      (sp), hl                    ; hl = first cell
    ret                                 ; to region_cont

; void pmd_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t pattern) __z88dk_callee
; Fill the cells with the pattern's low byte on even lines and its high byte
; on odd lines, colour bits included.
_pmd_fill:
    pop     hl
    ld      (region_ret), hl
    pop     hl
    ld      (fill_pattern), hl
    ld      hl, fill_line
    ld      (region_cont), hl
    jp      region_args
fill_line:
    ld      a, (region_w)
    ld      b, a
    ld      a, c
    rrca                                ; carry = odd line (c counts down
    ld      a, (fill_pattern)           ; from an even number)
    jp      nc, fill_bytes
    ld      a, (fill_pattern + 1)
fill_bytes:
    ld      (hl), a
    inc     l
    dec     b
    jp      nz, fill_bytes
    add     hl, de
    ld      a, c                        ; once a text row: keep the frame
    and     7                           ; clock ticking (a whole screen
    call    z, pmd_tick                 ; takes longer than its 32 ms)
    dec     c
    jp      nz, fill_line
    ret

; void pmd_invert(uint8_t x, uint8_t y, uint8_t w, uint8_t h) __z88dk_callee
; Flip the pixels (bits 0-5) of the cells, keeping their colour bits.
_pmd_invert:
    pop     hl
    ld      (region_ret), hl
    ld      hl, invert_line
    ld      (region_cont), hl
    jp      region_args
invert_line:
    ld      a, (region_w)
    ld      b, a
invert_bytes:
    ld      a, (hl)
    xor     0x3F
    ld      (hl), a
    inc     l
    dec     b
    jp      nz, invert_bytes
    add     hl, de
    ld      a, c
    and     7
    call    z, pmd_tick
    dec     c
    jp      nz, invert_line
    ret

; uint16_t pmd_get_sp(void): the stack pointer at the caller
_pmd_get_sp:
    ld      hl, 2
    add     hl, sp
    ret

    SECTION data_user

_pmd_text_masks:
    defb    0x00, 0x00                  ; even, odd
_pmd_sym_masks:
    defb    0x00, 0x00

    SECTION bss_user

fill_pattern:
    defw    0
region_cont:
    defw    0
region_ret:
    defw    0
region_w:
    defb    0
