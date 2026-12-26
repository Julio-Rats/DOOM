# O que foi personalizado e como mudar

Cada item diz o que mudou em relação ao DOOM original, onde fica e como alterar.
Para instalar e abrir o jogo, veja o [INSTALAR.md](INSTALAR.md).

## Antes de mexer

| Onde você mudou | O que fazer depois |
|---|---|
| Arquivos `.c` | nada: o `jogar.sh` compila sozinho ao abrir o jogo |
| `som_win.cs`, `mouse_win.cs`, `jogar.sh` | nada: valem na próxima abertura |
| Arquivos `.h` da pasta `DOOM/` | apague os compilados (abaixo): o `Makefile` original não percebe mudança em `.h` |
| `~/.doomrc` | nada, mas edite com o jogo fechado: ele regrava o arquivo ao sair |

Para apagar os compilados, no terminal do Ubuntu, nesta pasta:

```bash
rm -rf DOOM/linuxdoom-1.10/linux/* DOOM/sndserv/linux/*
```

Para listar tudo que mudou no código original:

```bash
grep -rn Julio-Rats DOOM
```

## Ajustes rápidos

| O que | Valor atual | Onde |
|---|---|---|
| Volume máximo da música | `MAXGAIN 0.7` | `musica_wsl.c` |
| Volume dos efeitos | `GAIN 8` | `som_wsl.c` |
| Velocidade do mouse | `40` (%) | `DOOM_MOUSE_SENS`, no `jogar.sh` |
| Tamanho inicial da janela | `960x600` | linha do `Xephyr`, no `jogar.sh` |
| Pasta dos WADs | esta pasta | `DOOMWADDIR`, se você definir |
| Teclas, volumes, tamanho da tela | | `~/.doomrc` |

## Imagem

### Alto e baixo detalhe (F5)

O F5 e a opção "Graphic Detail" do menu alternam entre os dois. A escolha fica salva.

| Modo | Visão 3D | No original |
|---|---|---|
| Alto | 640x400 | 320x200 |
| Baixo | 160x200, com pixels dobrados na horizontal | igual ao DOS (no código de Linux não funcionava) |

Menu, barra de status, mapa e textos são sempre desenhados em 320x200 e ampliados. Na troca de
fase, a tela também derrete em 640x400 (`f_wipe.c`).

**Deixar o baixo detalhe mais grosseiro (pixels 2x2):** no `R_RenderPlayerView` (`r_main.c`), coloque no começo da função:

```c
    extern byte *ylookup[];
    extern int columnofs[];
    int y;
```

e logo depois de `R_DrawMasked();`:

```c
    if (detailshift)
        for (y = 0; y + 1 < viewheight; y += 2)
            memcpy(ylookup[y + 1] + columnofs[0], ylookup[y] + columnofs[0], scaledviewwidth);
```

O arquivo também precisa de `#include <string.h>`.

**Alto detalhe em outra resolução:** não é um valor só. O dobro (2x) está fixo no `r_draw.c`
(`R_InitBuffer`, `R_StoreHiresView`, `R_DrawHiresView`), no `hiresshift` do `r_main.c`, em
`MAXVIEWWIDTH` e `MAXVIEWHEIGHT` (`doomdef.h`), no `multiply` do `i_video.c` e no
`wipe_DrawHires` (`f_wipe.c`). A primeira versão está no commit `c2af6aa`, e o derretimento,
no `ed2911e`.

### Janela

O `wsl.c` amplia a imagem para o tamanho da janela, mantendo a proporção. O tamanho inicial
fica no `jogar.sh`:

```bash
Xephyr :$tela -ac -resizeable -screen 960x600x8 ...
```

Troque só o `960x600`. O `x8` no fim são os 8 bits de cor, que o jogo exige. Múltiplos de
640x400, como `1280x800`, deixam todos os pixels do mesmo tamanho.

**Tela cheia ou janela:** o jogo abre em tela cheia. Para abrir em janela, use a opção `-window`,
junto com as outras se quiser:

```
jogar.bat -window
jogar.bat -window -iwad doomu
```

Para abrir sempre em janela, acrescente a opção na linha do `jogar.bat`: `./jogar.sh -window %*`.

## Mods com DeHackEd (.deh)

O `.deh` muda as regras do jogo: vida dos monstros, animações, armas, textos e nomes de fases.

```
jogar.bat -iwad .\wads\doom2.wad -file .\wads\atone.wad
jogar.bat -iwad .\wads\doom2.wad -file .\wads\mod.wad -deh .\wads\mod.deh
```

