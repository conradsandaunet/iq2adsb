#ifndef DEMOD_H
#define DEMOD_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define DEMOD_MSG_BYTES        14U
#define DEMOD_PREAMBLE_SAMPLES 16U
#define DEMOD_MSG_SAMPLES     224U
#define DEMOD_FRAME_SAMPLES   240U
#define DEMOD_CHUNK_SAMPLES   262144U

typedef struct {
	uint64_t samples;     /* I/Q samples read */
	uint64_t preambles;   /* preamble candidates */
	uint64_t crc_ok;      /* DF17 messages received without errors */
	uint64_t fixed;       /* DF17 messages accepted after fixing one bit */
} demod_stats_t;

typedef void (*demod_cb_t)(const uint8_t msg[DEMOD_MSG_BYTES], void *ctx);

/* Called once per block, after it is read and before it is scanned. */
typedef void (*demod_tick_t)(void *ctx);

/* Builds the magnitude lookup table and forgets known aircraft. Call once
 * at startup */
void demod_init(void);

/* Converts n interleaved uint8 I/Q pairs (2n bytes) to magnitudes */
void demod_magnitude(const uint8_t *iq, uint16_t *mag, size_t n);

/* Scans n magnitude samples for DF17 messages. A message with one wrong bit is
 * corrected, but only for an aircraft heard without errors the last minute. */
size_t demod_scan(const uint16_t *mag, size_t n, demod_cb_t cb, void *ctx, demod_stats_t *st);

/* Reads a 2 Msps uint8 I/Q stream (file or pipe) in chunks until it ends.
 * `tick` may be NULL. Returns 0 on success. */
int demod_run(FILE *f, demod_cb_t cb, demod_tick_t tick, void *ctx, demod_stats_t *st);

#endif /* DEMOD_H */
