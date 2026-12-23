#ifndef DEMOD_H
#define DEMOD_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define DEMO_MSG_BYTES        14U
#define DEMO_PREAMBLE_SAMPLES 16U
#define DEMOD_MSG_SAMPLES     224U
#define DEMOD_FRAME_SAMPLES   240U
#define DEMOD_CHUNK_SAMPLES   262144U

typedef struct {
	uint64_t samples;     /* I/Q samples read */
	uint64_t preambles;   /* preamble candidates */
	uint64_t crc_ok;      /* DF17 messages with valid CRC */
} demod_stats_t;

typedef void (*demod_cb_t)(const uint8_t msg[DEMOD_MSG_BYTES], void *ctx);

