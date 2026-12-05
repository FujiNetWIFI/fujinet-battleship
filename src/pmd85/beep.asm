; Beeper for the PMD 85 (8080 code): square-wave tones and LFSR noise on
; the speaker line, PC2 of the system 8255 (port C at 0xF6).
;
;   pmd_tone(half, count)   count half-periods of half delay loops each
;   pmd_noise(rate, mask, count)  count noise steps of rate delay loops
;                           each, the speaker on when the LFSR's mask bits
;                           are all 1: mask 1 half the time, 3 a quarter, 7
;                           an eighth, ... (sparser clicks, quieter)
;   pmd_rest(ms)            silence: pmd_delay_ms of src/pmd85/timer.asm
;
; PC2 is set and cleared with the 8255's bit set/reset control word (port
; 0xF7), which leaves the other port C bits alone. A delay loop is 24
; cycles, about 13.7 us at the ~1750 effective cycles a millisecond of
; timer.asm. Both sounds call pmd_tick (src/pmd85/timer.asm) about every
; 14 ms, taking its time from the next wait: the 8253 counter it reads
; wraps every 32 ms, so the game clock keeps time through a long sound. That
; holds for half-periods up to about 1300 loops (tones down to ~30 Hz).
; Sounds block, as on the other platforms. No interrupts.

    SECTION code_user

    PUBLIC  _pmd_tone
    PUBLIC  _pmd_noise
    PUBLIC  _pmd_rest
    EXTERN  pmd_tick
    EXTERN  pmd_delay_ms

    defc    PPI_CW = 0xF7               ; system 8255 control word
    defc    SPK_ON = 0x05               ; bit set/reset: PC2 = 1
    defc    SPK_OFF = 0x04              ;                PC2 = 0
    defc    TICK_LOOPS = 1000           ; delay loops between pmd_tick calls
    defc    TICK_COST = 12              ; pmd_tick, in delay loops

; void pmd_tone(uint16_t half, uint16_t count) __z88dk_callee
_pmd_tone:
    pop     hl                          ; return address
    pop     bc                          ; count
    pop     de                          ; half
    push    hl
    ex      de, hl
    ld      (wait_loops), hl
    call    sound_start
    ret     z
tone_loop:
    ld      a, (speaker)
    xor     SPK_ON ^ SPK_OFF
    ld      (speaker), a
    out     (PPI_CW), a
    call    sound_wait
    dec     bc
    ld      a, b
    or      c
    jp      nz, tone_loop
    jp      sound_end

; void pmd_noise(uint8_t rate, uint8_t mask, uint16_t count) __z88dk_callee
; A 16-bit Galois LFSR (taps 0xB400); its low bits drive the speaker.
_pmd_noise:
    pop     hl                          ; return address
    pop     bc                          ; count
    pop     de                          ; e = mask
    ld      a, e
    ld      (noise_mask), a
    pop     de                          ; e = rate
    push    hl
    ld      d, 0
    ex      de, hl
    ld      (wait_loops), hl
    call    sound_start
    ret     z
noise_loop:
    ld      hl, (lfsr)
    ld      a, h
    or      a                           ; carry = 0
    rra
    ld      h, a
    ld      a, l
    rra
    ld      l, a                        ; carry = the bit shifted out
    jp      nc, noise_out
    ld      a, h
    xor     0xB4
    ld      h, a
noise_out:
    ld      (lfsr), hl
    ld      a, (noise_mask)
    ld      h, a
    and     l
    cp      h                           ; z: all the mask bits are 1
    ld      a, SPK_OFF
    jp      nz, noise_set
    ld      a, SPK_ON
noise_set:
    out     (PPI_CW), a
    call    sound_wait
    dec     bc
    ld      a, b
    or      c
    jp      nz, noise_loop
    jp      sound_end

; void pmd_rest(uint16_t ms) __z88dk_fastcall
_pmd_rest:
    jp      pmd_delay_ms

; Common start: speaker off, tick countdown full; z if count (bc) is 0
sound_start:
    ld      a, SPK_OFF
    ld      (speaker), a
    out     (PPI_CW), a
    ld      hl, TICK_LOOPS
    ld      (tick_left), hl
    ld      a, b
    or      c
    ret

sound_end:
    ld      a, SPK_OFF
    out     (PPI_CW), a
    ret

; Wait (wait_loops) delay loops, calling pmd_tick when its turn has come
; (then waiting that much less). Keeps bc.
sound_wait:
    ld      hl, (wait_loops)
    ex      de, hl                      ; de = loops
    ld      hl, (tick_left)
    ld      a, l
    sub     e
    ld      l, a
    ld      a, h
    sbc     a, d
    ld      h, a                        ; hl = tick_left - loops
    jp      nc, wait_store
    call    pmd_tick                    ; keeps bc, de, hl
    ld      hl, TICK_LOOPS
    ld      a, e
    sub     TICK_COST
    ld      e, a
    ld      a, d
    sbc     a, 0
    ld      d, a
    jp      nc, wait_store
    ld      de, 1
wait_store:
    ld      (tick_left), hl
    ld      a, d
    or      e
    ret     z
wait_loop:
    dec     de                          ; 5
    ld      a, d                        ; 5
    or      e                           ; 4
    jp      nz, wait_loop               ; 10
    ret

wait_loops:
    defw    0
tick_left:
    defw    0
lfsr:
    defw    0xACE1
noise_mask:
    defb    1
speaker:
    defb    SPK_OFF
