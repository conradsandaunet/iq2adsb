#ifndef MODES_H
#define MODES_H

#include <stdbool.h>
#include <stdint.h>

#define MODES_LONG_BYTES 14

typedef struct {
    uint8_t  df;        /* downlink format, 5 bit */
    uint8_t  ca;        /* capability, 3 bit */
    uint32_t icao;      /* 24-bit aircraft address */
    uint8_t  tc;        /* ME type code, 5 bit */
} modes_msg_t;

/* Parses a 14-byte DF17 message. Returns false if CRC fails or DF != 17. */
bool modes_parse(const uint8_t msg[MODES_LONG_BYTES], modes_msg_t *out);

/* Decodes callsign from an identification message (TC 1-4).
 * `out` must hold 9 bytes (8 chars + NUL). */
void modes_callsign(const uint8_t msg[MODES_LONG_BYTES], char out[9]);

/* Decodes the emitter category from an identification message (TC 1-4) as
 * letter and digit, e.g. "A3" = large aircraft, "A7" = helicopter. `out` must
 * hold 3 bytes. Returns false for other type codes or if it is not given. */
bool modes_category(const uint8_t msg[MODES_LONG_BYTES], char out[3]);

/* Decodes barometric altitude in feet from an airborne position message
 * (TC 9-18). Returns false if the message has another type code, the
 * altitude is unavailable (field = 0) or uses the Gillham code (Q = 0). */
bool modes_altitude(const uint8_t msg[MODES_LONG_BYTES], int32_t *alt_ft);

bool modes_velocity(const uint8_t msg[MODES_LONG_BYTES], double *speed_kt, double *track_deg, int32_t *vrate_fpm, bool *vrate_ok);

bool modes_position_local(const uint8_t msg[MODES_LONG_BYTES], double ref_lat, double ref_lon, double *lat, double *lon);

#endif /* MODES_H */
