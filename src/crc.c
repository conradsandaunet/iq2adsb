#include "crc.h"

#define CRC24_POLY 0x1FFF409UL

uint32_t crc24(const uint8_t *msg, size_t len) {
	uint32_t crc = 0U;
	
	if (msg == NULL) {
		return 0xFFFFFFFFUL;
	}
	
	for (size_t i = 0U; i < len; i++) {
		crc ^= (uint32_t)msg[i] << 16;
		for (int b = 0; b < 8; b++) {
			crc <<= 1;
			if ((crc & 0x1000000UL) != 0U) {
				crc ^= (uint32_t)CRC24_POLY; 
			}
		}
	}
	
	return crc & 0xFFFFFFUL;
	
}

int crc24_error_bit(uint32_t rem, int bits) {
	/* The CRC is linear, so the remainder of a damaged message depends only
	 * on which bit is wrong: x^24 mod G for the last bit, and one more step
	 * of the shift register for each bit before it. */
	uint32_t s = CRC24_POLY & 0xFFFFFFUL;

	for (int bit = bits - 1; bit >= 0; bit--) {
		if (s == rem) {
			return bit;
		}
		s <<= 1;
		if ((s & 0x1000000UL) != 0U) {
			s ^= (uint32_t)CRC24_POLY;
		}
	}
	return -1;
}
