; Byte to decimal for the PMD 85 (8080 code): the game's itoa
; (src/standard_lib.h). A few hundred cycles, against thousands for a C
; itoa doing 16-bit divisions on the 8080.

    SECTION code_user

    PUBLIC  _pmd85_utoa8

; void pmd85_utoa8(uint8_t n, char *s) __z88dk_callee
; Writes n as 1-3 digits, no leading zeros, and a 0 at s.
_pmd85_utoa8:
    pop     hl                          ; return address
    pop     de                          ; s
    ex      (sp), hl                    ; l = n, return address back on top
    ld      a, l
    ex      de, hl                      ; hl = s
    ld      b, '0'                      ; b = hundreds digit
    cp      100
    jp      c, utoa8_tens
    ld      b, '1'
    sub     100
    cp      100
    jp      c, utoa8_hundreds
    ld      b, '2'
    sub     100
utoa8_hundreds:
    ld      (hl), b
    inc     hl
utoa8_tens:                             ; a = 0-99
    ld      c, '0' - 1                  ; c = tens digit
utoa8_tens_loop:
    inc     c
    sub     10
    jp      nc, utoa8_tens_loop
    add     a, '0' + 10
    ld      e, a                        ; e = units digit
    ld      a, c
    cp      '0'
    jp      nz, utoa8_put_tens
    ld      a, b                        ; a 0 in the tens only after hundreds
    cp      '0'
    jp      z, utoa8_units
    ld      a, c
utoa8_put_tens:
    ld      (hl), a
    inc     hl
utoa8_units:
    ld      (hl), e
    inc     hl
    ld      (hl), 0
    ret
