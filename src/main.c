#include <inttypes.h>
#include <stdio.h>

#include "demod.h"
#include "modes.h"

static void print_msg(const uint8_t msg[DEMOD_MSG_BYTES], void *ctx)
{
    (void)ctx;
    (void)putchar('*');
    for (size_t i = 0U; i < DEMOD_MSG_BYTES; i++) {
        (void)printf("%02x", msg[i]);
    }
    (void)puts(";");

    modes_msg_t m;
    int32_t alt;
    if (modes_parse(msg, &m) && modes_altitude(msg, &alt)) {
        (void)fprintf(stderr, "ICAO %06" PRIX32 "  TC %u  alt %" PRId32 " ft\n",
                      m.icao, (unsigned)m.tc, alt);
    }
}
int main(int argc, char **argv)
{
    demod_stats_t st = {0U, 0U, 0U};

    if (argc != 2) {
        (void)fprintf(stderr, "usage: %s capture.bin\n", argv[0]);
        return 2;
    }

    FILE *f = fopen(argv[1], "rb");
    if (f == NULL) {
        (void)fprintf(stderr, "cannot open %s\n", argv[1]);
        return 1;
    }

    demod_init();
    int rc = demod_run(f, print_msg, NULL, &st);
    (void)fclose(f);

    (void)fprintf(stderr, "samples=%" PRIu64 " preambles=%" PRIu64
                  " crc_ok=%" PRIu64 "\n", st.samples, st.preambles, st.crc_ok);
    return rc;
}