- **Dentro do WAD:** se o WAD do `-file` traz um `DEHACKED`, ele é aplicado sozinho.
- **`-deh`:** aplica os arquivos indicados (aceita vários) e ignora o `DEHACKED` do WAD.
- **Mais de um arquivo:** liste todos depois da opção ou repita a opção. `-file a.wad b.wad` e
  `-file a.wad -file b.wad` dão no mesmo, e o `-deh` também. Se dois mudam a mesma coisa, vale o último.
- **Cada tipo na sua opção:** um `.deh` no `-file` não tem efeito, use o `-deh`.
- **Sem mod:** nada é lido.
- **No terminal:** aparece quantas mudanças foram aplicadas e a linha de cada problema.
- **O que aceita:** o formato clássico (`Thing`, `Frame`, `Pointer`, `Sound`, `Ammo`, `Weapon`, `Misc`,
  `Cheat` e `Text`) e o básico do BEX, do Boom: `[STRINGS]`, `[CODEPTR]`, `[PARS]`, `Bits` com nomes
  (`SOLID+SHOOTABLE`) e `INCLUDE`.
- **O que não aceita:** `[SPRITES]`, `[SOUNDS]`, `[MUSIC]`, MBF, MBF21 e DSDHacked. Cada bloco ou
  campo desses é avisado no terminal e pulado, e o resto do arquivo vale. Um mod que depende delas pode ficar incompleto.
- **Imagens:** um WAD do `-file` pode trocar só algumas imagens de armas, monstros e itens. No
  original, o jogo fechava com `bad texturecolumn` ou a imagem sumia (`r_data.c` e `r_things.c`).
  Imagens com nomes que o Doom não tem, como quadros a mais em uma animação, continuam sem suporte.
- **Músicas:** o `musica_wsl.c` toca os dois formatos que os mods usam, MUS e MIDI.
- **Efeitos sonoros:** o servidor de som (`DOOM/sndserv`) também lê os WADs do `-file` e ajusta
  sons gravados em outra velocidade.
