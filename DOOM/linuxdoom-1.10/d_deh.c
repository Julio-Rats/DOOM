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
// Le o formato classico, dos programas de DOS e do WhackEd, e o BEX do Boom:
// [STRINGS], [CODEPTR], [PARS], Bits com nomes e INCLUDE. Os nomes do BEX viram
// ponteiros e numeros aqui, na leitura. O que e do MBF, MBF21 e DSDHacked e avisado
// no terminal e pulado.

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
#include "dstrings.h"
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
    dt_cheat,
    dt_bits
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
        {"Bits", OFS(mobjinfo_t, flags), dt_bits},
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

extern cheatseq_t cheat_mus, cheat_choppers, cheat_god, cheat_ammo, cheat_ammonokey;
extern cheatseq_t cheat_noclip, cheat_commercial_noclip, cheat_powerup[7];
extern cheatseq_t cheat_clev, cheat_mypos, cheat_amap;

static dehfield_t cheatfields[] =
    {
        {"Change music", (int)&cheat_mus, dt_cheat},
        {"Chainsaw", (int)&cheat_choppers, dt_cheat},
        {"God mode", (int)&cheat_god, dt_cheat},
        {"Ammo & Keys", (int)&cheat_ammo, dt_cheat},
        {"Ammo", (int)&cheat_ammonokey, dt_cheat},
        {"No Clipping 1", (int)&cheat_noclip, dt_cheat},
        {"No Clipping 2", (int)&cheat_commercial_noclip, dt_cheat},
        {"Invincibility", (int)&cheat_powerup[0], dt_cheat},
        {"Berserk", (int)&cheat_powerup[1], dt_cheat},
        {"Invisibility", (int)&cheat_powerup[2], dt_cheat},
        {"Radiation Suit", (int)&cheat_powerup[3], dt_cheat},
        {"Auto-map", (int)&cheat_powerup[4], dt_cheat},
        {"Lite-Amp Goggles", (int)&cheat_powerup[5], dt_cheat},
        {"BEHOLD menu", (int)&cheat_powerup[6], dt_cheat},
        {"Level Warp", (int)&cheat_clev, dt_cheat},
        {"Map cheat", (int)&cheat_amap, dt_cheat},
        {"Player Position", (int)&cheat_mypos, dt_cheat},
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
// BEX
// Nomes no lugar de numeros e de textos. O valor de cada texto e o proprio original,
// entao o [STRINGS] usa a mesma troca do Text.
//
typedef struct
{
    char *name;
    unsigned value;
} dehflag_t;

static dehflag_t flagnames[] =
    {
        {"SPECIAL", MF_SPECIAL},
        {"SOLID", MF_SOLID},
        {"SHOOTABLE", MF_SHOOTABLE},
        {"NOSECTOR", MF_NOSECTOR},
        {"NOBLOCKMAP", MF_NOBLOCKMAP},
        {"AMBUSH", MF_AMBUSH},
        {"JUSTHIT", MF_JUSTHIT},
        {"JUSTATTACKED", MF_JUSTATTACKED},
        {"SPAWNCEILING", MF_SPAWNCEILING},
        {"NOGRAVITY", MF_NOGRAVITY},
        {"DROPOFF", MF_DROPOFF},
        {"PICKUP", MF_PICKUP},
        {"NOCLIP", MF_NOCLIP},
        {"SLIDE", MF_SLIDE},
        {"FLOAT", MF_FLOAT},
        {"TELEPORT", MF_TELEPORT},
        {"MISSILE", MF_MISSILE},
        {"DROPPED", MF_DROPPED},
        {"SHADOW", MF_SHADOW},
        {"NOBLOOD", MF_NOBLOOD},
        {"CORPSE", MF_CORPSE},
        {"INFLOAT", MF_INFLOAT},
        {"COUNTKILL", MF_COUNTKILL},
        {"COUNTITEM", MF_COUNTITEM},
        {"SKULLFLY", MF_SKULLFLY},
        {"NOTDMATCH", MF_NOTDMATCH},
        {"TRANSLATION", 0x04000000},
        {"TRANSLATION1", 0x04000000},
        {"TRANSLATION2", 0x08000000},
        {"UNUSED1", 0x08000000},
        {"UNUSED2", 0x10000000},
        {"UNUSED3", 0x20000000},
        {"UNUSED4", 0x40000000},
        {"TRANSLUCENT", 0x80000000}, // sem efeito aqui
        {NULL}};

#define ACTIONS \
    A(BFGSpray) A(BFGsound) A(BabyMetal) A(BossDeath) A(BrainAwake) A(BrainDie) \
    A(BrainExplode) A(BrainPain) A(BrainScream) A(BrainSpit) A(BruisAttack) \
    A(BspiAttack) A(CPosAttack) A(CPosRefire) A(Chase) A(CheckReload) \
    A(CloseShotgun2) A(CyberAttack) A(Explode) A(FaceTarget) A(Fall) A(FatAttack1) \
    A(FatAttack2) A(FatAttack3) A(FatRaise) A(Fire) A(FireBFG) A(FireCGun) \
    A(FireCrackle) A(FireMissile) A(FirePistol) A(FirePlasma) A(FireShotgun) \
    A(FireShotgun2) A(GunFlash) A(HeadAttack) A(Hoof) A(KeenDie) A(Light0) \
    A(Light1) A(Light2) A(LoadShotgun2) A(Look) A(Lower) A(Metal) A(OpenShotgun2) \
    A(Pain) A(PainAttack) A(PainDie) A(PlayerScream) A(PosAttack) A(Punch) A(Raise) \
    A(ReFire) A(SPosAttack) A(SargAttack) A(Saw) A(Scream) A(SkelFist) \
    A(SkelMissile) A(SkelWhoosh) A(SkullAttack) A(SpawnFly) A(SpawnSound) \
    A(SpidRefire) A(StartFire) A(Tracer) A(TroopAttack) A(VileAttack) A(VileChase) \
    A(VileStart) A(VileTarget) A(WeaponReady) A(XScream)

#define A(name) void A_##name();
ACTIONS
#undef A

typedef struct
{
    char *name;
    actionf_t action;
} dehaction_t;

#define A(name) {#name, {(actionf_v)A_##name}},
static dehaction_t actionnames[] =
    {
        ACTIONS
        {"NULL"},
        {NULL}};
#undef A

typedef struct
{
    char *name;
    char *text;
} dehstring_t;

#define T(name) {#name, name}
static dehstring_t stringnames[] =
    {
        T(QUITMSG), T(QSAVESPOT), T(SAVEDEAD), T(QSPROMPT), T(QLPROMPT), T(NEWGAME),
        T(NIGHTMARE), T(SWSTRING), T(MSGOFF), T(MSGON), T(NETEND), T(ENDGAME), T(DOSY),
        T(DETAILHI), T(DETAILLO), T(GAMMALVL0), T(GAMMALVL1), T(GAMMALVL2),
        T(GAMMALVL3), T(GAMMALVL4), T(EMPTYSTRING), T(GOTARMOR), T(GOTMEGA),
        T(GOTHTHBONUS), T(GOTARMBONUS), T(GOTSTIM), T(GOTMEDINEED), T(GOTMEDIKIT),
        T(GOTSUPER), T(GOTBLUECARD), T(GOTYELWCARD), T(GOTREDCARD), T(GOTBLUESKUL),
        T(GOTYELWSKUL), T(GOTREDSKULL), T(GOTINVUL), T(GOTBERSERK), T(GOTINVIS),
        T(GOTSUIT), T(GOTMAP), T(GOTVISOR), T(GOTMSPHERE), T(GOTCLIP), T(GOTCLIPBOX),
        T(GOTROCKET), T(GOTROCKBOX), T(GOTCELL), T(GOTCELLBOX), T(GOTSHELLS),
        T(GOTSHELLBOX), T(GOTBACKPACK), T(GOTBFG9000), T(GOTCHAINGUN), T(GOTCHAINSAW),
        T(GOTLAUNCHER), T(GOTPLASMA), T(GOTSHOTGUN), T(GOTSHOTGUN2), T(PD_BLUEO),
        T(PD_REDO), T(PD_YELLOWO), T(PD_BLUEK), T(PD_REDK), T(PD_YELLOWK), T(GGSAVED),
        T(HUSTR_MSGU), T(HUSTR_E1M1), T(HUSTR_E1M2), T(HUSTR_E1M3), T(HUSTR_E1M4),
        T(HUSTR_E1M5), T(HUSTR_E1M6), T(HUSTR_E1M7), T(HUSTR_E1M8), T(HUSTR_E1M9),
        T(HUSTR_E2M1), T(HUSTR_E2M2), T(HUSTR_E2M3), T(HUSTR_E2M4), T(HUSTR_E2M5),
        T(HUSTR_E2M6), T(HUSTR_E2M7), T(HUSTR_E2M8), T(HUSTR_E2M9), T(HUSTR_E3M1),
        T(HUSTR_E3M2), T(HUSTR_E3M3), T(HUSTR_E3M4), T(HUSTR_E3M5), T(HUSTR_E3M6),
        T(HUSTR_E3M7), T(HUSTR_E3M8), T(HUSTR_E3M9), T(HUSTR_E4M1), T(HUSTR_E4M2),
        T(HUSTR_E4M3), T(HUSTR_E4M4), T(HUSTR_E4M5), T(HUSTR_E4M6), T(HUSTR_E4M7),
        T(HUSTR_E4M8), T(HUSTR_E4M9), T(HUSTR_1), T(HUSTR_2), T(HUSTR_3), T(HUSTR_4),
        T(HUSTR_5), T(HUSTR_6), T(HUSTR_7), T(HUSTR_8), T(HUSTR_9), T(HUSTR_10),
        T(HUSTR_11), T(HUSTR_12), T(HUSTR_13), T(HUSTR_14), T(HUSTR_15), T(HUSTR_16),
        T(HUSTR_17), T(HUSTR_18), T(HUSTR_19), T(HUSTR_20), T(HUSTR_21), T(HUSTR_22),
        T(HUSTR_23), T(HUSTR_24), T(HUSTR_25), T(HUSTR_26), T(HUSTR_27), T(HUSTR_28),
        T(HUSTR_29), T(HUSTR_30), T(HUSTR_31), T(HUSTR_32), T(PHUSTR_1), T(PHUSTR_2),
        T(PHUSTR_3), T(PHUSTR_4), T(PHUSTR_5), T(PHUSTR_6), T(PHUSTR_7), T(PHUSTR_8),
        T(PHUSTR_9), T(PHUSTR_10), T(PHUSTR_11), T(PHUSTR_12), T(PHUSTR_13),
        T(PHUSTR_14), T(PHUSTR_15), T(PHUSTR_16), T(PHUSTR_17), T(PHUSTR_18),
        T(PHUSTR_19), T(PHUSTR_20), T(PHUSTR_21), T(PHUSTR_22), T(PHUSTR_23),
        T(PHUSTR_24), T(PHUSTR_25), T(PHUSTR_26), T(PHUSTR_27), T(PHUSTR_28),
        T(PHUSTR_29), T(PHUSTR_30), T(PHUSTR_31), T(PHUSTR_32), T(THUSTR_1),
        T(THUSTR_2), T(THUSTR_3), T(THUSTR_4), T(THUSTR_5), T(THUSTR_6), T(THUSTR_7),
        T(THUSTR_8), T(THUSTR_9), T(THUSTR_10), T(THUSTR_11), T(THUSTR_12),
        T(THUSTR_13), T(THUSTR_14), T(THUSTR_15), T(THUSTR_16), T(THUSTR_17),
        T(THUSTR_18), T(THUSTR_19), T(THUSTR_20), T(THUSTR_21), T(THUSTR_22),
        T(THUSTR_23), T(THUSTR_24), T(THUSTR_25), T(THUSTR_26), T(THUSTR_27),
        T(THUSTR_28), T(THUSTR_29), T(THUSTR_30), T(THUSTR_31), T(THUSTR_32),
        T(HUSTR_TALKTOSELF1), T(HUSTR_TALKTOSELF2), T(HUSTR_TALKTOSELF3),
        T(HUSTR_TALKTOSELF4), T(HUSTR_TALKTOSELF5), T(HUSTR_PLRGREEN),
        T(HUSTR_PLRINDIGO), T(HUSTR_PLRBROWN), T(HUSTR_PLRRED), T(AMSTR_FOLLOWON),
        T(AMSTR_FOLLOWOFF), T(AMSTR_GRIDON), T(AMSTR_GRIDOFF), T(AMSTR_MARKEDSPOT),
        T(AMSTR_MARKSCLEARED), T(STSTR_MUS), T(STSTR_NOMUS), T(STSTR_DQDON),
        T(STSTR_DQDOFF), T(STSTR_KFAADDED), T(STSTR_FAADDED), T(STSTR_NCON),
        T(STSTR_NCOFF), T(STSTR_BEHOLD), T(STSTR_BEHOLDX), T(STSTR_CHOPPERS),
        T(STSTR_CLEV), T(E1TEXT), T(E2TEXT), T(E3TEXT), T(E4TEXT), T(C1TEXT),
        T(C2TEXT), T(C3TEXT), T(C4TEXT), T(C5TEXT), T(C6TEXT), T(P1TEXT), T(P2TEXT),
        T(P3TEXT), T(P4TEXT), T(P5TEXT), T(P6TEXT), T(T1TEXT), T(T2TEXT), T(T3TEXT),
        T(T4TEXT), T(T5TEXT), T(T6TEXT), T(CC_ZOMBIE), T(CC_SHOTGUN), T(CC_HEAVY),
        T(CC_IMP), T(CC_DEMON), T(CC_LOST), T(CC_CACO), T(CC_HELL), T(CC_BARON),
        T(CC_ARACH), T(CC_PAIN), T(CC_REVEN), T(CC_MANCU), T(CC_ARCH), T(CC_SPIDER),
        T(CC_CYBER), T(CC_HERO),
        // fundos dos textos entre as fases
        {"BGFLATE1", "FLOOR4_8"},
        {"BGFLATE2", "SFLR6_1"},
        {"BGFLATE3", "MFLR8_4"},
        {"BGFLATE4", "MFLR8_3"},
        {"BGFLAT06", "SLIME16"},
        {"BGFLAT11", "RROCK14"},
        {"BGFLAT20", "RROCK07"},
        {"BGFLAT30", "RROCK17"},
        {"BGFLAT15", "RROCK13"},
        {"BGFLAT31", "RROCK19"},
        {"BGCASTCALL", "BOSSBACK"},
        {NULL}};
#undef T

extern int pars[4][10];
extern int cpars[32];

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
static boolean dehlump;       // dentro de um WAD, o INCLUDE nao vale
static boolean including;     // lendo o arquivo de um INCLUDE
static boolean notext;        // INCLUDE NOTEXT: pula os blocos Text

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
    printf("DEH: %s, line %i: %s '%s'\n", dehname, dehline, msg, what);
}

