; beeper.asm -- the Spectrum's speaker (bit 4 of port FEh; the border's bits kept black)
; for a 48K, which has no AY. A sound plays until the frame counter (FRAMES, 5C78h)
; moves on, with interrupts on: the ROM's IM 1 routine counts the frame in the middle
; of a half period, and the note goes on after it.

    SECTION code_user

    PUBLIC  _zx_beep_frame
    PUBLIC  _zx_beep_delay
    PUBLIC  _zx_beep_noise

FRAMES      equ 5C78h

; zx_beep_frame(): until the next frame, a square wave whose half period is
; zx_beep_delay * 26 + 76 T-states (sound.c's BEEP_FIXED), or with zx_beep_noise a random
; level held as long
_zx_beep_frame:
    ei
    ld      a,(FRAMES)
    ld      e,a                 ; the frame it starts in
    ld      bc,(_zx_beep_delay)
    ld      a,(_zx_beep_noise)
    or      a
    jr      nz,noise_step
tone_half:
    ld      a,(speaker)         ; 13
    xor     10h                 ; 7
    ld      (speaker),a         ; 13
    out     (0FEh),a            ; 11
    ld      h,b                 ; 4
    ld      l,c                 ; 4
tone_wait:
    dec     hl                  ; 6
    ld      a,h                 ; 4
    or      l                   ; 4
    jr      nz,tone_wait        ; 12, 7 the last time
    ld      a,(FRAMES)          ; 13
    cp      e                   ; 4
    jr      z,tone_half         ; 12: 52 + 26 * delay - 5 + 29 = 26 * delay + 76
    ret

; Metcalf's 16-bit xorshift, a level a step
noise_step:
    ld      hl,(seed)           ; 16
    ld      a,h                 ; 4
    rra                         ; 4
    ld      a,l                 ; 4
    rra                         ; 4
    xor     h                   ; 4
    ld      h,a                 ; 4
    ld      a,l                 ; 4
    rra                         ; 4
    ld      a,h                 ; 4
    rra                         ; 4
    xor     l                   ; 4
    ld      l,a                 ; 4
    xor     h                   ; 4
    ld      h,a                 ; 4
    ld      (seed),hl           ; 16
    and     10h                 ; 7
    out     (0FEh),a            ; 11
    ld      h,b
    ld      l,c
noise_wait:
    dec     hl
    ld      a,h
    or      l
    jr      nz,noise_wait
    ld      a,(FRAMES)
    cp      e
    jr      z,noise_step
    ret

    SECTION data_user

_zx_beep_delay: defw 1
_zx_beep_noise: defb 0
speaker:        defb 0
seed:           defw 1
