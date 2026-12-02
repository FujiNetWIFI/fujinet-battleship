#ifdef __TRS80M4__

/*
  The 4/4P's RS-232 port (TR1865 UART) for fujinet-lib's FujiBus calls: E8h
  master reset, E9h baud rate, EAh control (write) and status (read), EBh data.

  The UART has no FIFO: at 19200 baud a byte that is not read within about
  half a millisecond is lost, so interrupts are off for the whole of an
  exchange, from port_drain() (which fuji_bus_call_portio() calls before it
  sends a request) to the end of port_getbuf_slip_dual() (which reads the
  reply). FujiBus only answers, so nothing arrives between exchanges.

  Timeouts are counted in milliseconds by polling loops timed for the 4's
  4 MHz Z80, since LS-DOS's clock stops while interrupts are off.
*/

#include "portio.h"

enum {
    SLIP_END     = 0xC0,
    SLIP_ESCAPE  = 0xDB,
    SLIP_ESC_END = 0xDC,
    SLIP_ESC_ESC = 0xDD,
};

#define SYNC_MAX 4096
#define DRAIN_MAX 1024

/*
 * 19200 baud, 8 data bits, no parity, 1 stop: what FujiNet RS-232 speaks.
 * Control EAh = 6Ch: D6-D5 8 bits, D3 parity inhibit, D2 not-break (the ROM
 * writes 64h, the same with odd parity). E9h = FFh is 19200 both ways. The
 * value written to E8h matters in MAME (0 breaks it), so it is the ROM's.
 */
void port_init(void) __naked
{
#asm
    ld      a,0x6C
    out     (0xEA),a
    ld      a,0xFF
    out     (0xE9),a
    out     (0xE8),a
    ret
#endasm
}

/* L = the byte. Waits for the transmitter holding register to empty (status
   D6), but not forever: a UART that never says so still gets the byte. */
void __FASTCALL__ port_putc(uint8_t c) __naked
{
#asm
    ld      b,0
putcWait:
    in      a,(0xEA)
    bit     6,a
    jr      nz,putcSend
    djnz    putcWait
putcSend:
    ld      a,l
    out     (0xEB),a
    ret
#endasm
}

/* HL = timeout in ms. A byte in HL, or -1. Each pass of the inner loop is
   35 T-states, so 114 of them are about a millisecond at 4 MHz. */
int __FASTCALL__ port_getc_timeout(uint16_t timeout) __naked
{
#asm
getcMs:
    ld      b,114
getcPoll:
    in      a,(0xEA)
    rla                     ; D7, data received, into carry
    jr      c,getcByte
    djnz    getcPoll
    dec     hl
    ld      a,h
    or      l
    jr      nz,getcMs
    ld      hl,-1
    ret
getcByte:
    in      a,(0xEB)
    ld      h,0
    ld      l,a
    ret
#endasm
}

static void intsOff(void) __naked
{
#asm
    di
    ret
#endasm
}

static void intsOn(void) __naked
{
#asm
    ei
    ret
#endasm
}

void port_drain(void)
{
    static uint16_t n;

    intsOff();
    for (n = 0; n < DRAIN_MAX && port_getc_timeout(1) >= 0; n++)
        ;
}

/* fujinet-lib's bus/portslip/port_slip.c */
uint16_t port_putbuf_slip(const void *buf, uint16_t len)
{
    static uint16_t idx, count;
    static const uint8_t *ptr;
    static uint8_t c;

    ptr = (const uint8_t *)buf;
    for (idx = count = 0; idx < len; idx++)
    {
        c = ptr[idx];
        if (c == SLIP_END)
        {
            port_putc(SLIP_ESCAPE);
            count++;
            c = SLIP_ESC_END;
        }
        else if (c == SLIP_ESCAPE)
        {
            port_putc(SLIP_ESCAPE);
            count++;
            c = SLIP_ESC_ESC;
        }
        port_putc(c);
        count++;
    }
    return count;
}

/* fujinet-lib's bus/portslip/port_slip.c, which also ends the exchange */
static uint16_t getbuf(uint8_t *hdr_buf, uint16_t hdr_len,
                       uint8_t *data_buf, uint16_t data_len,
                       uint16_t timeout)
{
    static uint8_t *ptr;
    static uint16_t remain, total, skipped;
    static int c;

    ptr = hdr_buf;
    remain = hdr_len;
    total = 0;
    skipped = 0;

    if (!remain)
    {
        ptr = data_buf;
        remain = data_len;
        data_len = 0;
    }
    if (!remain)
        return 0;

    // Sync to frame: discard until SLIP_END
    do
    {
        c = port_getc_timeout(timeout);
        if (c < 0 || ++skipped > SYNC_MAX)
            return 0;
    } while (c != SLIP_END);

    // Skip any additional SLIP_END
    do
    {
        c = port_getc_timeout(timeout);
        if (c < 0)
            return 0;
    } while (c == SLIP_END);

    for (;;)
    {
        if (c == SLIP_END)
            break;

        if (c == SLIP_ESCAPE)
        {
            c = port_getc_timeout(timeout);
            if (c < 0)
                break;
            if (c == SLIP_ESC_END)
                c = SLIP_END;
            else if (c == SLIP_ESC_ESC)
                c = SLIP_ESCAPE;
            // Unknown escape -- store as-is
        }

        *ptr++ = (uint8_t)c;
        total++;
        if (!--remain)
        {
            // Current buffer full, switch to data buffer if there is one
            if (!data_len)
                break;
            ptr = data_buf;
            remain = data_len;
            data_len = 0;
        }

        c = port_getc_timeout(timeout);
        if (c < 0)
            break;
    }
    return total;
}

uint16_t port_getbuf_slip_dual(void *hdr_buf, uint16_t hdr_len,
                               void *data_buf, uint16_t data_len,
                               uint16_t timeout)
{
    static uint16_t n;

    n = getbuf((uint8_t *)hdr_buf, hdr_len, (uint8_t *)data_buf, data_len, timeout);
    intsOn();
    return n;
}

#endif /* __TRS80M4__ */
