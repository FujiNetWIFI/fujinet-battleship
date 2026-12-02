#ifdef __TRS80M4__

/*
  FujiNet calls (CUSTOM_FUJINET_CALLS) to a fujinet-nio on the 4's RS-232
  port. The packets go through nioclient, the Z80 client from the
  boot-trs80-4p project that FMOUNT, FUJIDRV and CONFIG use: the build puts
  it at D000h in FBS/CMD (src/model4/README.md), and it does the SLIP framing,
  FujiBus header and checksum, retries and timeouts.

  HTTP is the NetworkDevice's Open, Read and Close, written out here: it is
  three small requests, and fujinet-nio-lib's own would keep a second pair
  of packet buffers. Appkeys are fujinet-nio-lib's legacy appkey calls
  (persist:///FujiNet/<creator><app><key>.key on the FileDevice), linked in
  from the library over fn_raw_call() below.

  Interrupts are off during an exchange: the UART has no FIFO.
*/

#include <stdint.h>
#include <string.h>
#include "fujinet-nio.h"
#include "fn_protocol.h"
#include "fn_raw.h"
#include "fn_legacy_appkey.h"
#include "../console.h"

#define NIO_PAYLOAD_MAX 0x2FA // the client's request buffer: 0x300 less its 6-byte header

// A read asks for no more than fits the client's 0x300-byte reply buffer
#define READ_CHUNK 512

// How long a reply may keep saying "not ready", in ticks (30 a second)
#define READ_PATIENCE (30 * 20)

// Arguments and results of nio_request(), read by name in the asm
uint8_t nio_dev, nio_cmd, nio_err, nio_stat;
const void *nio_ptr;
const uint8_t *nio_rptr;
uint16_t nio_len, nio_rlen;

static uint8_t uartReady;
static uint8_t payload[1 + 1 + 1 + 2 + 160 + 2 + 4 + 2];

/*
 * The client: nio_request at D003h. A = device, B = command, HL = payload,
 * DE = its length. CF=0: A = NIO status, HL/DE = reply payload in the
 * client's buffer. CF=1: A = 1 timeout, 2-5 a bad reply.
 */
static void nioRequestRaw(void) __naked
{
#asm
    push    ix
    push    iy
    ld      hl,(_nio_len)
    ex      de,hl
    ld      hl,(_nio_ptr)
    ld      a,(_nio_cmd)
    ld      b,a
    ld      a,(_nio_dev)
    di
    call    0xD003
    ei
    jr      c,nioFailed
    ld      (_nio_stat),a
    ld      (_nio_rptr),hl
    ld      (_nio_rlen),de
    xor     a
nioFailed:
    ld      (_nio_err),a
    pop     iy
    pop     ix
    ret
#endasm
}

// 19200 baud, 8 data bits, odd parity, 1 stop: as FMOUNT and CONFIG set it.
// The value written to E8h matters in MAME (0 breaks it).
static void uartInit(void) __naked
{
#asm
    ld      a,0x64
    out     (0xEA),a
    ld      a,0xFF
    out     (0xE9),a
    out     (0xE8),a
    ret
#endasm
}

/// @brief One request; true when it was answered (whatever the status)
static bool nioRequest(uint8_t device, uint8_t command, const void *data, uint16_t len)
{
    if (!uartReady)
    {
        uartInit();
        uartReady = 1;
    }
    nio_dev = device;
    nio_cmd = command;
    nio_ptr = data;
    nio_len = len;
    nioRequestRaw();
    return nio_err == 0;
}

/* fujinet-nio-lib's request primitive, for the legacy appkey calls */
uint8_t fn_raw_call(uint8_t device, uint8_t command,
                    const void *request, uint16_t request_length,
                    void *reply, uint16_t reply_capacity,
                    fn_raw_response_t *response)
{
    if (response)
    {
        response->status = FN_ERR_INTERNAL;
        response->payload_length = 0;
    }
    if (request_length > NIO_PAYLOAD_MAX || (request_length && !request))
        return FN_ERR_INVALID;
    if (!nioRequest(device, command, request, request_length))
        return nio_err == 1 ? FN_ERR_TIMEOUT : FN_ERR_TRANSPORT;
    if (nio_rlen > reply_capacity)
        return FN_ERR_INVALID;
    if (nio_rlen)
        memcpy(reply, nio_rptr, nio_rlen);
    if (response)
    {
        response->status = nio_stat;
        response->payload_length = nio_rlen;
    }
    return FN_OK;
}

/*
 * HTTP GET
 */

