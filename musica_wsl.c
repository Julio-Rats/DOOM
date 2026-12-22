// Servidor de musica do DOOM, aberto pelo jogo (i_sound.c) como o sndserver.
//
// Recebe a musica do WAD (MUS, do jogo, ou MIDI, de mods) pela entrada padrao,
// gera o som com a biblioteca do fluidsynth e manda para o pacat. O tempo e contado
// em amostras de audio, entao cada nota sai no ponto exato. Comandos:
//   m<tamanho><dados>  carrega uma musica      p<0 ou 1>  toca (1 repete)
//   s  para    z  pausa    r  continua         v<0 a 15>  volume    q  sai
#define _GNU_SOURCE
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// funcoes da libfluidsynth, declaradas aqui para nao exigir o pacote -dev
void *new_fluid_settings(void);
void *new_fluid_synth(void *settings);
int fluid_synth_sfload(void *synth, const char *file, int reset);
int fluid_synth_noteon(void *synth, int chan, int key, int vel);
int fluid_synth_noteoff(void *synth, int chan, int key);
int fluid_synth_cc(void *synth, int chan, int control, int value);
int fluid_synth_pitch_bend(void *synth, int chan, int value);
int fluid_synth_program_change(void *synth, int chan, int program);
int fluid_synth_channel_pressure(void *synth, int chan, int value);
int fluid_synth_system_reset(void *synth);
void fluid_synth_set_gain(void *synth, float gain);
int fluid_synth_write_float(void *synth, int len, void *left, int loff, int lincr,
                            void *right, int roff, int rincr);

#define TICK 315     // amostras por tique: 44100 Hz / 140 tiques
#define MAXGAIN 0.7  // ganho com o volume no maximo
#define KNEE 0.8f    // acima disto, os picos sao arredondados (ver limit)

static void *synth;
static int out; // pipe para o pacat
static unsigned char *song;
static int size, start; // tamanho e inicio das notas
static int pos, playing, paused, repeat;
static long long left;   // amostras ate o proximo evento
static long long length; // tempo tocado desde o inicio
static int velocity[16];

// MIDI: varias trilhas ao mesmo tempo, cada uma com a sua posicao
#define MAXTRACKS 256
static struct track
{
    int start, end, pos; // no arquivo
    int status;          // ultimo comando, que pode vir omitido
    long long next;      // tique do proximo evento; -1 no fim
} tracks[MAXTRACKS];
static int midi, ntracks;
static int division;      // tiques por batida
static int tempo;         // microssegundos por batida
static long long now;     // tique atual
static long long leftover; // resto da conversao de tiques em amostras

static void silence(void)
{
    int c;
    for (c = 0; c < 16; c++)
        fluid_synth_cc(synth, c, 120, 0);
}

static void midi_rewind(void);

static void rewind_song(void)
{
    int c;

    silence();
    length = 0;
    if (midi)
    {
        midi_rewind();
        return;
    }
    for (c = 0; c < 16; c++)
    {
        fluid_synth_cc(synth, c, 121, 0);
        fluid_synth_cc(synth, c, 7, 127);
        fluid_synth_pitch_bend(synth, c, 8192);
        velocity[c] = 127;
    }
    pos = start;
}

static int track_byte(struct track *t)
{
    return t->pos < t->end ? song[t->pos++] : 0;
}

// numero de tamanho variavel, de 1 a 4 bytes
static int track_number(struct track *t)
{
    int i, b, n = 0;

    for (i = 0; i < 4; i++)
    {
        b = track_byte(t);
        n = n * 128 + (b & 127);
        if (!(b & 128))
            break;
    }
    return n;
}

static void track_wait(struct track *t)
{
    if (t->pos >= t->end)
        t->next = -1;
    else
        t->next += track_number(t);
}

static void midi_rewind(void)
{
    int i;

    fluid_synth_system_reset(synth);
    tempo = 500000;
    now = leftover = 0;
    for (i = 0; i < ntracks; i++)
    {
        tracks[i].pos = tracks[i].start;
        tracks[i].status = 0;
        tracks[i].next = 0;
        track_wait(&tracks[i]);
    }
}

static unsigned big32(int p)
{
    return (unsigned)song[p] << 24 | song[p + 1] << 16 | song[p + 2] << 8 | song[p + 3];
}

// acha as trilhas no arquivo; devolve 0 se nao da para tocar
static int midi_load(void)
{
    unsigned len;
    int p = 8;

    ntracks = 0;
    division = song[12] << 8 | song[13];
    len = big32(4);
    if (!division || division & 0x8000 || len < 6 || len > size - 8)
        return 0;
    for (p += len; p + 8 <= size && ntracks < MAXTRACKS; p += len)
    {
        len = big32(p + 4);
        p += 8;
        if (len > size - p)
            len = size - p;
        if (memcmp(song + p - 8, "MTrk", 4))
            continue;
        tracks[ntracks].start = p;
        tracks[ntracks++].end = p + len;
    }
    return ntracks > 0;
}

