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
