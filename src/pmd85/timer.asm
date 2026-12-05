; 50 Hz frame clock and millisecond delay for the PMD 85 (8080 code), in
; two builds from this one file:
;
;   default                 counter 1 of the 8253 measures the time
;   PMD85_SOFT_TIMER        calibrated busy waits count it, no 8253
;
; Both give the same interface, so nothing else changes between them:
;   pmd_timer_init()        start the clock, _pmd_frames = 0
;   pmd_tick()              catch up with the time passed (8253 only; the
;                           soft build has nothing to measure and returns)
;   pmd_wait_frame()        wait for the next frame (waitvsync)
;   pmd_delay_ms            busy wait hl ms (the keyboard's repeat delays)
;   _pmd_frames             frames since pmd_timer_init()
;
; The busy waits are calibrated for the CPU's real speed with the video
; circuit's wait states: about 1750 cycles a millisecond, not 2048 (the
; one-jiffy loop of 1458 x 24 cycles, checked within 1% on hardware and in
; GPMD85).
;
; 8253: counter 1 is clocked at 2.048 MHz on every model. It runs in mode 2
; from a count of 0 (65536), so it wraps every 32 ms, and it is programmed
; for its MSB only: one IN returns the MSB, 256 cycles a step. On hardware
; one IN gives the 8253 two read strobes, which in LSB+MSB mode moves its
; byte toggle twice and returns the MSB for both reads; with MSB only there
; is no toggle to upset. pmd_tick() adds the steps since its last call and
; counts a frame for every 160 (20 ms). It must run at least every 32 ms or
; whole wraps go uncounted, so the waits, the delays and the drawing code
; call it; time inside fujinet-lib calls is lost. Counter 1 also clocks the
; tape/USART interface on the PMD 85-2, 2A and 3, which this takes over. The
; method follows robbo-pmd's TICK (github.com/viktorcech/robbo-pmd).
;
; Soft: only the waits count time, so time spent drawing, thinking or in
; fujinet-lib calls is lost and the clock runs slow when busy, never fast.
; For a PMD 85 whose 8253 reads unreliably.

    SECTION code_user

    PUBLIC  _pmd_timer_init
    PUBLIC  _pmd_tick
    PUBLIC  pmd_tick
    PUBLIC  _pmd_wait_frame
    PUBLIC  pmd_delay_ms
    PUBLIC  _pmd_frames

    defc    STEPS_PER_FRAME = 160       ; 125 us steps (8 a ms) in 20 ms

IF PMD85_SOFT_TIMER

    defc    FRAME_LOOPS = 1455          ; x 24 cycles + overhead = 20 ms
    defc    MS_LOOPS = 69               ; x 24 cycles + ~90 = 1 ms

; void pmd_timer_init(void)
_pmd_timer_init:
    xor     a
    ld      (acc), a
    ld      h, a
    ld      l, a
    ld      (_pmd_frames), hl
    ret

; void pmd_tick(void): nothing to measure
_pmd_tick:
pmd_tick:
    ret

; void pmd_wait_frame(void): busy wait 20 ms, count a frame
_pmd_wait_frame:
    ld      hl, FRAME_LOOPS
wait_frame_loop:
    dec     hl                          ; 5
    ld      a, h                        ; 5
    or      l                           ; 4
    jp      nz, wait_frame_loop         ; 10
    ld      hl, (_pmd_frames)
    inc     hl
    ld      (_pmd_frames), hl
    ret

; Busy wait hl ms, counting each as 8 steps. Uses a, de, hl.
pmd_delay_ms:
    ld      a, h
    or      l
    ret     z
    ld      a, (acc)
    add     a, 8
    cp      STEPS_PER_FRAME
    jp      c, delay_acc
    sub     STEPS_PER_FRAME
    ex      de, hl
    ld      hl, (_pmd_frames)
    inc     hl
    ld      (_pmd_frames), hl
    ex      de, hl
delay_acc:
    ld      (acc), a
    ld      de, MS_LOOPS
delay_loop:
    dec     de                          ; 5
    ld      a, d                        ; 5
    or      e                           ; 4
    jp      nz, delay_loop              ; 10
    dec     hl
    jp      pmd_delay_ms

    SECTION bss_user

