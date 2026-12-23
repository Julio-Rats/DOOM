// Julio-Rats: suporte a DeHackEd (.deh), arquivo novo.
//
// O .deh e uma lista de mudancas nas tabelas do jogo, em texto:
//
//	Thing 27 (Arbiter)
//	Hit points = 5000
//
// E lido uma vez so, na abertura, e cada valor vai direto para a tabela original
// (mobjinfo, states, weaponinfo...). Na partida nao ha nada a mais para calcular.
//
// Memoria: o arquivo fica inteiro na zona, e os textos novos sao usados ali
// mesmo, sem copia. Se ele nao troca textos, e liberado. Sem .deh, nada e lido.
//
// So o formato classico, dos programas de DOS e do WhackEd. As extensoes de outros
// jogos (BEX, MBF21, DSDHacked) sao avisadas no terminal e puladas.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <errno.h>

#include "doomdef.h"
#include "doomstat.h"
#include "m_argv.h"
#include "m_cheat.h"
#include "m_misc.h"
#include "z_zone.h"
#include "w_wad.h"
#include "i_system.h"
#include "info.h"
#include "sounds.h"
#include "d_items.h"
#include "p_local.h"
#include "d_deh.h"

int deh_initialhealth = 100;
int deh_initialbullets = 50;
int deh_maxhealth = 200;
int deh_maxarmor = 200;
int deh_greenarmor = 1;
int deh_bluearmor = 2;
int deh_maxsoul = 200;
int deh_soulhealth = 100;
int deh_megahealth = 200;
int deh_godhealth = 100;
int deh_faarmor = 200;
int deh_faarmorclass = 2;
int deh_kfaarmor = 200;
int deh_kfaarmorclass = 2;
int deh_bfgcells = 40;
int deh_infight = 0;

//
// CAMPOS
// Cada bloco tem uma lista de nomes e onde o valor vai, a partir do item.
//
typedef enum
{
    dt_any,
    dt_state,
    dt_sprite,
    dt_sound,
    dt_ammo,
    dt_infight,
    dt_action,
    dt_cheat
} dehtype_t;

typedef struct
{
    char *name;
    int ofs;
    dehtype_t type;
} dehfield_t;

#define OFS(type, field) ((int)&((type *)0)->field)

static dehfield_t thingfields[] =
    {
        {"ID #", OFS(mobjinfo_t, doomednum)},
        {"Initial frame", OFS(mobjinfo_t, spawnstate), dt_state},
        {"Hit points", OFS(mobjinfo_t, spawnhealth)},
        {"First moving frame", OFS(mobjinfo_t, seestate), dt_state},
        {"Alert sound", OFS(mobjinfo_t, seesound), dt_sound},
        {"Reaction time", OFS(mobjinfo_t, reactiontime)},
        {"Attack sound", OFS(mobjinfo_t, attacksound), dt_sound},
        {"Injury frame", OFS(mobjinfo_t, painstate), dt_state},
        {"Pain chance", OFS(mobjinfo_t, painchance)},
        {"Pain sound", OFS(mobjinfo_t, painsound), dt_sound},
        {"Close attack frame", OFS(mobjinfo_t, meleestate), dt_state},
        {"Far attack frame", OFS(mobjinfo_t, missilestate), dt_state},
        {"Death frame", OFS(mobjinfo_t, deathstate), dt_state},
        {"Exploding frame", OFS(mobjinfo_t, xdeathstate), dt_state},
        {"Death sound", OFS(mobjinfo_t, deathsound), dt_sound},
        {"Speed", OFS(mobjinfo_t, speed)},
        {"Width", OFS(mobjinfo_t, radius)},
        {"Height", OFS(mobjinfo_t, height)},
        {"Mass", OFS(mobjinfo_t, mass)},
        {"Missile damage", OFS(mobjinfo_t, damage)},
        {"Action sound", OFS(mobjinfo_t, activesound), dt_sound},
        {"Bits", OFS(mobjinfo_t, flags)},
        {"Respawn frame", OFS(mobjinfo_t, raisestate), dt_state},
        {NULL}};

static dehfield_t framefields[] =
    {
        {"Sprite number", OFS(state_t, sprite), dt_sprite},
        {"Sprite subnumber", OFS(state_t, frame)},
        {"Duration", OFS(state_t, tics)},
        {"Next frame", OFS(state_t, nextstate), dt_state},
        {"Unknown 1", OFS(state_t, misc1)},
        {"Unknown 2", OFS(state_t, misc2)},
        {NULL}};

