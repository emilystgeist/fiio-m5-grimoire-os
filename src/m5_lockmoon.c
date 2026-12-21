#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <time.h>

#define W 240
#define H 240

static uint32_t crc_table[256];
static void init_crc(void) {
    for (uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for (int k = 0; k < 8; k++) c = (c & 1) ? (0xEDB88320U ^ (c >> 1)) : (c >> 1);
        crc_table[n] = c;
    }
}
static uint32_t update_crc(uint32_t crc, const uint8_t *buf, size_t len) {
    uint32_t c = crc;
    for (size_t i = 0; i < len; i++) c = crc_table[(c ^ buf[i]) & 0xFF] ^ (c >> 8);
    return c;
}
static void write_be32(FILE *f, uint32_t v) {
    uint8_t b[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
    fwrite(b, 1, 4, f);
}
static void write_chunk(FILE *f, const char type[4], const uint8_t *data, uint32_t len) {
    write_be32(f, len);
    fwrite(type, 1, 4, f);
    if (len) fwrite(data, 1, len, f);
    uint32_t c = update_crc(0xFFFFFFFFU, (const uint8_t *)type, 4);
    if (len) c = update_crc(c, data, len);
    write_be32(f, c ^ 0xFFFFFFFFU);
}

static void save_png_rgb24(const char *path, const uint8_t *rgb) {
    init_crc();
    FILE *f = fopen(path, "wb");
    if (!f) return;
    static const uint8_t sig[8] = {137,80,78,71,13,10,26,10};
    fwrite(sig, 1, 8, f);

    uint8_t ihdr[13] = {0,0,0,W, 0,0,0,H, 8, 2, 0, 0, 0};
    write_chunk(f, "IHDR", ihdr, 13);

    size_t raw_len = H * (1 + W * 3);
    uint8_t *raw = malloc(raw_len);
    uint32_t s1 = 1, s2 = 0;
    for (int y = 0; y < H; y++) {
        raw[y * (1 + W * 3)] = 0;
        memcpy(&raw[y * (1 + W * 3) + 1], &rgb[y * W * 3], W * 3);
    }
    for (size_t i = 0; i < raw_len; i++) {
        s1 = (s1 + raw[i]) % 65521U;
        s2 = (s2 + s1) % 65521U;
    }

    size_t max_z = raw_len + 64;
    uint8_t *zbuf = malloc(max_z);
    size_t zp = 0;
    zbuf[zp++] = 0x78;
    zbuf[zp++] = 0x01;
    size_t pos = 0;
    while (pos < raw_len) {
        size_t blk = raw_len - pos;
        if (blk > 32768) blk = 32768;
        uint8_t last = (pos + blk == raw_len) ? 1 : 0;
        zbuf[zp++] = last;
        zbuf[zp++] = (uint8_t)(blk & 0xFF);
        zbuf[zp++] = (uint8_t)((blk >> 8) & 0xFF);
        uint16_t nblk = (uint16_t)(~blk);
        zbuf[zp++] = (uint8_t)(nblk & 0xFF);
        zbuf[zp++] = (uint8_t)((nblk >> 8) & 0xFF);
        memcpy(&zbuf[zp], &raw[pos], blk);
        zp += blk;
        pos += blk;
    }
    uint32_t adler = (s2 << 16) | s1;
    zbuf[zp++] = (uint8_t)(adler >> 24);
    zbuf[zp++] = (uint8_t)(adler >> 16);
    zbuf[zp++] = (uint8_t)(adler >> 8);
    zbuf[zp++] = (uint8_t)adler;

    write_chunk(f, "IDAT", zbuf, (uint32_t)zp);
    write_chunk(f, "IEND", NULL, 0);
    free(zbuf);
    free(raw);
    fclose(f);
}

int main(int argc, char **argv) {
    const char *base_rgb = (argc > 1) ? argv[1] : "/data/m5_apps/ui/lock_screen/bg1_base.rgb";
    const char *out_png  = (argc > 2) ? argv[2] : "/data/m5_apps/ui/lock_screen/bg1.png";

    uint8_t *rgb = calloc(W * H * 3, 1);
    FILE *bf = fopen(base_rgb, "rb");
    if (bf) {
        fread(rgb, 1, W * H * 3, bf);
        fclose(bf);
    }

    time_t now = time(NULL);
    double days = ((double)now - 947182440.0) / 86400.0;
    double synodic = 29.530588853;
    double age = fmod(days, synodic);
    if (age < 0) age += synodic;
    double phase = (age / synodic) * 2.0 * M_PI;
    int waxing = (phase <= M_PI);
    double cos_p = cos(phase);

    int cx = 191, cy = 191, R = 37;
    for (int dy = -R - 3; dy <= R + 3; dy++) {
        for (int dx = -R - 3; dx <= R + 3; dx++) {
            int px = cx + dx, py = cy + dy;
            if (px < 0 || px >= W || py < 0 || py >= H) continue;
            double dist = sqrt((double)(dx * dx + dy * dy));
            uint8_t *p = &rgb[(py * W + px) * 3];

            if (dist > R && dist <= R + 3.5) {
                double ring = 1.0 - fabs(dist - (R + 1.2)) / 2.3;
                if (ring > 0) {
                    p[0] = (uint8_t)(p[0] * (1.0 - 0.55 * ring) + 201 * 0.55 * ring);
                    p[1] = (uint8_t)(p[1] * (1.0 - 0.55 * ring) + 162 * 0.55 * ring);
                    p[2] = (uint8_t)(p[2] * (1.0 - 0.55 * ring) + 39  * 0.55 * ring);
                }
            } else if (dist <= R) {
                double max_x = sqrt((double)(R * R - dy * dy));
                double term_x = max_x * cos_p;
                int lit = waxing ? (dx >= term_x) : (dx <= -term_x);
                double shade = 0.82 + 0.18 * (1.0 - (dist / (double)R) * 0.5);
                if (lit) {
                    p[0] = (uint8_t)(236 * shade);
                    p[1] = (uint8_t)(224 * shade);
                    p[2] = (uint8_t)(196 * shade);
                } else {
                    p[0] = (uint8_t)(p[0] * 0.25 + 22);
                    p[1] = (uint8_t)(p[1] * 0.25 + 16);
                    p[2] = (uint8_t)(p[2] * 0.25 + 24);
                }
            }
        }
    }

    save_png_rgb24(out_png, rgb);
    free(rgb);
    return 0;
}
