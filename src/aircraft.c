#include "aircraft.h"

#include <math.h>
#include <string.h>

#define PI_D 3.14159265358979323846

void aircraft_table_init(aircraft_table_t *t, double ref_lat, double ref_lon)
{
    if (t == NULL) {
        return;
    }
    (void)memset(t, 0, sizeof *t);
    t->ref_lat = ref_lat;
    t->ref_lon = ref_lon;
    t->max_range_nm = 180.0;
}

/* Great-circle distance in nautical miles (haversine). */
static double distance_nm(double lat1, double lon1, double lat2, double lon2)
{
    double p1 = lat1 * PI_D / 180.0;
    double p2 = lat2 * PI_D / 180.0;
    double dp = p2 - p1;
    double dl = (lon2 - lon1) * PI_D / 180.0;
    double a = (sin(dp / 2.0) * sin(dp / 2.0)) +
               (cos(p1) * cos(p2) * sin(dl / 2.0) * sin(dl / 2.0));
    return 2.0 * 3440.065 * asin(sqrt(a));
}

/* Returns the entry for icao; creates one (or replaces the oldest) if new. */
static aircraft_t *find_or_create(aircraft_table_t *t, uint32_t icao, double now)
{
    aircraft_t *free_slot = NULL;
    aircraft_t *oldest = &t->ac[0];

    for (size_t i = 0U; i < AIRCRAFT_MAX; i++) {
        aircraft_t *a = &t->ac[i];
        if (a->used) {
            if (a->icao == icao) {
                return a;
            }
            if (a->last_seen < oldest->last_seen) {
                oldest = a;
            }
        } else if (free_slot == NULL) {
            free_slot = a;
        }
    }

    aircraft_t *slot = (free_slot != NULL) ? free_slot : oldest;
    (void)memset(slot, 0, sizeof *slot);
    slot->used = true;
    slot->icao = icao;
    slot->first_seen = now;
    return slot;
}

static void trim_callsign(char cs[9])
{
    size_t n = strlen(cs);
    while (n > 0U && cs[n - 1U] == ' ') {
        cs[n - 1U] = '\0';
        n--;
    }
}

bool aircraft_update(aircraft_table_t *t, const uint8_t msg[MODES_LONG_BYTES], double now)
{
    modes_msg_t m;

    if (t == NULL || msg == NULL || !modes_parse(msg, &m)) {
        return false;
    }

    aircraft_t *a = find_or_create(t, m.icao, now);
    a->last_seen = now;
    a->msgs++;

    if (m.tc >= 1U && m.tc <= 4U) {
        char cs[9];
        modes_callsign(msg, cs);
        trim_callsign(cs);
        (void)memcpy(a->callsign, cs, sizeof a->callsign);
        a->has_callsign = (cs[0] != '\0');
        (void)modes_category(msg, a->category);   /* unchanged if not given */
    } else if (m.tc >= 9U && m.tc <= 18U) {
        int32_t alt;
        double lat;
        double lon;

        if (modes_altitude(msg, &alt)) {
            a->alt_ft = alt;
            a->has_alt = true;
        }
        if (modes_position_local(msg, t->ref_lat, t->ref_lon, &lat, &lon) &&
            distance_nm(t->ref_lat, t->ref_lon, lat, lon) <= t->max_range_nm) {
            a->lat = lat;
            a->lon = lon;
            a->has_pos = true;
            a->pos_time = now;
        }
    } else if (m.tc == 19U) {
        double spd;
        double trk;
        int32_t vr;
        bool vr_ok;

        if (modes_velocity(msg, &spd, &trk, &vr, &vr_ok)) {
            a->speed_kt = spd;
            a->track_deg = trk;
            a->has_vel = true;
            if (vr_ok) {
                a->vrate_fpm = vr;
                a->has_vrate = true;
            }
        }
    } else {
        /* other type codes: only last_seen / msgs are updated */
    }
    return true;
}

size_t aircraft_expire(aircraft_table_t *t, double now, double timeout_s)
{
    size_t removed = 0U;

    if (t == NULL) {
        return 0U;
    }
    for (size_t i = 0U; i < AIRCRAFT_MAX; i++) {
        if (t->ac[i].used && (now - t->ac[i].last_seen) > timeout_s) {
            t->ac[i].used = false;
            removed++;
        }
    }
    return removed;
}

size_t aircraft_count(const aircraft_table_t *t)
{
    size_t n = 0U;

    if (t == NULL) {
        return 0U;
    }
    for (size_t i = 0U; i < AIRCRAFT_MAX; i++) {
        if (t->ac[i].used) {
            n++;
        }
    }
    return n;
}

const aircraft_t *aircraft_find(const aircraft_table_t *t, uint32_t icao)
{
    if (t == NULL) {
        return NULL;
    }
    for (size_t i = 0U; i < AIRCRAFT_MAX; i++) {
        if (t->ac[i].used && t->ac[i].icao == icao) {
            return &t->ac[i];
        }
    }
    return NULL;
}
