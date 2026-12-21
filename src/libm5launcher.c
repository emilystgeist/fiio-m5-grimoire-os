#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/cachectl.h>

#define HOOK_ADDR 0x510d80UL

typedef struct {
    uint32_t seq;
    int16_t samples[256 * 2];
} ShmAudio;

static ShmAudio *shm_audio = NULL;

/* Last.fm Audioscrobbler 1.1 state */
static char cur_path[512] = "";
static char cur_artist[128] = "";
static char cur_album[128] = "";
static char cur_track[128] = "";
static int  cur_tracknum = 0;
static time_t cur_start_ts = 0;
static uint64_t cur_frames_played = 0;

static void sanitize_tsv(char *s)
{
    for (; *s; s++) {
        if (*s == '\t' || *s == '\n' || *s == '\r') *s = ' ';
    }
}

static void flush_scrobble(void)
{
    if (!cur_track[0] || !cur_artist[0]) return;
    unsigned int played_sec = (unsigned int)(cur_frames_played / 44100ULL);
    if (played_sec < 30) return; /* Audioscrobbler rule: must play >= 30s */

    const char *log_path = "/mnt/sd_0/.scrobbler.log";
    struct stat st;
    int need_header = (stat(log_path, &st) != 0 || st.st_size == 0);

    FILE *f = fopen(log_path, "a");
    if (!f) return;

    if (need_header) {
        fprintf(f, "#AUDIOSCROBBLER/1.1\n");
        fprintf(f, "#TZ/UNKNOWN\n");
        fprintf(f, "#CLIENT/FiiO M5 Grimoire OS 1.0\n");
    }

    sanitize_tsv(cur_artist);
    sanitize_tsv(cur_album);
    sanitize_tsv(cur_track);

    /* Estimate total track length >= played_sec */
    unsigned int est_len = played_sec < 180 ? 180 : played_sec;
    fprintf(f, "%s\t%s\t%s\t%d\t%u\tL\t%ld\n",
            cur_artist, cur_album, cur_track, cur_tracknum, est_len, (long)cur_start_ts);
    fclose(f);
}

static void check_track_path(const char *path)
{
    if (!path || strncmp(path, "/mnt/sd_0/", 10) != 0) return;
    const char *dot = strrchr(path, '.');
    if (!dot) return;
    if (strcasecmp(dot, ".flac") != 0 && strcasecmp(dot, ".mp3") != 0 &&
        strcasecmp(dot, ".wav")  != 0 && strcasecmp(dot, ".ogg") != 0 &&
        strcasecmp(dot, ".m4a")  != 0 && strcasecmp(dot, ".aac") != 0 &&
        strcasecmp(dot, ".dsf")  != 0 && strcasecmp(dot, ".dff") != 0 &&
        strcasecmp(dot, ".ape")  != 0 && strcasecmp(dot, ".opus") != 0 &&
        strcasecmp(dot, ".wma")  != 0) return;

    /* Ignore duplicate opens of the exact same file */
    if (strcmp(path, cur_path) == 0) return;

    /* Commit previous track to .scrobbler.log if >= 30s played */
    flush_scrobble();

    strncpy(cur_path, path, sizeof(cur_path) - 1);
    cur_path[sizeof(cur_path) - 1] = '\0';
    cur_frames_played = 0;
    cur_start_ts = time(NULL);
    cur_tracknum = 0;
    cur_artist[0] = '\0';
    cur_album[0] = '\0';
    cur_track[0] = '\0';

    char tmp[512];
    strncpy(tmp, path, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';

    char *slash = strrchr(tmp, '/');
    if (!slash) return;
    *slash = '\0';
    char *file = slash + 1;
    char *ext = strrchr(file, '.');
    if (ext) *ext = '\0';

    /* Parse optional leading track number ("01 - " or "01. ") */
    char *song = file;
    if (isdigit((unsigned char)song[0]) && isdigit((unsigned char)song[1])) {
        cur_tracknum = atoi(song);
        char *p = song + 2;
        while (*p == ' ' || *p == '-' || *p == '.' || *p == '_') p++;
        if (*p) song = p;
    }

    /* Extract folder hierarchy: .../Artist/Album or .../Artist */
    char *p1 = strrchr(tmp, '/');
    const char *dir1 = (p1 && *(p1 + 1)) ? (p1 + 1) : "";
    const char *dir2 = "";
    if (p1 && p1 > tmp) {
        *p1 = '\0';
        char *p2 = strrchr(tmp, '/');
        if (p2 && *(p2 + 1)) dir2 = p2 + 1;
    }

    char *dash = strstr(song, " - ");
    if (dash) {
        *dash = '\0';
        strncpy(cur_artist, song, sizeof(cur_artist) - 1);
        strncpy(cur_track, dash + 3, sizeof(cur_track) - 1);
        if (dir1[0] && strcmp(dir1, "sd_0") != 0 && strcasecmp(dir1, "Music") != 0)
            strncpy(cur_album, dir1, sizeof(cur_album) - 1);
    } else {
        strncpy(cur_track, song, sizeof(cur_track) - 1);
        if (dir2[0] && strcmp(dir2, "sd_0") != 0 && strcasecmp(dir2, "Music") != 0) {
            strncpy(cur_artist, dir2, sizeof(cur_artist) - 1);
            if (dir1[0]) strncpy(cur_album, dir1, sizeof(cur_album) - 1);
        } else if (dir1[0] && strcmp(dir1, "sd_0") != 0 && strcasecmp(dir1, "Music") != 0) {
            strncpy(cur_artist, dir1, sizeof(cur_artist) - 1);
        } else {
            strncpy(cur_artist, "Unknown Artist", sizeof(cur_artist) - 1);
        }
    }

    char np[256];
    snprintf(np, sizeof(np), "%s - %s", cur_artist, cur_track);
    FILE *f = fopen("/dev/shm/m5_now_playing", "w");
    if (f) {
        fprintf(f, "%s\n", np);
        fclose(f);
    }
}

FILE *fopen(const char *pathname, const char *mode)
{
    static FILE *(*real_fopen)(const char *, const char *) = NULL;
    if (!real_fopen) real_fopen = dlsym(RTLD_NEXT, "fopen");
    check_track_path(pathname);
    return real_fopen ? real_fopen(pathname, mode) : NULL;
}

FILE *fopen64(const char *pathname, const char *mode)
{
    static FILE *(*real_fopen64)(const char *, const char *) = NULL;
    if (!real_fopen64) real_fopen64 = dlsym(RTLD_NEXT, "fopen64");
    check_track_path(pathname);
    return real_fopen64 ? real_fopen64(pathname, mode) : NULL;
}

int open(const char *pathname, int flags, ...)
{
    static int (*real_open)(const char *, int, ...) = NULL;
    if (!real_open) real_open = dlsym(RTLD_NEXT, "open");
    check_track_path(pathname);
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        int mode = va_arg(ap, int);
        va_end(ap);
        return real_open(pathname, flags, mode);
    }
    return real_open(pathname, flags);
}

