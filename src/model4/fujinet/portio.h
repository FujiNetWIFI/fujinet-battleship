// The Model 4/4P's RS-232 port, as fujinet-lib's FujiBus-over-serial code
// (bus/fujiversal/fuji_bus_call_portio.c) uses it: the same routines as
// fujinet-lib's bus/model2 and bus/trs80m1, for the 4's TR1865 UART (portio.c).
#include <stdint.h>

#define PORT_INIT() port_init()
#define PORT_TICKS_PER_SECOND 1000

extern void port_init(void);

// return data if it arrives before timeout (in ms) or -1 if timeout expires
extern int __FASTCALL__ port_getc_timeout(uint16_t timeout);

// reads and decodes SLIP into two buffers
// returns length of data received, if timeout expires returns all data received until then
// timeout resets when a character is received
extern uint16_t port_getbuf_slip_dual(void *hdr_buf, uint16_t hdr_len,
                                      void *data_buf, uint16_t data_len,
                                      uint16_t timeout);

// discards whatever input is waiting; starts an exchange
extern void port_drain(void);

// writes character to port
extern void __FASTCALL__ port_putc(uint8_t c);

// writes data to port handling SLIP escapes, returns number of bytes written
extern uint16_t port_putbuf_slip(const void *buf, uint16_t len);
