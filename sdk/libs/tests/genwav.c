/* genwav - write a POCSAG transmission as a 9600 Hz mono WAV (test signal for apptest "audio_set_rx"):
     genwav out.wav baud ric func "text" [ric func "text" ...]      (messages go one after the other, silence between)  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../cecpocsag.h"
static void le32(FILE *f, uint32_t v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); fputc(v >> 16 & 255, f); fputc(v >> 24, f); }
int main(int argc, char **argv)
{
    if (argc < 6 || (argc - 3) % 3) { fprintf(stderr, "usage: genwav out.wav baud ric func \"text\" [...]\n"); return 1; }
    uint32_t baud = (uint32_t)atoi(argv[2]);
    static int16_t pcm[400000]; int n = 0;
    for (int i = 0; i < 4800; i++) pcm[n++] = 0;                                           /* silence at the start */
    for (int a = 3; a + 2 < argc; a += 3) {
        static uint32_t cw[400];
        int ncw = cec_pocsag_enc_message(cw, 400, (uint32_t)atoi(argv[a]), atoi(argv[a + 1]), argv[a + 2]);
        if (!ncw) { fprintf(stderr, "message too long\n"); return 1; }
        int k = cec_pocsag_modulate(pcm + n, 400000 - n, cw, ncw, 576, baud, 9600, 9000);
        if (!k) { fprintf(stderr, "too long\n"); return 1; }
        n += k;
        for (int i = 0; i < 9600; i++) pcm[n++] = 0;                                       /* a second of silence */
    }
    FILE *f = fopen(argv[1], "wb"); if (!f) return 1;
    fwrite("RIFF", 1, 4, f); le32(f, 36 + n * 2); fwrite("WAVEfmt ", 1, 8, f); le32(f, 16); fputc(1, f); fputc(0, f); fputc(1, f); fputc(0, f);
    le32(f, 9600); le32(f, 19200); fputc(2, f); fputc(0, f); fputc(16, f); fputc(0, f); fwrite("data", 1, 4, f); le32(f, n * 2);
    fwrite(pcm, 2, (size_t)n, f); fclose(f);
    printf("%s: %d samples (%.1f s)\n", argv[1], n, n / 9600.0);
    return 0;
}