static uint16_t le16(const uint8_t *p)
{
    return p[0] | (p[1] << 8);
}

// Let a tick pass between polls of a request that is still under way
static void waitTick(void)
{
    static uint16_t t;

    t = ticks();
    while (ticks() == t)
        ;
}

static void netClose(uint16_t handle)
{
    payload[0] = FN_PROTOCOL_VERSION;
    payload[1] = (uint8_t)handle;
    payload[2] = (uint8_t)(handle >> 8);
    nioRequest(FN_DEVICE_NETWORK, FN_CMD_CLOSE, payload, 3);
}

/// @brief The body of url, up to max_len bytes; -1 on any failure
int16_t custom_network_call(char *url, uint8_t *buffer, uint16_t max_len)
{
    static uint16_t urlLen, handle, total, got, offset, since;
    static uint8_t *p;

    flush();

    // The shared code addresses fujinet-lib's N: device
    if ((url[0] == 'n' || url[0] == 'N') && url[1] == ':')
        url += 2;
    urlLen = (uint16_t)strlen(url);
    if (urlLen > 160)
        return -1;

    // Open: version, method, flags, URL length and URL, then no headers,
    // no body and no response headers wanted
    p = payload;
    *p++ = FN_PROTOCOL_VERSION;
    *p++ = FN_METHOD_GET;
    *p++ = FN_OPEN_FOLLOW_REDIR | FN_OPEN_ALLOW_EVICT;
    *p++ = (uint8_t)urlLen;
    *p++ = (uint8_t)(urlLen >> 8);
    memcpy(p, url, urlLen);
    p += urlLen;
    memset(p, 0, 8);
    p += 8;

    if (!nioRequest(FN_DEVICE_NETWORK, FN_CMD_OPEN, payload, (uint16_t)(p - payload)) ||
        nio_stat != FN_OK || nio_rlen < 7)
        return -1;
    handle = le16(nio_rptr + 4);

    // Read until the end of the body, or the buffer is full. The reply is
    // version, flags, available (2), handle (2), offset (4), length (2), data.
    total = 0;
    since = ticks();
    while (total < max_len)
    {
        offset = total;
        got = max_len - total;
        if (got > READ_CHUNK)
            got = READ_CHUNK;

        payload[0] = FN_PROTOCOL_VERSION;
        payload[1] = (uint8_t)handle;
        payload[2] = (uint8_t)(handle >> 8);
        payload[3] = (uint8_t)offset;
        payload[4] = (uint8_t)(offset >> 8);
        payload[5] = payload[6] = 0;
        payload[7] = (uint8_t)got;
        payload[8] = (uint8_t)(got >> 8);

        if (!nioRequest(FN_DEVICE_NETWORK, FN_CMD_READ, payload, 9))
            break;

        if (nio_stat == FN_ERR_NOT_READY || nio_stat == FN_ERR_BUSY)
        {
            // The request is still under way
            if ((uint16_t)(ticks() - since) > READ_PATIENCE)
                break;
            waitTick();
            continue;
        }
        if (nio_stat != FN_OK || nio_rlen < 12)
            break;

        got = le16(nio_rptr + 10);
        if (got > nio_rlen - 12 || got > max_len - total)
            break;
        if (nio_rptr[1] & FN_READ_EOF)
        {
            memcpy(buffer + total, nio_rptr + 12, got);
            total += got;
            netClose(handle);
            return total ? (int16_t)total : -1;
        }
        if (!got)
        {
            // Nothing yet, and more to come
            if ((uint16_t)(ticks() - since) > READ_PATIENCE)
                break;
            waitTick();
            continue;
        }
        memcpy(buffer + total, nio_rptr + 12, got);
        total += got;
        since = ticks();
    }

    netClose(handle);
    return total == max_len ? (int16_t)total : -1;
}

/*
 * Appkeys
 */

uint16_t custom_read_appkey(uint16_t creator_id, uint8_t app_id, uint8_t key_id, char *destination)
{
    static uint16_t read;

    flush();
    read = 0;
    fuji_set_appkey_details(creator_id, app_id, DEFAULT);
    if (!fuji_read_appkey(key_id, &read, (uint8_t *)destination))
        read = 0;
    return read;
}

void custom_write_appkey(uint16_t creator_id, uint8_t app_id, uint8_t key_id, uint16_t count, char *data)
{
    flush();
    fuji_set_appkey_details(creator_id, app_id, DEFAULT);
    fuji_write_appkey(key_id, count, (uint8_t *)data);
}

#endif /* __TRS80M4__ */