static void midi_event(struct track *t)
{
    int event, c, a, b, len;

    event = track_byte(t);
    if (event < 128)
    {
        // sem comando: repete o anterior, e este byte ja e o dado
        t->pos--;
        event = t->status;
        if (!event)
        {
            t->pos = t->end;
            return;
        }
    }
    else if (event < 0xf0)
        t->status = event;

    c = event & 15;
    switch (event >> 4)
    {
    case 8:
        a = track_byte(t) & 127;
        track_byte(t);
        fluid_synth_noteoff(synth, c, a);
        break;
    case 9:
        a = track_byte(t) & 127;
        b = track_byte(t) & 127;
        if (b)
            fluid_synth_noteon(synth, c, a, b);
        else
            fluid_synth_noteoff(synth, c, a);
        break;
    case 10:
        track_byte(t);
        track_byte(t);
        break;
    case 11:
        a = track_byte(t) & 127;
        b = track_byte(t) & 127;
        fluid_synth_cc(synth, c, a, b);
        break;
    case 12:
        fluid_synth_program_change(synth, c, track_byte(t) & 127);
        break;
    case 13:
        fluid_synth_channel_pressure(synth, c, track_byte(t) & 127);
        break;
    case 14:
        a = track_byte(t) & 127;
        b = track_byte(t) & 127;
        fluid_synth_pitch_bend(synth, c, b * 128 + a);
        break;
    case 15:
        a = event == 0xff ? track_byte(t) : 0;
        len = track_number(t);
        if (len > t->end - t->pos)
            len = t->end - t->pos;
        if (a == 0x51 && len == 3)
            tempo = song[t->pos] << 16 | song[t->pos + 1] << 8 | song[t->pos + 2];
        t->pos = a == 0x2f ? t->end : t->pos + len;
        break;
    }
}

// o mesmo que o step, para MIDI
static void midi_step(void)
{
    struct track *t;
    long long next = -1, samples;

    for (t = tracks; t < tracks + ntracks; t++)
    {
        while (t->next == now)
        {
            midi_event(t);
            track_wait(t);
        }
        if (t->next >= 0 && (next < 0 || t->next < next))
            next = t->next;
    }

    if (next < 0)
    {
        silence();
        if (repeat && length > 0)
        {
            length = 0;
            midi_rewind();
        }
        else
            playing = 0;
        return;
    }

    // guarda o resto da divisao, para o ritmo nao se desviar
    samples = (next - now) * tempo * 441 + leftover;
    left = samples / (division * 10000LL);
    leftover = samples % (division * 10000LL);
    length += left;
    now = next;
}

static int byte(void)
{
    return pos < size ? song[pos++] : -1;
}

// toca os eventos deste instante e conta o tempo ate os proximos
static void step(void)
{
    // controles do MUS e os equivalentes no MIDI (0 e 1 sao tratados a parte)
    static const int control[] = {0, 0, 1, 7, 10, 11, 91, 93, 64, 67};
    static const int system[] = {120, 123, 126, 127, 121};
    int event, c, a, b, delay = 0;

    do
    {
        event = byte();
        if (event < 0)
        {
            playing = 0;
            silence();
            return;
        }
        c = event & 15;
        c = c == 15 ? 9 : c >= 9 ? c + 1
                                 : c; // 15 e a bateria no MUS
        switch ((event >> 4) & 7)
        {
        case 0:
            fluid_synth_noteoff(synth, c, byte() & 127);
            break;
        case 1:
            a = byte();
            if (a & 128)
                velocity[c] = byte() & 127;
            fluid_synth_noteon(synth, c, a & 127, velocity[c]);
            break;
        case 2:
            fluid_synth_pitch_bend(synth, c, (byte() & 255) * 64);
            break;
        case 3:
            a = byte();
            if (a >= 10 && a <= 14)
                fluid_synth_cc(synth, c, system[a - 10], 0);
            break;
        case 4:
            a = byte();
            b = byte() & 127;
            if (a == 0)
                fluid_synth_program_change(synth, c, b);
            else if (a >= 2 && a <= 9)
                fluid_synth_cc(synth, c, control[a], b);
            break;
        case 6: // fim da musica
            if (repeat && length > 0)
                rewind_song();
            else
            {
                playing = 0;
                silence();
            }
            return;
        case 7:
            byte();
            break;
        }
    } while (!(event & 128));

    do
    {
        a = byte();
        if (a < 0)
            break;
        delay = (delay * 128 + (a & 127)) & 0xfffffff; // arquivo estragado: nao passa do int
    } while (a & 128);
    length += delay;
    left = (long long)delay * TICK;
}

static int get(void *data, int count)
{
    int n, done = 0;

    while (done < count)
    {
        n = read(0, (char *)data + done, count - done);
        if (n <= 0)
            return 0;
        done += n;
    }
    return 1;
}

