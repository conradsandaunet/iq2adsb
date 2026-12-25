#include "modes.h"
#include "crc.h"

bool modes_parse(const uint8_t msg[MODES_LONG_BYTES], modes_msg_t *out)
{
    if (msg == NULL || out == NULL) {
        return false;
    }
    if (crc24(msg, MODES_LONG_BYTES) != 0U) {
        return false;
    }

    out->df = (uint8_t)(msg[0] >> 3);
    if (out->df != 17U) {
        return false;
    }
    out->ca   = (uint8_t)(msg[0] & 0x07U);
    out->icao = ((uint32_t)msg[1] << 16) | ((uint32_t)msg[2] << 8) | msg[3];
    out->tc   = (uint8_t)(msg[4] >> 3);
    return true;
}

void modes_callsign(const uint8_t msg[MODES_LONG_BYTES], char out[9])
{
    static const char charset[] =
        "#ABCDEFGHIJKLMNOPQRSTUVWXYZ##### ###############0123456789######";

    uint64_t bits = 0U;
    for (int i = 5; i <= 10; i++) {
        bits = (bits << 8) | msg[i];
    }
    for (int c = 0; c < 8; c++) {
        unsigned shift = (unsigned)(42 - 6 * c);
        out[c] = charset[(bits >> shift) & 0x3FU];
    }
    out[8] = '\0';
}

bool modes_altitude(const uint8_t msg[MODES_LONG_BYTES], int32_t *alt_ft)
{
    if (msg == NULL || alt_ft == NULL) {
        return false;
    }

    uint8_t tc = (uint8_t)(msg[4] >> 3);
    if (tc < 9U || tc > 18U) {
        return false;
    }

    /* 12-bit altitude field = ME bits 9..20 = msg[5] and upper nibble of msg[6] */
    uint32_t field = ((uint32_t)msg[5] << 4) | (uint32_t)(msg[6] >> 4);
    if (field == 0U) {
        return false;                       /* altitude not available */
    }
    if ((field & 0x10U) == 0U) {
        return false;                       /* Q = 0: Gillham code, unsupported */
    }

    /* Remove the Q bit (bit 4) and join the remaining 11 bits. */
    uint32_t n = ((field & 0x0FE0U) >> 1) | (field & 0x000FU);
    *alt_ft = ((int32_t)n * 25) - 1000;
    return true;
}