_pmd_frames:
    defw    0
acc:                                    ; steps not yet a whole frame
    defb    0

ELSE ; the 8253

    defc    T1 = 0x5D                   ; counter 1
    defc    TCW = 0x5F                  ; control word
    defc    MS_LOOPS = 62               ; x 24 cycles + ~270 (pmd_tick) = 1 ms

; void pmd_timer_init(void)
_pmd_timer_init:
    ld      a, 0x64                     ; counter 1, MSB only, mode 2, binary
    out     (TCW), a
    xor     a
    out     (T1), a                     ; count 0 = 65536
    in      a, (T1)
    ld      (last), a
    ld      hl, 0
    ld      (acc), hl
    ld      (_pmd_frames), hl
    ret

; void pmd_tick(void)
; Keeps bc, de and hl (called from asm too).
_pmd_tick:
pmd_tick:
    push    hl
    push    de
    in      a, (T1)
    ld      e, a                        ; e = now
    ld      a, (last)
    sub     e                           ; a = steps since last (counts down)
    ld      d, a
IF PMD85_TEST
    call    tick_check
ENDIF
    ld      a, e
    ld      (last), a
    ld      e, d
    ld      d, 0
    ld      hl, (acc)
    add     hl, de
tick_frames:
    ld      a, h                        ; hl < 160 ?
    or      a
    jp      nz, tick_frame
    ld      a, l
    cp      STEPS_PER_FRAME
    jp      c, tick_done
tick_frame:
    ld      de, -STEPS_PER_FRAME
    add     hl, de
    ex      de, hl
    ld      hl, (_pmd_frames)
    inc     hl
    ld      (_pmd_frames), hl
    ex      de, hl
    jp      tick_frames
tick_done:
    ld      (acc), hl
    pop     de
    pop     hl
    ret

; void pmd_wait_frame(void): tick until the next frame
_pmd_wait_frame:
    ld      a, (_pmd_frames)
    ld      e, a
wait_frame_loop:
    call    pmd_tick
    ld      a, (_pmd_frames)
    cp      e
    jp      z, wait_frame_loop
    ret

; Busy wait hl ms, ticking once a millisecond. Uses a, de, hl.
pmd_delay_ms:
    ld      a, h
    or      l
    ret     z
    call    pmd_tick
    ld      de, MS_LOOPS
delay_loop:
    dec     de                          ; 5
    ld      a, d                        ; 5
    or      e                           ; 4
    jp      nz, delay_loop              ; 10
    dec     hl
    jp      pmd_delay_ms

IF PMD85_TEST
; Test build only (src/pmd85/test.c): count reads that step further than
; _pmd_tick_limit (0 = off) since the last one, and log the first 8 as
; (last, now) byte pairs. Entry: d = steps, e = now, (last) not yet updated.
; Keeps de and bc.
    PUBLIC  _pmd_tick_limit
    PUBLIC  _pmd_tick_anom
    PUBLIC  _pmd_tick_log
    PUBLIC  _pmd_tick_logn

tick_check:
    ld      a, (_pmd_tick_limit)
    or      a
    ret     z
    cp      d
    ret     nc                          ; limit >= steps
    ld      hl, (_pmd_tick_anom)
    inc     hl
    ld      (_pmd_tick_anom), hl
    ld      a, (_pmd_tick_logn)
    cp      8
    ret     nc
    inc     a
    ld      (_pmd_tick_logn), a
    dec     a
    add     a, a
    ld      l, a
    ld      h, 0
    push    de
    ld      de, _pmd_tick_log
    add     hl, de
    pop     de
    ld      a, (last)
    ld      (hl), a
    inc     hl
    ld      (hl), e
    ret

    SECTION bss_user

_pmd_tick_limit:
    defb    0
_pmd_tick_anom:
    defw    0
_pmd_tick_logn:
    defb    0
_pmd_tick_log:
    defs    16
ENDIF

    SECTION bss_user

_pmd_frames:
    defw    0
acc:                                    ; steps not yet a whole frame
    defw    0
last:                                   ; counter MSB at the last tick
    defb    0

ENDIF
