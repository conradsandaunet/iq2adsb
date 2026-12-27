#ifndef AIRCRAFT_H
#define AIRCRAFT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "modes.h"

#define AIRCRAFT_MAX 256U

typedef struct {
    bool     used;
    uint32_t icao;
    char     callsign[9];   /* trimmed, NUL terminated */
    bool     has_callsign;
    char     category[3];   /* emitter category, "" = unknown */

    bool     has_alt;
    int32_t  alt_ft;

    bool     has_pos;
    double   lat;
    double   lon;
    double   pos_time;      /* when the position was received, seconds */

    bool     has_vel;
    double   speed_kt;
    double   track_deg;
    bool     has_vrate;
    int32_t  vrate_fpm;

    double   first_seen;    /* seconds */
    double   last_seen;     /* seconds */
    uint32_t msgs;
} aircraft_t;

typedef struct {
    aircraft_t ac[AIRCRAFT_MAX];
    double     ref_lat;     /* receiver position, used for local CPR */
    double     ref_lon;
    double     max_range_nm;/* positions farther from the receiver are rejected */
} aircraft_table_t;

/* Clears the table and sets the receiver position. */
void aircraft_table_init(aircraft_table_t *t, double ref_lat, double ref_lon);

/* Feeds one 14-byte message (time `now` in seconds). Messages that fail CRC
 * or are not DF17 are ignored (returns false). When the table is full the
 * aircraft that was seen longest ago is replaced. */
bool aircraft_update(aircraft_table_t *t, const uint8_t msg[MODES_LONG_BYTES], double now);

/* Removes aircraft not heard from for more than `timeout_s` seconds.
 * Returns the number removed. */
size_t aircraft_expire(aircraft_table_t *t, double now, double timeout_s);

/* Number of aircraft currently in the table. */
size_t aircraft_count(const aircraft_table_t *t);

/* Finds an aircraft by ICAO address, or NULL. */
const aircraft_t *aircraft_find(const aircraft_table_t *t, uint32_t icao);

#endif /* AIRCRAFT_H */