static void DEH_AddText(char *from, char *to)
{
    int i = DEH_Hash(from);
    dehtext_t *t = Z_Malloc(sizeof(*t), PU_STATIC, 0);

    t->from = from;
    t->to = to;
    t->next = texthash[i];
    texthash[i] = t;
    deh_numtexts++;
    dehchanges++;
}

// Nomes de sprite, som e musica: a troca vai direto na tabela. A procura e sempre
// pelos nomes originais, para um mod poder trocar dois nomes entre si
typedef struct
{
    byte *base;
    int size;
    int first;
    int count;
    int minlen, maxlen;
    char **old;
} dehnames_t;

static dehnames_t nametables[] =
    {
        {(byte *)sprnames, sizeof(char *), 0, NUMSPRITES, 4, 4},
        {(byte *)&S_sfx[0].name, sizeof(sfxinfo_t), 1, NUMSFX, 1, 6},
        {(byte *)&S_music[0].name, sizeof(musicinfo_t), 1, NUMMUSIC, 1, 6},
        {NULL}};

static void DEH_ReplaceText(char *from, char *to)
{
    dehnames_t *n;
    int i, len;

    for (n = nametables; n->base; n++)
        for (i = n->first; i < n->count; i++)
            if (!strcmp(n->old[i], from))
            {
                len = strlen(to);
                if (len < n->minlen || len > n->maxlen)
                    DEH_Warning("bad length for a sprite, sound or music name", to);
                else
                {
                    *(char **)(n->base + i * n->size) = to;
                    dehchanges++;
                }
                return;
            }

    // o resto e procurado na hora de mostrar
    DEH_AddText(from, to);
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
        DEH_Warning("bad text length", line);
        return p;
    }

    memmove(p - 2, p, fromlen);
    memmove(p - 1 + fromlen, p + fromlen, tolen);
    p[fromlen - 2] = 0;
    p[fromlen - 1 + tolen] = 0;

    if (!notext)
        DEH_ReplaceText(p - 2, p + fromlen - 1);

    for (line = p - 2; line < p + fromlen + tolen; line++)
        if (*line == '\n')
            dehline++;

    return p + fromlen + tolen;
}

