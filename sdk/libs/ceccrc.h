/* ceccrc.h - CRC routines for protocols (open source SDK, header only, clean-room from the published polynomials) */
#ifndef CECCRC_H
#define CECCRC_H
#include <stdint.h>
#include <stddef.h>

/* CRC-16/CCITT-FALSE (poly 0x1021, MSB first, init 0xFFFF as given, no final xor): XMODEM / many serial protocols use init 0 */
static inline uint16_t cec_crc16_ccitt(uint16_t crc, const void *data, size_t n)
{
    const uint8_t *p = (const uint8_t *)data;
    while (n--) { crc ^= (uint16_t)(*p++ << 8); for (int i = 0; i < 8; i++) crc = (uint16_t)((crc & 0x8000u) ? (crc << 1) ^ 0x1021u : (unsigned)(crc << 1)); }
    return crc;
}
/* CRC-16/X.25 (HDLC / AX.25 frame check sequence: poly 0x8408 reflected, init 0xFFFF, final xor 0xFFFF). Sent low byte first. */
static inline uint16_t cec_crc16_x25(const void *data, size_t n)
{
    const uint8_t *p = (const uint8_t *)data;
    uint16_t crc = 0xFFFFu;
    while (n--) { crc ^= *p++; for (int i = 0; i < 8; i++) crc = (uint16_t)((crc & 1u) ? (crc >> 1) ^ 0x8408u : (unsigned)(crc >> 1)); }
    return (uint16_t)~crc;
}
/* CRC-32 (IEEE 802.3, zlib): pass 0 for a new message, the previous result to continue */
static inline uint32_t cec_crc32(uint32_t crc, const void *data, size_t n)
{
    const uint8_t *p = (const uint8_t *)data;
    crc = ~crc;
    while (n--) { crc ^= *p++; for (int i = 0; i < 8; i++) crc = crc & 1u ? crc >> 1 ^ 0xEDB88320u : crc >> 1; }
    return ~crc;
}
#endif
