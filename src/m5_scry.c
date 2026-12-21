#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <linux/fb.h>
#include <linux/input.h>

#define W 240
#define H 240
#define MAX_APPS 32

static const uint8_t font8x8[95][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},{0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
    {0x36,0x36,0x00,0x00,0x00,0x00,0x00,0x00},{0x36,0x36,0x7F,0x36,0x7F,0x36,0x36,0x00},
    {0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0x00},{0x00,0x63,0x33,0x18,0x0C,0x66,0x63,0x00},
    {0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0x00},{0x06,0x06,0x03,0x00,0x00,0x00,0x00,0x00},
    {0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0x00},{0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0x00},
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00},{0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x06},{0x00,0x00,0x00,0x3F,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x00},{0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0x00},
    {0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0x00},{0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0x00},
    {0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0x00},{0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0x00},
    {0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0x00},{0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0x00},
    {0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0x00},{0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0x00},
    {0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0x00},{0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0x00},
    {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x00},{0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x06},
    {0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0x00},{0x00,0x00,0x3F,0x00,0x00,0x3F,0x00,0x00},
    {0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0x00},{0x1E,0x33,0x30,0x18,0x0C,0x00,0x0C,0x00},
    {0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0x00},{0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0x00},
    {0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0x00},{0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0x00},
    {0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0x00},{0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0x00},
    {0x7F,0x46,0x16,0x1E,0x16,0x06,0x0F,0x00},{0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0x00},
    {0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0x00},{0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    {0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0x00},{0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0x00},
    {0x0F,0x06,0x06,0x06,0x46,0x66,0x7F,0x00},{0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0x00},
    {0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0x00},{0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0x00},
    {0x3F,0x66,0x66,0x3E,0x06,0x06,0x0F,0x00},{0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0x00},
    {0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0x00},{0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0x00},
    {0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},{0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0x00},
    {0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0x00},{0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00},
    {0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0x00},{0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0x00},
    {0x7F,0x61,0x30,0x18,0x0C,0x46,0x7F,0x00},{0x1E,0x06,0x06,0x06,0x06,0x06,0x1E,0x00},
    {0x03,0x06,0x0C,0x18,0x30,0x60,0x40,0x00},{0x1E,0x18,0x18,0x18,0x18,0x18,0x1E,0x00},
    {0x08,0x1C,0x36,0x63,0x00,0x00,0x00,0x00},{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
    {0x0C,0x0C,0x18,0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x1E,0x30,0x3E,0x33,0x6E,0x00},
    {0x07,0x06,0x06,0x3E,0x66,0x66,0x3B,0x00},{0x00,0x00,0x1E,0x33,0x03,0x33,0x1E,0x00},
    {0x38,0x30,0x30,0x3E,0x33,0x33,0x6E,0x00},{0x00,0x00,0x1E,0x33,0x3F,0x03,0x1E,0x00},
    {0x1C,0x36,0x06,0x0F,0x06,0x06,0x0F,0x00},{0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x1F},
    {0x07,0x06,0x36,0x6E,0x66,0x66,0x67,0x00},{0x0C,0x00,0x0E,0x0C,0x0C,0x0C,0x1E,0x00},
    {0x30,0x00,0x30,0x30,0x30,0x33,0x33,0x1E},{0x07,0x06,0x66,0x36,0x1E,0x36,0x67,0x00},
    {0x0E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},{0x00,0x00,0x33,0x7F,0x7F,0x6B,0x63,0x00},
    {0x00,0x00,0x1F,0x33,0x33,0x33,0x33,0x00},{0x00,0x00,0x1E,0x33,0x33,0x33,0x1E,0x00},
    {0x00,0x00,0x3B,0x66,0x66,0x3E,0x06,0x0F},{0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x78},
    {0x00,0x00,0x3B,0x6E,0x66,0x06,0x0F,0x00},{0x00,0x00,0x3E,0x03,0x1E,0x30,0x1F,0x00},
    {0x08,0x0C,0x3E,0x0C,0x0C,0x2C,0x18,0x00},{0x00,0x00,0x33,0x33,0x33,0x33,0x6E,0x00},
    {0x00,0x00,0x33,0x33,0x33,0x1E,0x0C,0x00},{0x00,0x00,0x63,0x6B,0x7F,0x7F,0x36,0x00},
    {0x00,0x00,0x63,0x36,0x1C,0x36,0x63,0x00},{0x00,0x00,0x33,0x33,0x33,0x3E,0x30,0x1F},
    {0x00,0x00,0x3F,0x19,0x0C,0x26,0x3F,0x00},{0x38,0x0C,0x0C,0x07,0x0C,0x0C,0x38,0x00},
    {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00},{0x07,0x0C,0x0C,0x38,0x0C,0x0C,0x07,0x00},
    {0x6E,0x3B,0x00,0x00,0x00,0x00,0x00,0x00}
};

static uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}

