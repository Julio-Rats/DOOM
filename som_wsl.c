// Liga o servidor de som original (sndserv) ao PulseAudio, sem alterar o codigo
// dele. O jogar.sh carrega esta biblioteca no sndserver com LD_PRELOAD.
//
// O sndserver escreve em /dev/dsp, que nao existe mais. Aqui o /dev/dsp vira um
// pipe para o pacat, que funciona no WSL e no Ubuntu (PulseAudio ou PipeWire).
// No WSL, se DOOM_SOM_WIN aponta para o som_win.cs, o som vai direto para o
// Windows, sem os ~120 ms de atraso do audio do WSL. Se ele falhar, volta ao pacat.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <time.h>
#include <unistd.h>

// o jogo manda volumes de 0 a 15, e o sndserver espera de 0 a 127
#define GAIN 8

static int dsp = -1;
static int windows;    // a saida e o som_win.cs?
static int ready = -1; // por onde o som_win.cs avisa que esta pronto
static long long opened;

// roda antes do sndserver. Tirar o LD_PRELOAD evita que o pacat, de 64 bits,
// tente carregar isto e reclame no terminal
__attribute__((constructor)) static void init(void)
{
    unsetenv("LD_PRELOAD");
}

static long long now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000000000LL + t.tv_nsec;
}

// abre o programa que toca o som, com a entrada padrao ligada a um pipe
static int start(int on_windows)
{
    int fds[2], back[2];
    char *cs = getenv("DOOM_SOM_WIN");
    char command[1024];

    if (pipe(fds) || (on_windows && pipe(back)))
        return -1;
    opened = now();
    if (on_windows)
        snprintf(command, sizeof(command), "Add-Type -Path '%s'; [DoomSom]::Run(%s)",
                 cs, getenv("DOOM_SOM_DEBUG") ? "$true" : "$false");
    if (fork() == 0)
    {
        dup2(fds[0], 0);
        close(fds[0]);
        close(fds[1]);
        if (on_windows)
        {
            dup2(back[1], 1);
            close(back[0]);
            close(back[1]);
            execlp("powershell.exe", "powershell.exe", "-NoProfile", "-NonInteractive",
                   "-Command", command, (char *)NULL);
        }
        else
            execlp("pacat", "pacat", "--playback", "--raw", "--format=s16le",
                   "--rate=11025", "--channels=2", "--latency-msec=25", // fila curta: o tiro sai junto com o clarao
                   "--client-name=DOOM", "--stream-name=DOOM", (char *)NULL);
        _exit(1);
    }
    close(fds[0]);
    if (on_windows)
    {
        close(back[1]);
        ready = back[0];
        fcntl(ready, F_SETFL, O_NONBLOCK);
    }
    windows = on_windows;
    return fds[1];
}

static int open_dsp(void)
{
    char *cs = getenv("DOOM_SOM_WIN");

    signal(SIGPIPE, SIG_IGN);
    return dsp = start(cs && *cs);
}

// o som_win.cs falhou: passa a usar o pacat no mesmo descritor
static void fall_back(void)
{
    int fd;

    if (ready >= 0)
        close(ready);
    ready = -1;
    fd = start(0);

    if (fd >= 0)
    {
        dup2(fd, dsp);
        close(fd);
    }
}

int open(const char *path, int flags, ...)
{
    static int (*real)(const char *, int, ...);
    va_list args;
    int mode = 0;

    if (!strcmp(path, "/dev/dsp"))
        return open_dsp();
    if (!real)
        real = (int (*)(const char *, int, ...))dlsym(RTLD_NEXT, "open");
    if (flags & O_CREAT)
    {
        va_start(args, flags);
        mode = va_arg(args, int);
        va_end(args);
    }
    return real(path, flags, mode);
}

int ioctl(int fd, unsigned long request, ...)
{
    static int (*real)(int, unsigned long, ...);
    va_list args;
    void *arg;

    va_start(args, request);
    arg = va_arg(args, void *);
    va_end(args);
    if (fd == dsp && request != FIONREAD)
    {
        // o formato ja foi definido no pacat
        if (request == SNDCTL_DSP_GETFMTS)
            *(int *)arg = AFMT_S16_LE;
        return 0;
    }
    if (!real)
        real = (int (*)(int, unsigned long, ...))dlsym(RTLD_NEXT, "ioctl");
    return real(fd, request, arg);
}

ssize_t write(int fd, const void *data, size_t size)
{
    static ssize_t (*real)(int, const void *, size_t);
    static short out[4096];
    const short *in = data;
    size_t i;
    int waiting, sample, tries;

    if (!real)
        real = (ssize_t (*)(int, const void *, size_t))dlsym(RTLD_NEXT, "write");
    if (fd != dsp || size > sizeof(out))
        return real(fd, data, size);

    for (i = 0; i < size / 2; i++)
    {
        sample = in[i] * GAIN;
        if (sample > 32767)
            sample = 32767;
        if (sample < -32768)
            sample = -32768;
        out[i] = sample;
    }
    if (windows)
    {
        // manda no ritmo do relogio, no maximo 20 ms adiantado: o som_win.cs
        // toca assim que recebe
        static long long due;
        long long t = now();
        char ok[16];
        int n;

        if (!due || t - due > 200000000LL)
            due = t;
        if (due - t > 20000000LL)
            usleep((due - t - 20000000LL) / 1000);
        due += size / 4 * 1000000000LL / 11025;

        if (ready >= 0) // ainda abrindo
        {
            n = read(ready, ok, sizeof(ok));
            if (n < 0 && t - opened < 10000000000LL)
                return size; // descarta o bloco enquanto espera o "ok"
            if (n <= 0)
                fall_back(); // fechou ou nao respondeu em 10 s
            else
            {
                close(ready);
                ready = -1;
            }
        }
        if (windows)
        {
            if (real(fd, out, size) == (ssize_t)size)
                return size;
            fall_back(); // o som_win.cs fechou
        }
    }
    // so manda mais quando o pacat ja leu tudo, para o som nao atrasar. Se o
    // PulseAudio travar, o pacat nao le mais: descarta o bloco depois de 200 ms
    for (tries = 0; !ioctl(fd, FIONREAD, &waiting) && waiting > 0; tries++)
    {
        if (tries == 100)
            return size;
        usleep(2000);
    }
    // se o pacat fechar, segue sem som no mesmo ritmo
    if (real(fd, out, size) < 0)
        usleep(size / 4 * 1000000LL / 11025);
    return size;
}