// le um comando do jogo; devolve 0 para sair
static int command(void)
{
    char c, value;

    if (!get(&c, 1))
        return 0;
    switch (c)
    {
    case 'm':
        playing = 0;
        silence();
        free(song);
        song = NULL;
        if (!get(&size, sizeof(size)) || size < 0 || size > 1 << 20)
            return 0;
        if (size < 16)
        {
            // vazia: o jogo nao reconheceu o formato
            while (size-- > 0)
                if (!get(&c, 1))
                    return 0;
            break;
        }
        song = malloc(size);
        if (!song || !get(song, size))
            return 0;
        fluid_synth_system_reset(synth);
        start = song[6] | song[7] << 8;
        midi = !memcmp(song, "MThd", 4);
        if (midi && !midi_load())
        {
            free(song);
            song = NULL;
        }
        break;
    case 'p':
        if (!get(&value, 1))
            return 0;
        if (!song)
            break;
        repeat = value == '1';
        rewind_song();
        paused = 0;
        playing = 1;
        left = 0;
        break;
    case 's':
        playing = 0;
        silence();
        break;
    case 'z':
        paused = 1;
        silence();
        break;
    case 'r':
        paused = 0;
        break;
    case 'v':
        if (!get(&value, 1))
            return 0;
        if (value > 15)
            value = 15; // o jogo manda 127 antes do volume certo
        fluid_synth_set_gain(synth, value * MAXGAIN / 15);
        break;
    case 'q':
        return 0;
    }
    return 1;
}

// O fluidsynth testa aqui todos os drivers de audio dele e reclama no terminal
// (SDL3, GLib), mas o som sai pelo pacat: esconde so essas mensagens
static void *quiet_synth(void)
{
    int saved = dup(2), null = open("/dev/null", O_WRONLY | O_CLOEXEC);
    void *settings, *result = NULL;

    if (saved >= 0 && null >= 0)
        dup2(null, 2);
    settings = new_fluid_settings();
    if (settings)
        result = new_fluid_synth(settings);
    if (saved >= 0)
    {
        dup2(saved, 2);
        close(saved);
    }
    if (null >= 0)
        close(null);
    return result;
}

static int open_synth(void)
{
    char *font = getenv("DOOM_SF2");
    int fds[2];

    if (!(synth = quiet_synth()))
    {
        fprintf(stderr, "Sem musica: o fluidsynth nao abriu\n");
        return 0;
    }
    if (!font || fluid_synth_sfload(synth, font, 1) < 0)
    {
        fprintf(stderr, "Sem musica: nao abriu o soundfont [%s]\n", font ? font : "");
        return 0;
    }
    if (pipe(fds))
    {
        perror("Sem musica: pipe");
        return 0;
    }
    fluid_synth_set_gain(synth, 0);
    if (fork() == 0)
    {
        dup2(fds[0], 0);
        close(fds[0]);
        close(fds[1]);
        execlp("pacat", "pacat", "--playback", "--raw", "--format=s16le",
               "--rate=44100", "--channels=2", "--latency-msec=80",
               "--client-name=DOOM", "--stream-name=Musica", (char *)NULL);
        _exit(1);
    }
    close(fds[0]);
    out = fds[1];
    fcntl(out, F_SETPIPE_SZ, 4096); // fila curta, para o volume reagir logo
    return 1;
}

// Com este ganho, os picos de algumas musicas passam do limite. Cortados, eles
// chiam: aqui a subida fica cada vez mais suave e nunca chega a 1.
static short limit(float v)
{
    float a = v < 0 ? -v : v;

    if (a > KNEE)
        a = KNEE + (1 - KNEE) * (a - KNEE) / (a - KNEE + 1 - KNEE);
    return (v < 0 ? -a : a) * 32767;
}

int main(void)
{
    struct pollfd in = {0, POLLIN, 0};
    float mix[TICK * 2];
    short sound[TICK * 2];
    int fd, n, i;

    for (fd = 3; fd < 16; fd++)
        close(fd);
    signal(SIGPIPE, SIG_IGN);
    if (!open_synth())
        return 1;

    for (;;)
    {
        while (poll(&in, 1, 0) > 0)
            if (!command())
                return 0;

        n = TICK;
        if (playing && !paused)
        {
            while (playing && left == 0)
                midi ? midi_step() : step();
            if (playing)
            {
                if (left < n)
                    n = left;
                left -= n;
            }
        }
        fluid_synth_write_float(synth, n, mix, 0, 2, mix, 1, 2);
        for (i = 0; i < n * 2; i++)
            sound[i] = limit(mix[i]);
        // o pipe cheio segura o programa no ritmo do audio
        if (write(out, sound, n * 4) != n * 4)
        {
            fprintf(stderr, "Sem musica: o pacat fechou\n");
            return 1;
        }
    }
}