static void fill_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t col)
{
    for (int j = y; j < y + h && j < H; j++) {
        if (j < 0) continue;
        for (int i = x; i < x + w && i < W; i++) {
            if (i < 0) continue;
            fb[j * W + i] = col;
        }
    }
}

static void draw_str(uint16_t *fb, int x, int y, const char *s, uint16_t col, int scale)
{
    while (*s) {
        char c = *s++;
        if (c < 32 || c > 126) c = '?';
        const uint8_t *g = font8x8[c - 32];
        for (int row = 0; row < 8; row++) {
            for (int col_i = 0; col_i < 8; col_i++) {
                if (g[row] & (1 << col_i)) {
                    fill_rect(fb, x + col_i * scale, y + row * scale, scale, scale, col);
                }
            }
        }
        x += 8 * scale;
    }
}
#include <math.h>
#include <signal.h>

typedef struct { uint8_t r, g, b; } RGB;
typedef struct { RGB pri, sec, hi; } Palette;

static const Palette palettes[5] = {
    { {201, 162,  39}, {220,  20,  60}, {232, 222, 200} },
    { {  0, 215, 220}, {165,  55, 255}, {225, 238, 250} },
    { {250, 170,  15}, { 16, 200, 135}, {245, 235, 215} },
    { { 56, 189, 248}, {244,  63,  94}, {230, 238, 248} },
    { {235, 130,  20}, {210,  45, 225}, {252, 245, 255} }
};

static uint16_t lerp_rgb565(RGB a, RGB b, double t, double scale)
{
    double r = (a.r + (b.r - a.r) * t) * scale;
    double g = (a.g + (b.g - a.g) * t) * scale;
    double bl = (a.b + (b.b - a.b) * t) * scale;
    if (r > 255.0) r = 255.0;
    if (g > 255.0) g = 255.0;
    if (bl > 255.0) bl = 255.0;
    return rgb565((uint8_t)r, (uint8_t)g, (uint8_t)bl);
}

typedef struct {
    uint32_t seq;
    int16_t samples[256 * 2];
} ShmAudio;

static void set_px(uint16_t *fb, int x, int y, uint16_t col)
{
    if (x >= 0 && x < W && y >= 0 && y < H)
        fb[y * W + x] = col;
}

