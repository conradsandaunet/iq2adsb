#include <stdio.h>
#include <string.h>
#include "json.h"

#define OUT "test_json_out.json"

static const uint8_t KLM[14]  = {0x8D,0x48,0x40,0xD6,0x20,0x2C,0xC3,0x71,0xC3,0x2C,0xE0,0x57,0x60,0x98};
static const uint8_t EVEN[14] = {0x8D,0x40,0x62,0x1D,0x58,0xC3,0x82,0xD6,0x90,0xC8,0xAC,0x28,0x63,0xA7};

static aircraft_table_t g_t;

/* Saves the table, reads the file back and compares it with `want`. */
static int save_is(double now, double stamp, const char *want)
{
    char got[1024];

    if (!json_save(OUT, &g_t, now, stamp)) return 1;
    FILE *f = fopen(OUT, "r");
    if (f == NULL) return 1;
    size_t n = fread(got, 1U, sizeof got - 1U, f);
    (void)fclose(f);
    got[n] = '\0';
    if (strcmp(got, want) != 0) {
        (void)printf("got:  %s\nwant: %s\n", got, want);
        return 1;
    }
    return 0;
}

static int check_empty(void)
{
    aircraft_table_init(&g_t, 52.0, 4.0);
    return save_is(1.0, 1.0, "{\"now\":1.0,\"aircraft\":[\n]}\n");
}

/* Also overwrites the file from check_empty. Unknown fields are left out. */
static int check_two(void)
{
    aircraft_table_init(&g_t, 52.0, 4.0);
    (void)aircraft_update(&g_t, KLM, 10.0);
    (void)aircraft_update(&g_t, EVEN, 11.5);
    (void)strcpy(g_t.ac[0].category, "A3");
    return save_is(12.0, 1800000012.0,
        "{\"now\":1800000012.0,\"aircraft\":[\n"
        "{\"hex\":\"4840d6\",\"flight\":\"KLM1023\",\"category\":\"A3\",\"messages\":1,\"seen\":2.0},\n"
        "{\"hex\":\"40621d\",\"alt_baro\":38000,\"lat\":52.257202,\"lon\":3.919373,\"seen_pos\":0.5,"
        "\"messages\":1,\"seen\":0.5}\n]}\n");
}

static int check_errors(void)
{
    if (json_save("no_such_dir/x.json", &g_t, 1.0, 1.0)) return 1;
    if (json_save(NULL, &g_t, 1.0, 1.0)) return 1;
    if (json_write(NULL, &g_t, 1.0, 1.0)) return 1;
    FILE *f = fopen(OUT ".tmp", "r");       /* no temporary file left behind */
    if (f != NULL) { (void)fclose(f); return 1; }
    return 0;
}

int main(void)
{
    int rc = 0;
    if (check_empty())  { puts("empty FEIL");  rc = 1; }
    if (check_two())    { puts("two FEIL");    rc = 1; }
    if (check_errors()) { puts("errors FEIL"); rc = 1; }
    (void)remove(OUT);
    if (rc == 0) { puts("json OK"); }
    return rc;
}