static dehfield_t pointerfields[] =
    {
        {"Codep Frame", OFS(state_t, action), dt_action},
        {NULL}};

static dehfield_t soundfields[] =
    {
        {"Zero/One", OFS(sfxinfo_t, singularity)},
        {"Value", OFS(sfxinfo_t, priority)},
        {"Zero 2", OFS(sfxinfo_t, pitch)},
        {"Zero 3", OFS(sfxinfo_t, volume)},
        {NULL}};

static dehfield_t ammofields[] =
    {
        {"Max ammo", 0},
        {"Per ammo", 1},
        {NULL}};

// O DeHackEd chama de "Deselect" o quadro de subir a arma, e vice-versa
static dehfield_t weaponfields[] =
    {
        {"Ammo type", OFS(weaponinfo_t, ammo), dt_ammo},
        {"Deselect frame", OFS(weaponinfo_t, upstate), dt_state},
        {"Select frame", OFS(weaponinfo_t, downstate), dt_state},
        {"Bobbing frame", OFS(weaponinfo_t, readystate), dt_state},
        {"Shooting frame", OFS(weaponinfo_t, atkstate), dt_state},
        {"Firing frame", OFS(weaponinfo_t, flashstate), dt_state},
        {NULL}};

// No Misc e no Cheat, o ofs e o endereco inteiro
static dehfield_t miscfields[] =
    {
        {"Initial Health", (int)&deh_initialhealth},
        {"Initial Bullets", (int)&deh_initialbullets},
        {"Max Health", (int)&deh_maxhealth},
        {"Max Armor", (int)&deh_maxarmor},
        {"Green Armor Class", (int)&deh_greenarmor},
        {"Blue Armor Class", (int)&deh_bluearmor},
        {"Max Soulsphere", (int)&deh_maxsoul},
        {"Soulsphere Health", (int)&deh_soulhealth},
        {"Megasphere Health", (int)&deh_megahealth},
        {"God Mode Health", (int)&deh_godhealth},
        {"IDFA Armor", (int)&deh_faarmor},
        {"IDFA Armor Class", (int)&deh_faarmorclass},
        {"IDKFA Armor", (int)&deh_kfaarmor},
        {"IDKFA Armor Class", (int)&deh_kfaarmorclass},
        {"BFG Cells/Shot", (int)&deh_bfgcells},
        {"Monsters Infight", (int)&deh_infight, dt_infight},
        {NULL}};

extern unsigned char cheat_mus_seq[], cheat_choppers_seq[], cheat_god_seq[];
extern unsigned char cheat_ammo_seq[], cheat_ammonokey_seq[], cheat_noclip_seq[];
extern unsigned char cheat_commercial_noclip_seq[], cheat_powerup_seq[7][10];
extern unsigned char cheat_clev_seq[], cheat_mypos_seq[], cheat_amap_seq[];

static dehfield_t cheatfields[] =
    {
        {"Change music", (int)cheat_mus_seq, dt_cheat},
        {"Chainsaw", (int)cheat_choppers_seq, dt_cheat},
        {"God mode", (int)cheat_god_seq, dt_cheat},
        {"Ammo & Keys", (int)cheat_ammo_seq, dt_cheat},
        {"Ammo", (int)cheat_ammonokey_seq, dt_cheat},
        {"No Clipping 1", (int)cheat_noclip_seq, dt_cheat},
        {"No Clipping 2", (int)cheat_commercial_noclip_seq, dt_cheat},
        {"Invincibility", (int)cheat_powerup_seq[0], dt_cheat},
        {"Berserk", (int)cheat_powerup_seq[1], dt_cheat},
        {"Invisibility", (int)cheat_powerup_seq[2], dt_cheat},
        {"Radiation Suit", (int)cheat_powerup_seq[3], dt_cheat},
        {"Auto-map", (int)cheat_powerup_seq[4], dt_cheat},
        {"Lite-Amp Goggles", (int)cheat_powerup_seq[5], dt_cheat},
        {"BEHOLD menu", (int)cheat_powerup_seq[6], dt_cheat},
        {"Level Warp", (int)cheat_clev_seq, dt_cheat},
        {"Map cheat", (int)cheat_amap_seq, dt_cheat},
        {"Player Position", (int)cheat_mypos_seq, dt_cheat},
        {NULL}};

