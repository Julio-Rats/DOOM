// Emacs style mode select   -*- C++ -*-
//-----------------------------------------------------------------------------
//
// $Id: wadread.c,v 1.3 1997/01/30 19:54:23 b1 Exp $
//
// Copyright (C) 1993-1996 by id Software, Inc.
//
// This source is available for distribution and/or modification
// only under the terms of the DOOM Source Code License as
// published by id Software. All rights reserved.
//
// The source is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// FITNESS FOR A PARTICULAR PURPOSE. See the DOOM Source Code License
// for more details.
//
//
// $Log: wadread.c,v $
// Revision 1.3  1997/01/30 19:54:23  b1
// Final reformatting run. All the remains (ST, W, WI, Z).
//
// Revision 1.2  1997/01/21 19:00:10  b1
// First formatting run:
//  using Emacs cc-mode.el indentation for C++ now.
//
// Revision 1.1  1997/01/19 17:22:51  b1
// Initial check in DOOM sources as of Jan. 10th, 1997
//
//
// DESCRIPTION:
//	WAD and Lump I/O, the second.
//	This time for soundserver only.
//	Welcome to Department of Redundancy Department. Again :-).
//
//-----------------------------------------------------------------------------

static const char rcsid[] = "$Id: wadread.c,v 1.3 1997/01/30 19:54:23 b1 Exp $";

#include <malloc.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <unistd.h>

#include "soundsrv.h"
#include "wadread.h"

int *sfxlengths;

typedef struct wadinfo_struct
{
    char identification[4];
    int numlumps;
    int infotableofs;

} wadinfo_t;

typedef struct filelump_struct
{
    int filepos;
    int size;
    char name[8];

} filelump_t;

typedef struct lumpinfo_struct
{
    int handle;
    int filepos;
    int size;
    char name[8];

} lumpinfo_t;

lumpinfo_t *lumpinfo;
int numlumps;

void **lumpcache;

#define strcmpi strcasecmp

//
// Something new.
// This version of w_wad.c does handle endianess.
//
#ifndef __BIG_ENDIAN__

#define LONG(x) (x)
#define SHORT(x) (x)

#else

#define LONG(x) ((long)SwapLONG((unsigned long)(x)))
#define SHORT(x) ((short)SwapSHORT((unsigned short)(x)))

unsigned long SwapLONG(unsigned long x)
{
    return (x >> 24) | ((x >> 8) & 0xff00) | ((x << 8) & 0xff0000) | (x << 24);
}

unsigned short SwapSHORT(unsigned short x)
{
    return (x >> 8) | (x << 8);
}

#endif

// Way too many of those...
static void derror(char *msg)
{
    fprintf(stderr, "\nwadread error: %s\n", msg);
    exit(-1);
}

void strupr(char *s)
{
    while (*s)
        *s++ = toupper(*s);
}

// Julio-Rats: era fstat, que falha em 32 bits com arquivos do disco do Windows
int filelength(int handle)
{
    return lseek(handle, 0, SEEK_END);
}

// Julio-Rats: pode ser chamada de novo, para os WADs de mods. Os lumps deles entram
// no fim da lista. So o primeiro WAD, o do jogo, e obrigatorio
void openwad(char *wadname)
{

    int wadfile;
    int count;
    int tablefilelength;
    int i;
    wadinfo_t header;
    filelump_t *filetable;
    lumpinfo_t *lump;

    // open and read the wadfile header
    wadfile = open(wadname, O_RDONLY);

    if (wadfile < 0)
    {
        if (!numlumps)
            derror("Could not open wadfile");
        return;
    }

    if (read(wadfile, &header, sizeof header) != sizeof header ||
        (strncmp(header.identification, "IWAD", 4) &&
         (!numlumps || strncmp(header.identification, "PWAD", 4))))
    {
        if (!numlumps)
            derror("wadfile has weirdo header");
        close(wadfile);
        return;
    }

    count = LONG(header.numlumps);
    if (count <= 0 || count > filelength(wadfile) / (int)sizeof(filelump_t))
    {
        close(wadfile);
        return;
    }
    tablefilelength = count * sizeof(filelump_t);
    lumpinfo = (lumpinfo_t *)realloc(lumpinfo, (numlumps + count) * sizeof(lumpinfo_t));
    filetable = (filelump_t *)calloc(count, sizeof(filelump_t));

    // get the lumpinfo table
    lseek(wadfile, LONG(header.infotableofs), SEEK_SET);
    read(wadfile, filetable, tablefilelength);

    // process the table to make the endianness right
    for (i = 0; i < count; i++)
    {
        lump = &lumpinfo[numlumps + i];
        memcpy(lump->name, filetable[i].name, 8);
        lump->handle = wadfile;
        lump->filepos = LONG(filetable[i].filepos);
        lump->size = LONG(filetable[i].size);
        // fprintf(stderr, "lump [%.8s] exists\n", lumpinfo[i].name);
    }
    numlumps += count;
    free(filetable);
}

