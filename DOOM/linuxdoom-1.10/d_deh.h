// Julio-Rats: suporte a DeHackEd (.deh). Ver o comeco do d_deh.c
//
// So inclua este arquivo em quem usa nomes de lump escritos no codigo: o
// W_CacheLumpName daqui troca o nome, se o .deh pediu.

#ifndef __D_DEH__
#define __D_DEH__

#include "w_wad.h"

// Le o DEHACKED dos WADs ou os arquivos do -deh. Depois do W_Init e antes de
// qualquer um que use as tabelas (M_Init, R_Init, P_Init, S_Init).
void DEH_Init(void);

// O texto que o .deh pos no lugar deste, ou ele mesmo
extern int deh_numtexts;
char *DEH_Lookup(char *s);
#define DEH_String(s) (deh_numtexts ? DEH_Lookup(s) : (s))

// O mesmo, para textos de printf: recusa a troca que pede outros argumentos
char *DEH_Format(char *s);

#define W_CacheLumpName(name, tag) W_CacheLumpName(DEH_String(name), tag)

// Bloco Misc: valores que eram fixos no codigo
extern int deh_initialhealth;
extern int deh_initialbullets;
extern int deh_maxhealth;
extern int deh_maxarmor;
extern int deh_greenarmor;
extern int deh_bluearmor;
extern int deh_maxsoul;
extern int deh_soulhealth;
extern int deh_megahealth;
extern int deh_godhealth;
extern int deh_faarmor;
extern int deh_faarmorclass;
extern int deh_kfaarmor;
extern int deh_kfaarmorclass;
extern int deh_bfgcells;
extern int deh_infight;

#endif