//
// BLOCOS
// O item n fica em base + n * size. O Thing conta a partir de 1.
//
typedef struct
{
    char *name;
    dehfield_t *fields;
    byte *base;
    int size;
    int first;
    int count;
} dehblock_t;

static dehblock_t blocks[] =
    {
        {"Thing", thingfields, (byte *)mobjinfo, sizeof(mobjinfo_t), 1, NUMMOBJTYPES},
        {"Frame", framefields, (byte *)states, sizeof(state_t), 0, NUMSTATES},
        {"Pointer", pointerfields, (byte *)states, sizeof(state_t), 0, NUMSTATES},
        {"Sound", soundfields, (byte *)S_sfx, sizeof(sfxinfo_t), 0, NUMSFX},
        {"Ammo", ammofields, NULL, 0, 0, NUMAMMO},
        {"Weapon", weaponfields, (byte *)weaponinfo, sizeof(weaponinfo_t), 0, NUMWEAPONS},
        {"Misc", miscfields, NULL, 0, 0, 1},
        {"Cheat", cheatfields, NULL, 0, 0, 1},
        {NULL}};

//
// TEXTOS
//
#define TEXTHASH 64 // potencia de 2

typedef struct dehtext_s
{
    char *from;
    char *to;
    struct dehtext_s *next;
} dehtext_t;

int deh_numtexts;
static dehtext_t *texthash[TEXTHASH];

static char *dehname; // arquivo sendo lido, para os avisos
static int dehline;
static int dehchanges;
static actionf_t *oldactions; // o Pointer copia sempre a acao original

static int DEH_Hash(char *s)
{
    unsigned h = 0;

    while (*s)
        h = h * 31 + (byte)*s++;
    return (h ^ (h >> 8)) & (TEXTHASH - 1);
}

char *DEH_Lookup(char *s)
{
    dehtext_t *t;

    if (s)
        for (t = texthash[DEH_Hash(s)]; t; t = t->next)
            if (!strcmp(t->from, s))
                return t->to;
    return s;
}

// A letra do proximo % de um texto de printf, ou 0 no fim
static int DEH_NextArg(char **s)
{
    char *p = *s;
    int c = 0;

    while (*p && !c)
    {
        if (*p++ != '%')
            continue;
        if (*p != '%')
            p += strspn(p, "-+ #0123456789.hl");
        c = *p ? *p++ : '?';
        if (c == '%')
            c = 0;
    }
    *s = p;
    return c == 'd' ? 'i' : c;
}

char *DEH_Format(char *s)
{
    char *to = DEH_String(s);
    char *a = s;
    char *b = to;
    int c;

    if (to != s)
        while ((c = DEH_NextArg(&b)))
            if (c != DEH_NextArg(&a))
                return s;
    return to;
}

static void DEH_Warning(char *msg, char *what)
{
    printf("DEH: %s, linha %i: %s '%s'\n", dehname, dehline, msg, what);
}

static void DEH_ReplaceText(char *from, char *to)
{
    dehtext_t *t;
    int i;

    // nomes de sprite, som e musica: direto na tabela
    for (i = 0; i < NUMSPRITES; i++)
        if (!strcmp(sprnames[i], from))
        {
            if (strlen(to) != 4)
                DEH_Warning("sprite precisa de 4 letras", to);
            else
            {
                sprnames[i] = to;
                dehchanges++;
            }
            return;
        }

    for (i = 1; i < NUMSFX; i++)
        if (!strcmp(S_sfx[i].name, from))
        {
            if (strlen(to) > 6)
                DEH_Warning("nome de som longo demais", to);
            else
            {
                S_sfx[i].name = to;
                dehchanges++;
            }
            return;
        }

    for (i = 1; i < NUMMUSIC; i++)
        if (!strcmp(S_music[i].name, from))
        {
            if (strlen(to) > 6)
                DEH_Warning("nome de musica longo demais", to);
            else
            {
                S_music[i].name = to;
                dehchanges++;
            }
            return;
        }

    // o resto e procurado na hora de mostrar
    i = DEH_Hash(from);
    t = Z_Malloc(sizeof(*t), PU_STATIC, 0);
    t->from = from;
    t->to = to;
    t->next = texthash[i];
    texthash[i] = t;
    deh_numtexts++;
    dehchanges++;
}