static void draw_line(uint16_t *fb, int x0, int y0, int x1, int y1, uint16_t col, int thick)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;
    while (1) {
        if (thick <= 1) set_px(fb, x0, y0, col);
        else fill_rect(fb, x0 - thick/2, y0 - thick/2, thick, thick, col);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void draw_circle(uint16_t *fb, int cx, int cy, int r, uint16_t col)
{
    int x = r, y = 0, err = 0;
    while (x >= y) {
        set_px(fb, cx + x, cy + y, col); set_px(fb, cx + y, cy + x, col);
        set_px(fb, cx - y, cy + x, col); set_px(fb, cx - x, cy + y, col);
        set_px(fb, cx - x, cy - y, col); set_px(fb, cx - y, cy - x, col);
        set_px(fb, cx + y, cy - x, col); set_px(fb, cx + x, cy - y, col);
        y++;
        if (err <= 0) err += 2 * y + 1;
        if (err > 0) { x--; err -= 2 * x + 1; }
    }
}

int main(void)
{
    int fbfd = open("/dev/fb0", O_RDWR);
    if (fbfd < 0) return 1;

    struct fb_fix_screeninfo finfo;
    struct fb_var_screeninfo vinfo;
    ioctl(fbfd, FBIOGET_FSCREENINFO, &finfo);
    ioctl(fbfd, FBIOGET_VSCREENINFO, &vinfo);
    size_t fb_bytes = W * H * 2;
    size_t map_len = finfo.smem_len ? finfo.smem_len : fb_bytes * 2;
    int num_pages = map_len / fb_bytes;
    uint16_t *fb = mmap(NULL, map_len, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
    if (fb == MAP_FAILED) { close(fbfd); return 1; }

    ShmAudio *shm = NULL;
    int sfd = open("/dev/shm/m5_audio_pcm", O_CREAT | O_RDWR, 0666);
    if (sfd >= 0) {
        ftruncate(sfd, sizeof(ShmAudio));
        shm = mmap(NULL, sizeof(ShmAudio), PROT_READ, MAP_SHARED, sfd, 0);
        close(sfd);
        if (shm == MAP_FAILED) shm = NULL;
    }

    int ts_fd = open("/dev/input/event0", O_RDONLY | O_NONBLOCK);
    if (ts_fd >= 0) ioctl(ts_fd, EVIOCGRAB, 1);
    int key_fd = open("/dev/input/event3", O_RDONLY | O_NONBLOCK);

    uint16_t c_bg      = rgb565(0, 0, 0);
    uint16_t c_gold    = rgb565(201, 162, 39);
    uint16_t c_gold_d  = rgb565(110, 82, 20);
    uint16_t c_crimson = rgb565(220, 20, 60);
    uint16_t c_crim_d  = rgb565(115, 12, 34);
    uint16_t c_bone    = rgb565(232, 222, 200);

    int mode = 0, tx = -1, ty = -1, touched = 0, frame_cnt = 0, marquee_x = 12;
    double angle = 0.0, pal_phase = 0.0, bass_env = 0.0, mid_env = 0.0, high_env = 0.0;
    uint32_t last_seq = 0;
    int16_t local_pcm[256 * 2];
    memset(local_pcm, 0, sizeof(local_pcm));
    char track_title[256] = "SCRYING THE AETHER";

    while (1) {
        if ((frame_cnt++ % 25) == 0) {
            FILE *tf = fopen("/dev/shm/m5_now_playing", "r");
            if (tf) {
                char buf[256];
                if (fgets(buf, sizeof(buf), tf)) {
                    size_t l = strlen(buf);
                    while (l > 0 && (buf[l-1] == '\n' || buf[l-1] == '\r')) buf[--l] = '\0';
                    if (l > 0 && strcmp(buf, track_title) != 0) {
                        strncpy(track_title, buf, sizeof(track_title) - 1);
                        track_title[sizeof(track_title) - 1] = '\0';
                        marquee_x = 20;
                    }
                }
                fclose(tf);
            }
        }

        struct input_event ev;
        while (ts_fd >= 0 && read(ts_fd, &ev, sizeof(ev)) == sizeof(ev)) {
            if (ev.type == EV_ABS) {
                if (ev.code == ABS_MT_POSITION_X || ev.code == ABS_X) tx = ev.value;
                if (ev.code == ABS_MT_POSITION_Y || ev.code == ABS_Y) ty = ev.value;
            } else if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
                if (ev.value == 1) touched = 1;
                else if (ev.value == 0 && touched) {
                    touched = 0;
                    if (ty >= 198) goto exit_scry;
                    mode = (mode + 1) % 4;
                }
            }
        }
        while (key_fd >= 0 && read(key_fd, &ev, sizeof(ev)) == sizeof(ev)) {
            if (ev.type == EV_KEY && ev.value == 1 && (ev.code == 115 || ev.code == 116))
                goto exit_scry;
        }

        int active = 0;
        if (shm && shm->seq != last_seq) {
            last_seq = shm->seq;
            memcpy(local_pcm, shm->samples, sizeof(local_pcm));
            active = 1;
        }

        double lp = 0.0, prev_lp = 0.0, sum_b = 0.0, sum_m = 0.0, sum_h = 0.0;
        for (int i = 0; i < 256; i++) {
            double mono = ((double)local_pcm[i * 2] + (double)local_pcm[i * 2 + 1]) * 0.5 / 32768.0;
            if (!active) mono *= 0.15;
            prev_lp = lp;
            lp += 0.12 * (mono - lp);
            double hp = mono - lp;
            double bp = lp - prev_lp;
            sum_b += lp * lp;
            sum_m += bp * bp * 18.0;
            sum_h += hp * hp * 4.0;
        }
        double b_rms = sqrt(sum_b / 256.0) * 3.2;
        double m_rms = sqrt(sum_m / 256.0) * 2.8;
        double h_rms = sqrt(sum_h / 256.0) * 3.5;
        if (b_rms > 1.0) b_rms = 1.0;
        if (m_rms > 1.0) m_rms = 1.0;
        if (h_rms > 1.0) h_rms = 1.0;

        bass_env = (b_rms > bass_env) ? (bass_env * 0.35 + b_rms * 0.65) : (bass_env * 0.86);
        mid_env  = (m_rms > mid_env)  ? (mid_env  * 0.40 + m_rms * 0.60) : (mid_env  * 0.85);
        high_env = (h_rms > high_env) ? (high_env * 0.30 + h_rms * 0.70) : (high_env * 0.82);

        angle += 0.018 + bass_env * 0.07;
        pal_phase += 0.0028 + bass_env * 0.003;
        if (pal_phase >= 5.0) pal_phase -= 5.0;
        int p0 = (int)pal_phase % 5;
        int p1 = (p0 + 1) % 5;
        double pt = pal_phase - (int)pal_phase;
        c_gold    = lerp_rgb565(palettes[p0].pri, palettes[p1].pri, pt, 1.0);
        c_gold_d  = lerp_rgb565(palettes[p0].pri, palettes[p1].pri, pt, 0.52);
        c_crimson = lerp_rgb565(palettes[p0].sec, palettes[p1].sec, pt, 1.0);
        c_crim_d  = lerp_rgb565(palettes[p0].sec, palettes[p1].sec, pt, 0.48);
        c_bone    = lerp_rgb565(palettes[p0].hi,  palettes[p1].hi,  pt, 1.0);

        ioctl(fbfd, FBIOGET_VSCREENINFO, &vinfo);
        uint16_t *cur_fb = fb + (vinfo.yoffset == 240 ? (W * H) : 0);
        fill_rect(cur_fb, 0, 0, W, H, c_bg);

        int tw = (int)strlen(track_title) * 8;
        if (tw <= 228) {
            draw_str(cur_fb, (W - tw) / 2, 6, track_title, c_gold, 1);
        } else {
            draw_str(cur_fb, marquee_x, 6, track_title, c_gold, 1);
            marquee_x -= 1;
            if (marquee_x + tw < 0) marquee_x = W;
        }

        int cx = 120, cy = 112;
        int outer_r = 88 + (int)(bass_env * 8.0);
        draw_circle(cur_fb, cx, cy, outer_r, c_gold);
        draw_circle(cur_fb, cx, cy, outer_r - 5, c_crim_d);

        for (int k = 0; k < 24; k++) {
            double a = angle + k * (M_PI / 12.0);
            int r1 = outer_r - 5;
            int r2 = outer_r + ((k % 3 == 0) ? 4 : 1);
            draw_line(cur_fb,
                      cx + (int)(cos(a) * r1), cy + (int)(sin(a) * r1),
                      cx + (int)(cos(a) * r2), cy + (int)(sin(a) * r2),
                      (k % 3 == 0) ? c_crimson : c_gold_d, 1);
        }

        if (mode == 0) {
            double r_star = 48.0 + bass_env * 34.0;
            double rot = -M_PI / 2.0 + sin(angle * 0.5) * 0.25;
            int vx[5], vy[5];
            for (int k = 0; k < 5; k++) {
                double a = rot + k * (2.0 * M_PI / 5.0);
                vx[k] = cx + (int)(cos(a) * r_star);
                vy[k] = cy + (int)(sin(a) * r_star);
            }
            int ord[6] = { 0, 2, 4, 1, 3, 0 };
            for (int s = 0; s < 5; s++) {
                draw_line(cur_fb, vx[ord[s]], vy[ord[s]], vx[ord[s+1]], vy[ord[s+1]],
                          c_crimson, bass_env > 0.45 ? 3 : 2);
            }
            int px0 = 0, py0 = 0;
            for (int i = 0; i <= 64; i++) {
                int idx = (i & 63) * 4;
                double smp = (double)local_pcm[idx * 2] / 32768.0;
                double rr = 28.0 + mid_env * 14.0 + smp * (18.0 + high_env * 22.0);
                double a = (i / 64.0) * 2.0 * M_PI - angle;
                int px = cx + (int)(cos(a) * rr);
                int py = cy + (int)(sin(a) * rr);
                if (i > 0) draw_line(cur_fb, px0, py0, px, py, c_bone, 1);
                px0 = px; py0 = py;
            }
        } else if (mode == 1) {
            int px0 = cx, py0 = cy;
            for (int i = 0; i < 192; i += 2) {
                double l = (double)local_pcm[i * 2] / 32768.0;
                double r = (double)local_pcm[i * 2 + 1] / 32768.0;
                double u = (l + r) * 0.707;
                double v = (l - r) * 0.707;
                double ca = cos(angle * 0.7), sa = sin(angle * 0.7);
                int px = cx + (int)((u * ca - v * sa) * 95.0);
                int py = cy + (int)((u * sa + v * ca) * 95.0);
                if (i > 0) draw_line(cur_fb, px0, py0, px, py, (i % 4 == 0) ? c_gold : c_crimson, 2);
                px0 = px; py0 = py;
            }
            draw_circle(cur_fb, cx, cy, 8 + (int)(bass_env * 18.0), c_bone);
        }
        else if (mode == 2) {
            for (int b = 0; b < 16; b++) {
                double acc = 0.0;
                for (int j = 0; j < 16; j++) {
                    double s = (double)local_pcm[(b * 16 + j) * 2] / 32768.0;
                    acc += fabs(s);
                }
                int bh = (int)((acc / 16.0) * 180.0);
                if (bh > 68) bh = 68;
                int bx = 42 + b * 10;
                fill_rect(cur_fb, bx, cy - bh, 7, bh * 2 + 2, (b < 5) ? c_crimson : c_gold);
                fill_rect(cur_fb, bx, cy - bh - 3, 7, 2, c_bone);
            }
        } else {
            /* MODE 3: Classic Triggered CRT Oscilloscope */
            draw_line(cur_fb, cx - 76, cy, cx + 76, cy, c_gold_d, 1);
            draw_line(cur_fb, cx, cy - 76, cx, cy + 76, c_gold_d, 1);
            for (int g = -60; g <= 60; g += 20) {
                set_px(cur_fb, cx + g, cy - 2, c_gold);
                set_px(cur_fb, cx + g, cy + 2, c_gold);
                set_px(cur_fb, cx - 2, cy + g, c_gold);
                set_px(cur_fb, cx + 2, cy + g, c_gold);
            }
            int trig = 0;
            for (int i = 1; i < 96; i++) {
                if (local_pcm[(i - 1) * 2] <= 0 && local_pcm[i * 2] > 0) {
                    trig = i;
                    break;
                }
            }
            int px0 = 0, py0 = 0;
            for (int x = 0; x < 152; x++) {
                int idx = trig + x;
                if (idx > 255) idx = 255;
                double l = (double)local_pcm[idx * 2] / 32768.0;
                double r = (double)local_pcm[idx * 2 + 1] / 32768.0;
                int px = (cx - 76) + x;
                int py = cy - (int)(((l + r) * 0.5) * 66.0);
                if (py < cy - 74) py = cy - 74;
                if (py > cy + 74) py = cy + 74;
                if (x > 0) draw_line(cur_fb, px0, py0, px, py, c_bone, 2);
                px0 = px; py0 = py;
            }
        }

        fill_rect(cur_fb, 16, 210, 208, 24, c_crimson);
        draw_str(cur_fb, 68, 214, "< EXIT", c_bone, 2);

        for (int p = 0; p < num_pages; p++) {
            uint16_t *dst = fb + p * (W * H);
            if (dst != cur_fb) memcpy(dst, cur_fb, fb_bytes);
        }
        vinfo.activate = FB_ACTIVATE_NOW;
        ioctl(fbfd, FBIOPAN_DISPLAY, &vinfo);
        usleep(28000);
    }

exit_scry:
    if (ts_fd >= 0) { ioctl(ts_fd, EVIOCGRAB, 0); close(ts_fd); }
    if (key_fd >= 0) close(key_fd);
    munmap(fb, map_len);
    close(fbfd);
    return 0;
}