//
// DEH_SetCheat
// Os espacos dos numeros ficam no fim (idclev01). Um codigo maior que o original
// ganha um lugar novo. O jogo guarda as letras embaralhadas.
//
static void DEH_SetCheat(cheatseq_t *cheat, char *value)
{
    byte *old = cheat->sequence;
    byte *seq = old;
    int len, oldlen, tail, i;
    byte c;

    for (oldlen = 0; old[oldlen] != 1 && old[oldlen] != 0xff; oldlen++)
        ;
    for (tail = oldlen; old[tail] != 0xff; tail++)
        ;
    tail = tail + 1 - oldlen;

    for (len = 0; value[len] >= ' ' && value[len] < 127; len++)
        ;
    if (!len)
    {
        DEH_Warning("empty cheat", value);
        return;
    }
    dehchanges++;

    if (len > oldlen)
        seq = Z_Malloc(len + tail, PU_STATIC, 0);
    memmove(seq + len, old + oldlen, tail);
    for (i = 0; i < len; i++)
    {
        c = tolower(value[i]);
        seq[i] = SCRAMBLE(c);
    }
    cheat->sequence = seq;
}

// "SOLID+SHOOTABLE", no lugar do numero. Sem nenhum nome certo, nada muda
static void DEH_SetBits(int *dest, char *text)
{
    dehflag_t *f;
    unsigned bits = 0;

    for (text = strtok(text, "+|, \t"); text; text = strtok(NULL, "+|, \t"))
    {
        for (f = flagnames; f->name; f++)
            if (!strcasecmp(f->name, text))
                break;
        if (f->name)
            bits |= f->value;
        else
            DEH_Warning("unknown flag", text);
    }
    if (bits)
    {
        *dest = bits;
        dehchanges++;
    }
}