//
// DEH_ParseText
// Depois da linha "Text 4 5" vem os dois textos, colados e sem terminador.
// Ela ja foi lida: os textos andam para tras, por cima do fim dela, e sobra
// lugar para os dois zeros. Devolve onde a leitura continua.
//
static char *DEH_ParseText(char *line, char *p, char *end)
{
    int fromlen, tolen;

    if (sscanf(line, "%*s %i %i", &fromlen, &tolen) != 2 ||
        fromlen <= 0 || tolen < 0 || fromlen > end - p || tolen > end - p - fromlen)
    {
        DEH_Warning("tamanho de texto invalido", line);
        return p;
    }

    memmove(p - 2, p, fromlen);
    memmove(p - 1 + fromlen, p + fromlen, tolen);
    p[fromlen - 2] = 0;
    p[fromlen - 1 + tolen] = 0;

    DEH_ReplaceText(p - 2, p + fromlen - 1);

    for (line = p - 2; line < p + fromlen + tolen; line++)
        if (*line == '\n')
            dehline++;

    return p + fromlen + tolen;
}

//
// DEH_SetCheat
// O codigo novo cabe no lugar do antigo, com os espacos dos numeros no fim
// (idclev01). O jogo guarda as letras embaralhadas.
//
static void DEH_SetCheat(byte *seq, char *value)
{
    int len, old, tail, i;
    byte c;

    for (old = 0; seq[old] != 1 && seq[old] != 0xff; old++)
        ;
    for (tail = old; seq[tail] != 0xff; tail++)
        ;
    tail = tail + 1 - old;

    for (len = 0; value[len] > ' ' && value[len] < 127; len++)
        ;
    if (!len || len > old)
    {
        DEH_Warning("codigo vazio ou maior que o original", value);
        return;
    }
    dehchanges++;

    for (i = 0; i < len; i++)
    {
        c = tolower(value[i]);
        seq[i] = SCRAMBLE(c);
    }
    memmove(seq + len, seq + old, tail);
}

static void DEH_SetField(dehblock_t *block, int num, char *name, char *text)
{
    static int limits[] = {0, NUMSTATES, NUMSPRITES, NUMSFX, NUMAMMO, 0, NUMSTATES};
    dehfield_t *f;
    byte *dest;
    char *end;
    int value;

    for (f = block->fields; f->name; f++)
        if (!strcasecmp(f->name, name))
            break;

    if (!f->name)
    {
        DEH_Warning("campo desconhecido", name);
        return;
    }

    dest = block->base + num * block->size + f->ofs;

    if (f->type == dt_cheat)
    {
        DEH_SetCheat(dest, text);
        return;
    }

    errno = 0;
    value = *text == '-' ? strtol(text, &end, 10) : strtoul(text, &end, 10);
    if (end == text || *end || errno)
    {
        DEH_Warning("valor invalido", text);
        return;
    }

    if (f->type == dt_infight)
        value = value == 221; // o byte da instrucao que o DeHackEd trocava
    else if (f->type == dt_ammo)
    {
        if (value != am_noammo && (value < 0 || value >= NUMAMMO))
        {
            DEH_Warning("municao inexistente", text);
            return;
        }
    }
    else if (limits[f->type] && (value < 0 || value >= limits[f->type]))
    {
        DEH_Warning("numero fora da tabela", text);
        return;
    }

    dehchanges++;
    if (f->type == dt_action)
        *(actionf_t *)dest = oldactions[value];
    else if (block->fields == ammofields)
        (f->ofs ? clipammo : maxammo)[num] = value;
    else
        *(int *)dest = value;
}

// O Pointer conta so os quadros com acao. Quase sempre o quadro vem escrito
// na linha: "Pointer 166 (Frame 309)"
static int DEH_PointerFrame(char *line, int num)
{
    char *p = strchr(line, '(');
    int i;

    if (p && sscanf(p, "(%*s %i)", &i) == 1)
        return i;

    for (i = 0; i < NUMSTATES; i++)
        if (oldactions[i].acv && !num--)
            return i;
    return -1;
}

static char *DEH_Trim(char *s)
{
    char *end;

    while (isspace((byte)*s))
        s++;
    end = s + strlen(s);
    while (end > s && isspace((byte)end[-1]))
        *--end = 0;
    return s;
}

