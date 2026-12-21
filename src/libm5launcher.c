#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/cachectl.h>

#define HOOK_ADDR 0x510d80UL

typedef struct {
    uint32_t seq;
    int16_t samples[256 * 2];
} ShmAudio;

static ShmAudio *shm_audio = NULL;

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

    char tmp[512];
    strncpy(tmp, path, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';

    char *slash = strrchr(tmp, '/');
    if (!slash) return;
    *slash = '\0';
    char *file = slash + 1;
    char *ext = strrchr(file, '.');
    if (ext) *ext = '\0';

    /* Strip leading track number like "01 - " or "01. " */
    char *song = file;
    if (isdigit((unsigned char)song[0]) && isdigit((unsigned char)song[1])) {
        char *p = song + 2;
        while (*p == ' ' || *p == '-' || *p == '.' || *p == '_') p++;
        if (*p) song = p;
    }

    char out[256];
    /* If filename already contains " - ", use it directly; otherwise prepend parent folder (Artist/Album) */
    if (strstr(song, " - ")) {
        snprintf(out, sizeof(out), "%s", song);
    } else {
        char *parent = strrchr(tmp, '/');
        const char *artist = (parent && *(parent + 1)) ? (parent + 1) : "UNKNOWN";
        if (strcmp(artist, "sd_0") == 0 || strcasecmp(artist, "Music") == 0)
            snprintf(out, sizeof(out), "%s", song);
        else
            snprintf(out, sizeof(out), "%s - %s", artist, song);
    }

    FILE *f = fopen("/dev/shm/m5_now_playing", "w");
    if (f) {
        fprintf(f, "%s\n", out);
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