static void DEH_SetField(dehblock_t *block, int num, char *name, char *text)
{
    static int limits[] = {0, NUMSTATES, NUMSPRITES, NUMSFX, NUMAMMO, 0, NUMSTATES, 0, 0};
    dehfield_t *f;
    byte *dest;
    char *end;
    int value, i;

    for (f = block->fields; f->name; f++)
        if (!strcasecmp(f->name, name))
            break;

    if (!f->name)
    {
        DEH_Warning("unknown field", name);
        return;
    }

    dest = block->base + num * block->size + f->ofs;

    if (f->type == dt_cheat)
    {
        DEH_SetCheat((cheatseq_t *)dest, text);
        return;
    }
    if (f->type == dt_bits && isalpha((byte)*text))
    {
        DEH_SetBits((int *)dest, text);
        return;
    }

    errno = 0;
    i = !strncasecmp(text, "0x", 2) ? 16 : 10;
    value = *text == '-' ? strtol(text, &end, 10) : strtoul(text, &end, i);
    if (end == text || *end || errno)
    {
        DEH_Warning("bad value", text);
        return;
    }

    if (f->type == dt_infight)
        value = value == 221; // o byte da instrucao que o DeHackEd trocava
    else if (f->type == dt_ammo)
    {
        if (value != am_noammo && (value < 0 || value >= NUMAMMO))
        {
            DEH_Warning("unknown ammo type", text);
            return;
        }
    }
    else if (limits[f->type] && (value < 0 || value >= limits[f->type]))
    {
        DEH_Warning("number out of range", text);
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

// [CODEPTR], "FRAME 196 = Chase": a acao pelo nome, em qualquer quadro
static void DEH_SetAction(char *line, char *name)
{
    dehaction_t *a;
    int num;

    if (strncasecmp(line, "Frame", 5) || sscanf(line + 5, "%i", &num) != 1 ||
        num < 0 || num >= NUMSTATES)
    {
        DEH_Warning("bad frame", line);
        return;
    }

    for (a = actionnames; a->name; a++)
        if (!strcasecmp(a->name, name))
        {
            states[num].action = a->action;
            dehchanges++;
            return;
        }
    DEH_Warning("unknown action", name);
}

// [PARS], "par 1 3 120" (episodio, fase, segundos) ou "par 12 90" (fase, segundos)
static void DEH_SetPar(char *line)
{
    int a, b, c;
    int n = sscanf(line, "%*s %d %d %d", &a, &b, &c); // %d: "08" nao e octal

    if (!strncasecmp(line, "par", 3))
    {
        if (n == 2 && a >= 1 && a <= 32)
        {
            cpars[a - 1] = b;
            dehchanges++;
            return;
        }
        if (n == 3 && a >= 1 && a <= 3 && b >= 1 && b <= 9)
        {
            pars[a][b] = c;
            dehchanges++;
            return;
        }
    }
    DEH_Warning("bad par time", line);
}

//
// DEH_ParseString
// [STRINGS], "HUSTR_12 = The Twelfth Night". Uma \ no fim continua na linha de
// baixo, e \n quebra a linha. O texto pronto nunca e maior que o do arquivo, entao
// fica no mesmo lugar. Devolve onde a leitura continua.
//
static char *DEH_ParseString(char *key, char *value, char *p, char *end)
{
    dehstring_t *s;
    char *in = value;
    char *out = value;

    while (*in)
    {
        if (in[0] == '\\' && !in[1])
        {
            if (p >= end)
                break;
            in = p;
            while (p < end && *p != '\n')
                p++;
            *p = 0;
            if (p < end)
                p++;
            dehline++;
            in = DEH_Trim(in);
        }
        else if (in[0] == '\\' && tolower(in[1]) == 'n')
        {
            *out++ = '\n';
            in += 2;
        }
        else
            *out++ = *in++;
    }
    *out = 0;

    for (s = stringnames; s->name; s++)
        if (!strcasecmp(s->name, key))
        {
            DEH_AddText(s->text, value);
            return p;
        }
    DEH_Warning("text not used by this game", key);
    return p;
}

static void DEH_LoadFile(char *name);

// No Linux, o fopen abre ate uma pasta: so a leitura mostra que nao e um arquivo
static boolean DEH_FileExists(char *name)
{
    FILE *f = fopen(name, "rb");
    boolean ok = false;

    if (f)
    {
        fgetc(f);
        ok = !ferror(f);
        fclose(f);
    }
    return ok;
}

// "INCLUDE arquivo" ou "INCLUDE NOTEXT arquivo": procura ao lado do .deh que pediu
// e depois na pasta atual. Como no Boom, so um nivel, e nao de dentro de um WAD
static void DEH_Include(char *file)
{
    char path[1024];
    char *name = dehname;
    char *slash = strrchr(name, '/');
    int line = dehline;
    int changes = dehchanges;
    char *p;

    file = DEH_Trim(file);
    if (including || dehlump)
    {
        DEH_Warning("INCLUDE not allowed here", file);
        return;
    }
    if (!strncasecmp(file, "NOTEXT", 6) && isspace((byte)file[6]))
    {
        notext = true;
        file = DEH_Trim(file + 6);
    }
    for (p = file; *p; p++)
        if (*p == '\\')
            *p = '/';

    snprintf(path, sizeof(path), "%.*s%s", slash && *file != '/' ? (int)(slash + 1 - name) : 0, name, file);
    if (!DEH_FileExists(path))
        snprintf(path, sizeof(path), "%s", file);

    if (!DEH_FileExists(path))
        DEH_Warning("INCLUDE file not found", file);
    else
    {
        including = true;
        DEH_LoadFile(path);
        including = false;
        dehname = name;
        dehline = line;
        dehchanges = changes;
    }
    notext = false;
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
    int n;
    char section = 0;       // no BEX: S de [STRINGS], C de [CODEPTR], P de [PARS]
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

        if (!strncasecmp(line, "INCLUDE", 7) && isspace((byte)line[7]))
        {
            header = true;
            DEH_Include(line + 7);
            continue;
        }

        eq = strchr(line, '=');
        if (eq && memchr(line, '(', eq - line))
            eq = NULL; // faz parte do nome: "Thing 5 (a=b)"
        if (eq && section == 'S')
        {
            *eq++ = 0;
            p = DEH_ParseString(DEH_Trim(line), DEH_Trim(eq), p, end);
            keep = true;
            continue;
        }
        if (eq && section == 'C')
        {
            *eq++ = 0;
            DEH_SetAction(DEH_Trim(line), DEH_Trim(eq));
            continue;
        }
        if (eq && !header)
        {
            // cabecalho: "Doom version = 19", "Patch format = 6"
            *eq++ = 0;
            num = atoi(eq);
            if (!strcasecmp(DEH_Trim(line), "Doom version") && (num < 16 || num > 21))
                DEH_Warning("made for another DOOM version, may not work:", DEH_Trim(eq));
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

        if (section == 'P' && !strncasecmp(line, "par", 3))
        {
            DEH_SetPar(line);
            continue;
        }

        n = sscanf(line, "%15s %i", word, &num);
        for (b = blocks; b->name; b++)
            if (!strcasecmp(b->name, word))
                break;

        // uma linha solta, como uma anotacao sem #, nao encerra o bloco
        if (n < 2 && !b->name && *line != '[' && strcasecmp(word, "Text"))
        {
            if (header)
                DEH_Warning("bad line", line);
            continue;
        }

        // comeco de bloco
        block = NULL;
        section = !strcasecmp(line, "[STRINGS]")   ? 'S'
                  : !strcasecmp(line, "[CODEPTR]") ? 'C'
                  : !strcasecmp(line, "[PARS]")    ? 'P'
                                                   : 0;
        if (section)
        {
            header = true;
            continue;
        }
        if (n == 2)
        {
            if (!strcasecmp(word, "Text"))
            {
                header = true;
                if (p - 1 - line < 7)
                    DEH_Warning("bad line", line);
                else
                {
                    p = DEH_ParseText(line, p, end);
                    keep = true;
                }
                continue;
            }

            if (b->name)
            {
                header = true;
                if (b->fields == pointerfields)
                    num = DEH_PointerFrame(line, num);
                if (num < b->first || num >= b->count + b->first)
                    DEH_Warning("number out of range", line);
                else
                {
                    num -= b->first;
                    block = b;
                }
                continue;
            }
        }

        if (header || *line == '[')
        {
            // os campos dele sao pulados ate o proximo bloco
            header = true;
            DEH_Warning("not supported", line);
        }
    }

    if (!header)
        DEH_Warning("no DeHackEd blocks found, nothing applied from", name);
    printf("DEH: %s: %i changes\n", name, dehchanges);

    if (!keep)
        Z_Free(buf);
}

static void DEH_LoadFile(char *name)
{
    FILE *f = DEH_FileExists(name) ? fopen(name, "rb") : NULL;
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
    dehnames_t *n;
    char *buf;
    int p, i, len;

    p = M_CheckParm("-deh");
    if (!p && W_CheckNumForName("DEHACKED") < 0)
        return;

    oldactions = Z_Malloc(NUMSTATES * sizeof(*oldactions), PU_STATIC, 0);
    for (i = 0; i < NUMSTATES; i++)
        oldactions[i] = states[i].action;
    for (n = nametables; n->base; n++)
    {
        n->old = Z_Malloc(n->count * sizeof(char *), PU_STATIC, 0);
        for (i = 0; i < n->count; i++)
            n->old[i] = *(char **)(n->base + i * n->size);
    }

    if (p)
    {
        for (; p < myargc; p++) // o -deh pode se repetir
            if (!strcasecmp(myargv[p], "-deh"))
                while (p + 1 < myargc && myargv[p + 1][0] != '-')
                    DEH_LoadFile(myargv[++p]);
    }
    else
    {
        dehlump = true;
        for (i = 0; i < numlumps; i++)
            if (!strncasecmp(lumpinfo[i].name, "DEHACKED", 8))
            {
                len = W_LumpLength(i);
                buf = Z_Malloc(len + 1, PU_STATIC, 0);
                W_ReadLump(i, buf);
                DEH_Parse("DEHACKED", buf, len);
            }
    }

    Z_Free(oldactions);
    for (n = nametables; n->base; n++)
        Z_Free(n->old);
}