//
// DEH_Parse
// O buffer tem um byte a mais que o arquivo, para o zero do fim.
//
static void DEH_Parse(char *name, char *buf, int len)
{
    dehblock_t *block = NULL;
    dehblock_t *b;
    char *p, *end, *line, *eq;
    char word[16];
    int num = 0;
    boolean header = false; // o cabecalho ja acabou?
    boolean keep = false;   // tem textos em uso no buffer?

    dehname = name;
    dehline = 0;
    dehchanges = 0;

    // tira os \r: os tamanhos do Text contam a quebra de linha como uma letra
    for (p = end = buf; p < buf + len; p++)
        if (*p != '\r')
            *end++ = *p;
    *end = 0;

    for (p = buf; p < end;)
    {
        line = p;
        while (p < end && *p != '\n')
            p++;
        *p = 0;
        if (p < end)
            p++;
        dehline++;

        line = DEH_Trim(line);
        if (!*line || *line == '#')
            continue;

        eq = strchr(line, '=');
        if (eq && memchr(line, '(', eq - line))
            eq = NULL; // faz parte do nome: "Thing 5 (a=b)"
        if (eq && !header)
        {
            // cabecalho: "Doom version = 19", "Patch format = 6"
            *eq++ = 0;
            num = atoi(eq);
            if (!strcasecmp(DEH_Trim(line), "Doom version") && (num < 16 || num > 21))
                DEH_Warning("feito para outra versao do DOOM, pode dar errado:", DEH_Trim(eq));
            continue;
        }
        if (eq)
        {
            if (block)
            {
                *eq++ = 0;
                DEH_SetField(block, num, DEH_Trim(line), DEH_Trim(eq));
            }
            continue;
        }

        if (!strncasecmp(line, "Patch File", 10))
            continue;

        // comeco de bloco
        block = NULL;
        if (sscanf(line, "%15s %i", word, &num) == 2)
        {
            if (!strcasecmp(word, "Text"))
            {
                header = true;
                if (p - 1 - line < 7)
                    DEH_Warning("linha invalida", line);
                else
                {
                    p = DEH_ParseText(line, p, end);
                    keep = true;
                }
                continue;
            }

            for (b = blocks; b->name; b++)
                if (!strcasecmp(b->name, word))
                    break;

            if (b->name)
            {
                header = true;
                if (b->fields == pointerfields)
                    num = DEH_PointerFrame(line, num);
                num -= b->first;
                if (num < 0 || num >= b->count)
                    DEH_Warning("numero fora da tabela", line);
                else
                    block = b;
                continue;
            }
        }

        if (header || *line == '[')
        {
            // os campos dele sao pulados ate o proximo bloco
            header = true;
            DEH_Warning("nao suportado", line);
        }
    }

    printf("DEH: %s: %i mudancas\n", name, dehchanges);

    if (!keep)
        Z_Free(buf);
}

static void DEH_LoadFile(char *name)
{
    FILE *f = fopen(name, "rb");
    char *buf;
    int len;

    if (!f)
        I_Error("Couldn't read file %s", name);
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    rewind(f);
    if (len < 0)
        I_Error("Couldn't read file %s", name);
    buf = Z_Malloc(len + 1, PU_STATIC, 0);
    if (fread(buf, 1, len, f) != len)
        I_Error("Couldn't read file %s", name);
    fclose(f);
    DEH_Parse(name, buf, len);
}

//
// DEH_Init
// Com -deh valem so os arquivos dele. Sem, vale o DEHACKED que vier nos WADs.
//
void DEH_Init(void)
{
    char *buf;
    int p, i, len;

    p = M_CheckParm("-deh");
    if (!p && W_CheckNumForName("DEHACKED") < 0)
        return;

    oldactions = Z_Malloc(NUMSTATES * sizeof(*oldactions), PU_STATIC, 0);
    for (i = 0; i < NUMSTATES; i++)
        oldactions[i] = states[i].action;

    if (p)
    {
        for (; p < myargc; p++) // o -deh pode se repetir
            if (!strcasecmp(myargv[p], "-deh"))
                while (p + 1 < myargc && myargv[p + 1][0] != '-')
                    DEH_LoadFile(myargv[++p]);
    }
    else
        for (i = 0; i < numlumps; i++)
            if (!strncasecmp(lumpinfo[i].name, "DEHACKED", 8))
            {
                len = W_LumpLength(i);
                buf = Z_Malloc(len + 1, PU_STATIC, 0);
                W_ReadLump(i, buf);
                DEH_Parse("DEHACKED", buf, len);
            }

    Z_Free(oldactions);
}
