#define _POSIX_C_SOURCE 200809L    /* nanosleep, clock_gettime */

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "aircraft.h"
#include "demod.h"
#include "json.h"

#define SAMPLE_RATE_HZ 2000000.0
#define REF_LAT 59.91   /* receiver position (Oslo) */
#define REF_LON 10.75
#define JSON_INTERVAL_S 1.0
#define AIRCRAFT_TIMEOUT_S 60.0

typedef struct {
    aircraft_table_t *table;
    const demod_stats_t *st;
    bool raw;               /* print *hex; lines instead of the table */
    const char *json_path;  /* NULL = no JSON output */
    double next_json;       /* time of the next JSON write */
    bool json_failed;
    bool realtime;          /* play the capture back at normal speed */
    double wall_start;      /* wall clock at capture time 0 */
} app_t;

static aircraft_table_t g_table;

static void print_hex(const uint8_t msg[DEMOD_MSG_BYTES])
{
    (void)putchar('*');
    for (size_t i = 0U; i < DEMOD_MSG_BYTES; i++) {
        (void)printf("%02x", msg[i]);
    }
    (void)puts(";");
}

static void save_json(app_t *app, double now)
{
    if (app->json_path != NULL && !json_save(app->json_path, app->table, now)) {
        app->json_failed = true;
    }
}

static double wall_now(void)
{
    struct timespec ts = {0};
    (void)clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
}

/* With --realtime: sleeps until the wall clock has reached capture time t. */
static void wait_until(const app_t *app, double t)
{
    if (!app->realtime) {
        return;
    }
    double left = (app->wall_start + t) - wall_now();
    if (left > 0.0) {
        struct timespec ts;
        ts.tv_sec = (time_t)left;
        ts.tv_nsec = (long)((left - (double)ts.tv_sec) * 1e9);
        (void)nanosleep(&ts, NULL);
    }
}

/* Moves the capture clock forward to `now`. Expires old aircraft and writes
 * the JSON file once per second on the way, also when no messages arrive. */
static void advance_to(app_t *app, double now)
{
    while (app->next_json <= now) {
        wait_until(app, app->next_json);
        (void)aircraft_expire(app->table, app->next_json, AIRCRAFT_TIMEOUT_S);
        save_json(app, app->next_json);
        app->next_json += JSON_INTERVAL_S;
    }
    wait_until(app, now);
}

static void on_msg(const uint8_t msg[DEMOD_MSG_BYTES], void *ctx)
{
    app_t *app = (app_t *)ctx;
    /* time of this message = samples read so far (chunk resolution) */
    double now = (double)app->st->samples / SAMPLE_RATE_HZ;

    advance_to(app, now);
    (void)aircraft_update(app->table, msg, now);
    if (app->raw) {
        print_hex(msg);
    }
}

static void print_table(const aircraft_table_t *t)
{
    (void)printf("%-6s %-8s %7s %9s %9s %5s %5s %6s %4s\n",
                 "ICAO", "FLIGHT", "ALT_FT", "LAT", "LON", "KT", "TRK", "VR", "MSG");
    for (size_t i = 0U; i < AIRCRAFT_MAX; i++) {
        const aircraft_t *a = &t->ac[i];
        if (!a->used) {
            continue;
        }
        (void)printf("%06" PRIX32 " %-8s", a->icao, a->has_callsign ? a->callsign : "-");
        if (a->has_alt) { (void)printf(" %7" PRId32, a->alt_ft); } else { (void)printf(" %7s", "-"); }
        if (a->has_pos) { (void)printf(" %9.4f %9.4f", a->lat, a->lon); } else { (void)printf(" %9s %9s", "-", "-"); }
        if (a->has_vel) { (void)printf(" %5.0f %5.0f", a->speed_kt, a->track_deg); } else { (void)printf(" %5s %5s", "-", "-"); }
        if (a->has_vrate) { (void)printf(" %6" PRId32, a->vrate_fpm); } else { (void)printf(" %6s", "-"); }
        (void)printf(" %4" PRIu32 "\n", a->msgs);
    }
}

int main(int argc, char **argv)
{
    demod_stats_t st = {0U, 0U, 0U};

    bool raw = false;
    bool realtime = false;
    const char *json_path = NULL;
    const char *path = NULL;
    bool usage = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--raw") == 0) {
            raw = true;
        } else if (strcmp(argv[i], "--realtime") == 0) {
            realtime = true;
        } else if (strcmp(argv[i], "--json") == 0 && (i + 1) < argc) {
            i++;
            json_path = argv[i];
        } else if (argv[i][0] != '-' && path == NULL) {
            path = argv[i];
        } else {
            usage = true;
        }
    }
    if (usage || path == NULL) {
        (void)fprintf(stderr, "usage: %s [--raw] [--realtime] [--json FILE] capture.bin\n", argv[0]);
        return 2;
    }

    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        (void)fprintf(stderr, "cannot open %s\n", path);
        return 1;
    }

    aircraft_table_init(&g_table, REF_LAT, REF_LON);
    app_t app = {
        .table = &g_table, .st = &st, .raw = raw,
        .json_path = json_path, .next_json = 0.0, .json_failed = false,
        .realtime = realtime, .wall_start = wall_now()
    };

    demod_init();
    int rc = demod_run(f, on_msg, &app, &st);
    (void)fclose(f);

    double end = (double)st.samples / SAMPLE_RATE_HZ;
    advance_to(&app, end);
    (void)aircraft_expire(&g_table, end, AIRCRAFT_TIMEOUT_S);
    save_json(&app, end);
    if (app.json_failed) {
        (void)fprintf(stderr, "cannot write %s\n", json_path);
        rc = 1;
    }

    if (!raw) {
        print_table(&g_table);
    }
    (void)fprintf(stderr, "samples=%" PRIu64 " preambles=%" PRIu64 " crc_ok=%" PRIu64 " aircraft=%zu\n",
                  st.samples, st.preambles, st.crc_ok, aircraft_count(&g_table));
    return rc;
}