- **Saves:** pelo `jogar.bat` e pelo `jogar.sh`, cada combinação de WAD e mods tem a sua pasta de
  saves, então um mod não apaga o save de outro. Veja [onde ficam os saves](#saves).
- **Onde fica:** `d_deh.c`. O arquivo é lido uma vez, na abertura, e os valores vão direto para as
  tabelas do jogo.

Mods com mais de um arquivo que foram testados aqui, com o Doom 2:

| Mod | Opções |
|---|---|
| Back to Saturn X, episódio 1 | `-file btsx_e1a.wad btsx_e1b.wad -deh btsx_e1.deh` |
| Back to Saturn X, episódio 2 | `-file btsx_e2a.wad btsx_e2b.wad -deh btsx_e2.deh` |
| Down the Drain | `-file DRN.wad DRN_MUS.wad -deh DRN.deh` |
| Blaster do Dark Forces (`dt-dfpak`) | `-file DT-BLSTR.WAD -deh DT-BLSTR.DEH` |

O blaster só troca armas, então dá para juntar com o Down the Drain. Os WADs não vêm neste repositório.

## Som

### Música

O código original não tocava música. O `musica_wsl.c` toca, com o `fluidsynth`.

- **Volume máximo:** `MAXGAIN`, no `musica_wsl.c`. Era `0.35`, agora é `0.7`. O volume do menu
  divide esse valor em 15 níveis.
- **Picos:** o que passa de `KNEE` (`0.8`, ou 80% do limite) é arredondado, para não chiar.
  Quanto maior o `MAXGAIN`, mais picos são arredondados.
- **Instrumentos:** defina `DOOM_SF2` com outro arquivo `.sf2`:

```bash
DOOM_SF2=/pasta/outro.sf2 ./jogar.sh
```

### Efeitos sonoros

Quem mistura os efeitos é o servidor de som original (`DOOM/sndserv`). O `som_wsl.c` leva o
som até o Windows (`som_win.cs`) ou, sem WSL, até o `pacat`.

- **Volume:** `GAIN`, no `som_wsl.c`. O jogo manda de 0 a 15 e o servidor espera de 0 a 127,
  por isso o `8`. Acima disso os sons mais altos podem estourar.
- **Atraso:** se o som falhar ou picotar, aumente a fila, que também aumenta o atraso:
  - no WSL: `MaxQueue` (`6`) e `Prime` (`2`), no `som_win.cs`;
  - sem WSL: `--latency-msec=25`, no `som_wsl.c`;
  - nos dois: `SAMPLECOUNT` (`128`, era `512`), no `DOOM/sndserv/soundsrv.h`. Se mudar, mude
    junto o `Chunk` do `som_win.cs`, que é 4 vezes esse valor.

## Mouse

- **Velocidade:** `DOOM_MOUSE_SENS`, em %. Menor é mais lento. O padrão, `40`, fica no
  `jogar.sh`. Só para uma partida:

```bash
DOOM_MOUSE_SENS=60 ./jogar.sh
```

No Windows, antes de abrir o `jogar.bat` no Prompt de Comando:

```bat
set DOOM_MOUSE_SENS=60
set WSLENV=DOOM_MOUSE_SENS
jogar.bat
```

- **Prender na janela:** o mouse fica preso enquanto o jogo é a janela ativa. Alt+Tab solta, e
  voltar prende de novo. Se você voltar clicando na barra de título, ele fica solto, para mover ou
  fechar a janela; clique na imagem para prender. Com o jogo em janela, abrir o menu (Esc) também
  solta, e fechar o menu prende de novo; em tela cheia o menu não solta. Para só prender com
  clique, troque `Auto = true` por `false` no `mouse_win.cs` (WSL) ou `AUTO_CAPTURE 1` por `0` no
  `wsl.c` (sem WSL).
- **Níveis do menu:** a tabela `menu[10]`, no `wsl.c`, tem a velocidade de cada nível, em %.
  No original o menu quase não fazia diferença.
- **Botão direito:** segurado, mover o mouse anda de lado em vez de girar. O clique duplo abre
  portas e aciona botões, como no original. O botão é o `mouseb_strafe` do `~/.doomrc`
  (0 esquerdo, 1 do meio, 2 direito).
- **Rodinha:** troca de arma, só entre as que você tem. Para cima vai para a próxima, para baixo
  volta. Para inverter, troque o `1 : -1` por `-1 : 1` no `G_Responder` (`g_game.c`).
- **Mouse para frente e para trás:** desligado, no movimento e nos botões. O original andava com o
  botão direito; para ter isso em outro botão, use o `mouseb_forward` (-1 é nenhum).
- **Modo:** `DOOM_MOUSE_MODE=wsl` ou `linux` força o jeito de prender o mouse.

## Teclas e preferências (`~/.doomrc`)

O jogo guarda as preferências nesse arquivo, dentro do Ubuntu. Para editar, com o jogo fechado:

```bash
nano ~/.doomrc
```

As teclas são números. Letras usam o código ASCII minúsculo. Para jogar com WASD:

| Opção | Ação | Original | WASD |
|---|---|---|---|
| `key_up` | andar para frente | 173 (seta) | 119 (`w`) |
| `key_down` | andar para trás | 175 (seta) | 115 (`s`) |
| `key_strafeleft` | passo para a esquerda | 44 (`,`) | 97 (`a`) |
| `key_straferight` | passo para a direita | 46 (`.`) | 100 (`d`) |
| `key_use` | abrir portas | 32 (espaço) | 101 (`e`) |
| `key_left`, `key_right` | virar | 172, 174 (setas) | |
| `key_fire` | atirar | 157 (Ctrl) | |
| `key_speed` | correr | 182 (Shift) | |

O clique esquerdo aciona o Ctrl (`wsl.c`). Se você mudar o `key_fire`, o clique pode falhar.

Outras opções úteis:

| Opção | O que é |
|---|---|
| `sfx_volume`, `music_volume` | volumes, de 0 a 15 |
| `mouse_sensitivity` | nível do mouse no menu, de 0 a 9 |
| `screenblocks` | tamanho da visão, de 3 a 11 (11 é tela cheia, sem a barra) |
| `detaillevel` | 0 é alto, 1 é baixo |
| `usegamma` | brilho, de 0 a 4 (F11) |
| `mb_used` | memória do jogo, em MB. O padrão é 8 (era 2, muda no `m_misc.c`). Mods grandes podem pedir 16 ou 32 |

Para voltar tudo ao padrão, apague o arquivo: o jogo cria outro.

## Escolha do WAD

- `-iwad` escolhe o WAD pelo nome ou pelo caminho: `jogar.bat -iwad doomu`.
- Sem ele, o jogo abre o primeiro que achar nesta ordem: `doom2f`, `doom2`, `plutonia`, `tnt`,
  `doomu`, `doom`, `doom1`. A ordem é do código original (`d_main.c`).
- Os WADs ficam nesta pasta, junto do `jogar.bat`. Se o `DOOMWADDIR` estiver definido, no Windows
  ou no Linux, vale a pasta dele. O script não cria nem altera essa variável no seu sistema.
- `-file` e `-deh` abrem mods: veja [Mods com DeHackEd](#mods-com-dehacked-deh).
- As outras opções vão direto para o jogo: veja todas em [Parâmetros](README.md#parâmetros).

## Correções no jogo original

Não têm ajuste, mas mudam o comportamento de 1997:

| O que | Antes | Agora | Onde |
|---|---|---|---|
| Carregar save | fechava com "Couldn't read file" | carrega | `m_misc.c`, `w_wad.c` |
| F1 no Ultimate Doom | mostrava os créditos | mostra a ajuda | `m_menu.c` |
| `idclev` no Doom 2 | não fazia nada | troca de fase (`idclev01` a `idclev32`) | `st_stuff.c` |
| `idclev` com fase que não existe | não fazia nada ou podia fechar o jogo | "IMPOSSIBLE SELECTION" | `st_stuff.c` |
| `idclev` em rede | só quem digitou trocava de fase, e o jogo fechava | não faz nada, como os outros códigos | `st_stuff.c` |
| `idmus` com número errado | fechava o jogo | "IMPOSSIBLE SELECTION" | `st_stuff.c` |
| Jogador no canto exato de uma parede | podia fechar o jogo | funciona | `r_main.c` |
| Uso do processador | ocupava um núcleo inteiro, mesmo parado | descansa entre um quadro e outro (perto de 14% de um núcleo) | `d_net.c`, `d_main.c` |
| Save em fase muito grande | estourava a memória reservada e fechava o jogo | salva até 2 MB | `g_game.c` |
| Carregar save com um ataque em andamento | podia fechar o jogo | funciona | `p_saveg.c`, `p_sight.c`, `p_mobj.c`, `p_enemy.c` |
| Muitas linhas especiais juntas | escrevia por cima de outros dados | aceita 64 (eram 8) | `p_map.c`, `p_enemy.c` |
| Aviso de jogo modificado (`-file`) | esperava um Enter | só mostra o aviso | `d_main.c` |
| Aviso "16bit and not pre-cached" | aparecia ao tocar os efeitos | não aparece | `s_sound.c` |
| Sons gravados fora de 11025 Hz (super shotgun, item reaparecendo) | saíam lentos e graves | velocidade certa | `sndserv/wadread.c` |
| Demos da tela de título | "Demo is from a different game version!", e eram pulados: os dos WADs são da 1.9, e este código é a 1.10 | tocam, com as regras da 1.9 em que a gravação depende delas | `g_game.c`, `p_mobj.c`, `p_telept.c`, `p_enemy.c`, `doomstat.h`, `d_main.c` |
| Mod com o demo vazio | podia fechar o jogo | o demo é pulado | `g_game.c` |
| Carregar save durante um demo | recusava em demo de rede, e a partida herdava opções do demo, como sem monstros | carrega normalmente | `g_game.c`, `m_menu.c` |
| `-fast` | acelerava os demônios de novo a cada início de jogo, até travar | acelera uma vez e volta ao normal | `g_game.c` |
| Escadas que sobem | dois valores ficavam com lixo da memória | valores fixos, com o efeito da 1.9 | `p_floor.c` |
| Lista de imagens dos objetos (sprites) | não tinha marca de fim: compilado com otimização, o jogo fechava ao abrir | tem a marca | `info.c`, `info.h` |
| Desenho das paredes | em ângulos raros, lia fora das tabelas de senos e de tangentes | lê sempre dentro | `r_main.c`, `r_segs.c` |
| Fim de fase no cooperativo em rede | fechava o jogo: "WIOBJ not found" | mostra o resultado da fase | `wi_stuff.c` |
| Dois jogadores no mesmo IP | não dava: a porta era uma só, e o jogador era reconhecido só pelo IP | aceita `IP:porta` | `i_net.c` |
| Chat em rede | usava o teclado francês, trocando letras como A e Q | letras certas | `hu_stuff.c` |
| Mensagem privada em rede | chegava igual à enviada para todos | mostra `(private)` depois do nome | `hu_stuff.c` |
| Mensagens do menu | uma linha sumia se tivesse o tamanho do resto do texto | aparece | `m_menu.c` |
| Limites da visão 3D | 256 paredes, 128 planos | 512 e 256 | `r_defs.h`, `r_plane.c` |

<a id="saves"></a>
Os saves (`doomsav0.dsg` a `doomsav5.dsg`) ficam na pasta `saves`, separados por WAD e mods. O nome
da pasta é o WAD do jogo mais os arquivos dos mods, por exemplo:

| Como o jogo foi aberto | Pasta dos saves |
|---|---|
| sem mod | `saves/doom2` |
| `-iwad doomu` | `saves/doomu` |
| `-file DRN.wad DRN_MUS.wad -deh DRN.deh` | `saves/doom2+drn+drn_mus` |

- A ordem dos arquivos não importa, mas acrescentar ou tirar um arquivo muda a pasta.
- **Saves antigos** estão em `DOOM/linuxdoom-1.10`. Para usar um deles, copie para a pasta do mod em
  que ele foi feito.
- **Pelo comando direto**, sem o `jogar.sh`, o jogo continua gravando na pasta em que você está,
  sem separar por mod.
