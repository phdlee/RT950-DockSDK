/* cec/codec.h - module CODEC: LZ4 block packer / unpacker, G.726 ADPCM, CRC-32. */
#ifndef CEC_CODEC_H
#define CEC_CODEC_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_CODEC  CEC_FOURCC('C', 'O', 'D', 'C')
#define CEC_CODEC_VER  1u

typedef struct {
    cec_mod_hdr_t h;
    int  (*lz4_decode)(const void *src, int src_len, void *dst, int dst_cap);          /* bytes, -1 = damaged / too small */
    int  (*lz4_encode)(const void *src, int n, void *dst, int dst_cap, uint16_t *hash);  /* hash: 512 x uint16 work */
    void (*g726_init)(cec_g726_t *s, int kbps);                                        /* 16 / 24 / 32 / 40 */
    int  (*g726_encode)(cec_g726_t *s, int16_t pcm);                    /* one 8 kHz 16 bit sample -> one code (2..5 bits by the rate of g726_init) */
    int16_t (*g726_decode)(cec_g726_t *s, int code);                    /* one code -> one sample */
    int  (*g726_enc_block)(cec_g726_t *s, const int16_t *pcm, int n, uint8_t *out); /* n samples -> packed codes in out; returns the bytes written */
    int  (*g726_dec_block)(cec_g726_t *s, const uint8_t *in, int n, int16_t *pcm); /* packed codes in -> n samples; returns the samples written */
    uint32_t (*crc32)(uint32_t crc, const void *p, uint32_t n);                         /* IEEE, start with 0 */
    /* --- version 1 ends here --- */
} cec_codec_t;

#endif