void *
loadlump(char *lumpname,
         int *size)
{

    int i;
    void *lump;

    // Julio-Rats: de tras para frente, para valer o do mod
    for (i = numlumps - 1; i >= 0; i--)
    {
        if (!strncasecmp(lumpinfo[i].name, lumpname, 8))
            break;
    }

    *size = 0;
    if (i < 0 || lumpinfo[i].size <= 0 || lumpinfo[i].size > filelength(lumpinfo[i].handle))
    {
        // fprintf(stderr,
        //   "Could not find lumpname [%s]\n", lumpname);
        lump = 0;
    }
    else
    {
        lump = (void *)calloc(lumpinfo[i].size, 1);
        lseek(lumpinfo[i].handle, lumpinfo[i].filepos, SEEK_SET);
        read(lumpinfo[i].handle, lump, lumpinfo[i].size);
        *size = lumpinfo[i].size;
    }

    return lump;
}

// Julio-Rats: o mixer so toca em 11025 Hz. Converte os sons gravados em outra
// velocidade, senao eles saem lentos ou rapidos demais. Devolve o tamanho novo
#define MIXRATE 11025

static int resample(unsigned char **sfx, int size)
{
    unsigned char *in = *sfx + 8, *out;
    int rate = (*sfx)[2] | (*sfx)[3] << 8;
    int count = size - 8;
    int newcount, i, from, to, k, sum;

    if (rate == MIXRATE || rate < 2000)
        return size;

    newcount = (long long)count * MIXRATE / rate;
    out = malloc(newcount + 8);
    memcpy(out, *sfx, 8);
    for (i = 0; i < newcount; i++)
    {
        // media das amostras que cabem nesta
        from = (long long)i * rate / MIXRATE;
        to = (long long)(i + 1) * rate / MIXRATE;
        if (to <= from)
            to = from + 1;
        for (sum = 0, k = from; k < to; k++)
            sum += in[k < count ? k : count - 1];
        out[8 + i] = sum / (to - from);
    }
    free(*sfx);
    *sfx = out;
    return newcount + 8;
}

void *
getsfx(char *sfxname,
       int *len)
{

    unsigned char *sfx;
    unsigned char *paddedsfx;
    int i;
    int size;
    int paddedsize;
    char name[20];

    sprintf(name, "ds%s", sfxname);

    sfx = (unsigned char *)loadlump(name, &size);

    // Julio-Rats: som que o WAD nao tem fica em silencio (o tamanho era lixo)
    if (!sfx || size <= 8)
    {
        free(sfx);
        sfx = calloc(8, 1);
        size = 8;
    }
    else
        size = resample(&sfx, size);

    // pad the sound effect out to the mixing buffer size
    paddedsize = ((size - 8 + (SAMPLECOUNT - 1)) / SAMPLECOUNT) * SAMPLECOUNT;
    if (!paddedsize)
        paddedsize = SAMPLECOUNT;
    paddedsfx = (unsigned char *)realloc(sfx, paddedsize + 8);
    for (i = size; i < paddedsize + 8; i++)
        paddedsfx[i] = 128;

    *len = paddedsize;
    return (void *)(paddedsfx + 8);
}
