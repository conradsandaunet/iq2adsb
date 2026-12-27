#include "json.h"

#include <inttypes.h>

#define JSON_PATH_MAX 1024

static void write_aircraft(FILE *f, const aircraft_t *a, double now)
{
    double seen = now - a->last_seen;
    double seen_pos = now - a->pos_time;

    (void)fprintf(f, "{\"hex\":\"%06" PRIx32 "\"", a->icao);
    if (a->has_callsign) {
        /* No escaping needed: the callsign charset is A-Z, 0-9, space, '#'. */
        (void)fprintf(f, ",\"flight\":\"%s\"", a->callsign);
    }
    if (a->category[0] != '\0') {
        (void)fprintf(f, ",\"category\":\"%s\"", a->category);
    }
    if (a->has_alt) {
        (void)fprintf(f, ",\"alt_baro\":%" PRId32, a->alt_ft);
    }
    if (a->has_vel) {
        (void)fprintf(f, ",\"gs\":%.1f,\"track\":%.1f", a->speed_kt, a->track_deg);
    }
    if (a->has_vrate) {
        (void)fprintf(f, ",\"baro_rate\":%" PRId32, a->vrate_fpm);
    }
    if (a->has_pos) {
        (void)fprintf(f, ",\"lat\":%.6f,\"lon\":%.6f,\"seen_pos\":%.1f",
                      a->lat, a->lon, (seen_pos > 0.0) ? seen_pos : 0.0);
    }
    (void)fprintf(f, ",\"messages\":%" PRIu32 ",\"seen\":%.1f}",
                  a->msgs, (seen > 0.0) ? seen : 0.0);
}

bool json_write(FILE *f, const aircraft_table_t *t, double now, double stamp)
{
    bool first = true;

    if (f == NULL || t == NULL) {
        return false;
    }

    (void)fprintf(f, "{\"now\":%.1f,\"aircraft\":[", stamp);
    for (size_t i = 0U; i < AIRCRAFT_MAX; i++) {
        if (!t->ac[i].used) {
            continue;
        }
        (void)fputs(first ? "\n" : ",\n", f);
        write_aircraft(f, &t->ac[i], now);
        first = false;
    }
    (void)fputs("\n]}\n", f);

    return ferror(f) == 0;      /* covers all the writes above */
}

bool json_save(const char *path, const aircraft_table_t *t, double now, double stamp)
{
    char tmp[JSON_PATH_MAX];

    if (path == NULL || t == NULL) {
        return false;
    }
    int n = snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof tmp) {
        return false;                       /* path too long */
    }

    FILE *f = fopen(tmp, "w");
    if (f == NULL) {
        return false;
    }
    bool ok = json_write(f, t, now, stamp);
    if (fclose(f) != 0) {                   /* flush may fail, e.g. disk full */
        ok = false;
    }
    if (ok && rename(tmp, path) != 0) {
        ok = false;
    }
    if (!ok) {
        (void)remove(tmp);
    }
    return ok;
}
