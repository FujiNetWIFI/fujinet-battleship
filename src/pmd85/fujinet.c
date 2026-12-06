#ifdef __PMD85__

/**
 * @brief   FujiNet calls - Tesla PMD 85 (CUSTOM_FUJINET_CALLS)
 * @license gpl v. 3, see LICENSE for details
 *
 * Everything that talks to FujiNet through fujinet-lib (5.1.0, the Becker
 * port bus) is in this one file, because it has to see the LIBRARY's
 * <fujinet-fuji.h>: lib 5 implements the appkey calls as macros, so the 4.x
 * prototypes in src/fujinet-fuji.h (which src/misc.h pulls in) link against
 * nothing. This file therefore includes none of the game's headers, and the
 * shared code reaches FujiNet through the CUSTOM_FUJINET_CALLS hooks
 * instead. (The same file as src/h89/fujinet.c.)
 */

#include <stdbool.h>
#include <stdint.h>
#include <fujinet-fuji.h>
#include <fujinet-network.h>

int16_t custom_network_call(char *url, uint8_t *buffer, uint16_t max_len)
{
    int16_t read;

    if (network_open(url, OPEN_MODE_HTTP_GET, OPEN_TRANS_NONE) != FN_ERR_OK)
        return -1;

    read = network_read(url, buffer, max_len);
    network_close(url);
    return read;
}

uint16_t custom_read_appkey(uint16_t creator_id, uint8_t app_id, uint8_t key_id, char *destination)
{
    uint16_t read = 0;

    fuji_set_appkey_details(creator_id, app_id, DEFAULT);
    if (!fuji_read_appkey(key_id, &read, (uint8_t *)destination))
        read = 0;
    return read;
}

void custom_write_appkey(uint16_t creator_id, uint8_t app_id, uint8_t key_id, uint16_t count, char *data)
{
    fuji_set_appkey_details(creator_id, app_id, DEFAULT);
    fuji_write_appkey(key_id, count, (uint8_t *)data);
}

#endif /* __PMD85__ */
