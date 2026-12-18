; screen.asm -- the ZX Spectrum client's drawing: the glyph map onto the screen.
;
; Cell n (row * 32 + column) has its attribute at 5800h + n, and its top bitmap line
; at a high byte of 40h + (row AND 18h) = 40h + (n's high byte AND 3) * 8 and a low
; byte of n's own (row AND 7) * 32 + column; each line down is the high byte plus one.

    SECTION code_user

    PUBLIC  _zx_blit
    PUBLIC  _zx_cls
    PUBLIC  _zx_vsync
    PUBLIC  _zx_port

    PUBLIC  _zx_map
    PUBLIC  _zx_attrs
    PUBLIC  _zx_blit_off
    PUBLIC  _zx_blit_n

    EXTERN  _glyphBits
    EXTERN  _glyphAttr

; codes 80h-FFh: glyph code - 80h, bright yellow ink on black (mkart.py's ALT_ATTR); a
; cell whose zx_attrs byte is not 0 takes that attribute instead
ALT_ATTR    equ 46h

; zx_blit(): zx_blit_n cells of zx_map from cell zx_blit_off (the caller keeps them
; on the screen: off + n <= 768, n > 0)
_zx_blit:
    ld      bc,(_zx_blit_n)
    ld      de,(_zx_blit_off)
blit_cell:
    push    bc
    ld      hl,_zx_map
    add     hl,de
    ld      a,(hl)              ; the cell's code
    cp      80h
    jr      c,blit_plain
    and     7Fh
    ld      c,a
    ld      a,ALT_ATTR
    jr      blit_attr
blit_plain:
    ld      c,a
    ld      b,0
    ld      hl,_glyphAttr
    add     hl,bc
    ld      a,(hl)
blit_attr:
    ld      b,a                 ; B = the attribute, C = the glyph
    ld      hl,_zx_attrs
    add     hl,de
    ld      a,(hl)
    or      a
    jr      z,blit_own
    ld      b,a                 ; the cell's own colours (a board's frame or badge)
blit_own:
    ld      a,d
    add     a,58h
    ld      h,a
    ld      l,e
    ld      (hl),b              ; 5800h + n
    ld      l,c
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl
    ld      bc,_glyphBits
    add     hl,bc               ; HL = the glyph's 8 bytes
    push    de
    ld      a,d
    and     3
    add     a,a
    add     a,a
    add     a,a
    or      40h
    ld      d,a                 ; DE = the cell's top line
    ld      b,8
blit_line:
    ld      a,(hl)
    ld      (de),a
    inc     hl
    inc     d
    djnz    blit_line
    pop     de
    inc     de
    pop     bc
    dec     bc
    ld      a,b
    or      c
    jr      nz,blit_cell
    ret

; zx_cls(): a black border and a black screen
_zx_cls:
    xor     a
    out     (0FEh),a
    ld      hl,4000h
    ld      de,4001h
    ld      bc,1AFFh
    ld      (hl),a
    ldir
    ret

; zx_vsync(): wait for the next frame's interrupt
_zx_vsync:
    ei
    halt
    ret

; zx_port(port), fastcall: L = IN from the 16-bit port HL
_zx_port:
    ld      b,h
    ld      c,l
    in      l,(c)
    ld      h,0
    ret

    SECTION bss_user

_zx_map:        defs 768
_zx_attrs:      defs 768            ; 0, or the attribute a cell has instead of its glyph's
_zx_blit_off:   defs 2
_zx_blit_n:     defs 2