int open64(const char *pathname, int flags, ...)
{
    static int (*real_open64)(const char *, int, ...) = NULL;
    if (!real_open64) real_open64 = dlsym(RTLD_NEXT, "open64");
    check_track_path(pathname);
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        int mode = va_arg(ap, int);
        va_end(ap);
        return real_open64(pathname, flags, mode);
    }
    return real_open64(pathname, flags);
}

static void tap_pcm(const void *buf, unsigned long frames)
{
    if (!buf || frames == 0) return;
    cur_frames_played += frames;
    if (!shm_audio) {
        int fd = open("/dev/shm/m5_audio_pcm", O_CREAT | O_RDWR, 0666);
        if (fd >= 0) {
            ftruncate(fd, sizeof(ShmAudio));
            shm_audio = mmap(NULL, sizeof(ShmAudio), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            close(fd);
            if (shm_audio == MAP_FAILED) shm_audio = NULL;
        }
    }
    if (shm_audio) {
        unsigned long n = frames > 256 ? 256 : frames;
        memcpy(shm_audio->samples, buf, n * 2 * sizeof(int16_t));
        shm_audio->seq++;
    }
}

long snd_pcm_writei(void *pcm, const void *buffer, unsigned long size)
{
    static long (*real_writei)(void *, const void *, unsigned long) = NULL;
    if (!real_writei) real_writei = dlsym(RTLD_NEXT, "snd_pcm_writei");
    tap_pcm(buffer, size);
    return real_writei ? real_writei(pcm, buffer, size) : -1;
}

long snd_pcm_mmap_writei(void *pcm, const void *buffer, unsigned long size)
{
    static long (*real_mmap_writei)(void *, const void *, unsigned long) = NULL;
    if (!real_mmap_writei) real_mmap_writei = dlsym(RTLD_NEXT, "snd_pcm_mmap_writei");
    tap_pcm(buffer, size);
    return real_mmap_writei ? real_mmap_writei(pcm, buffer, size) : -1;
}

static void open_custom_launcher(void)
{
    flush_scrobble();
    pid_t parent = getpid();
    pid_t pid = fork();
    if (pid == 0) {
        kill(parent, SIGSTOP);
        usleep(50000);

        pid_t app = fork();
        if (app == 0) {
            execl("/data/m5_apps/m5_launcher", "m5_launcher", (char *)NULL);
            _exit(127);
        } else if (app > 0) {
            waitpid(app, NULL, 0);
        }

        kill(parent, SIGCONT);
        _exit(0);
    } else if (pid > 0) {
        waitpid(pid, NULL, 0);
    }
}

__attribute__((constructor))
static void install_m5_launcher_hook(void)
{
    atexit(flush_scrobble);
    uintptr_t page = HOOK_ADDR & ~0xFFFUL;
    if (mprotect((void *)page, 0x2000, PROT_READ | PROT_WRITE | PROT_EXEC) != 0)
        return;

    uint32_t target = (uint32_t)(uintptr_t)&open_custom_launcher;
    uint16_t hi = (uint16_t)(target >> 16);
    uint16_t lo = (uint16_t)(target & 0xFFFFU);

    volatile uint32_t *p = (volatile uint32_t *)HOOK_ADDR;
    p[0] = 0x3C190000U | hi;
    p[1] = 0x37390000U | lo;
    p[2] = 0x0320F809U;
    p[3] = 0x00000000U;
    p[4] = 0x1000FFB2U;
    p[5] = 0x00000000U;

    cacheflush((void *)HOOK_ADDR, 32, ICACHE);
}
