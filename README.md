# DOOM no Ubuntu e no WSL

Fork do código original do DOOM lançado pela id Software:
https://github.com/id-Software/DOOM

O objetivo é rodar o `linuxdoom-1.10` de 1997 no Ubuntu atual, tanto no WSL
quanto no Linux sem WSL, mexendo o mínimo no código original.

## Como rodar

Veja o [INSTALAR.md](INSTALAR.md): pacotes, onde colocar o WAD e como abrir.

- **Windows (WSL):** `jogar.bat`
- **Ubuntu:** `./jogar.sh`

O WAD (`doom2.wad`, `doom.wad` etc.) não vem junto: use o seu.

Para rodar o `linuxdoom` direto, sem o `jogar.sh`, com cada comando explicado:

- **Linux puro:** [RODAR-LINUX.md](RODAR-LINUX.md)
- **Dentro do WSL:** [RODAR-WSL.md](RODAR-WSL.md)

Para mudar volume, mouse, teclas, janela ou gráficos, veja o [PERSONALIZAR.md](PERSONALIZAR.md).

## Multiplayer

De 2 a 4 jogadores, em rede. O número depois do `-net` é o do jogador, e em seguida vêm os endereços
dos outros. Todos precisam da mesma versão do jogo e dos mesmos WADs e `.deh`.

Os exemplos são do Windows. No Ubuntu, troque `jogar.bat` por `./jogar.sh`.

**Em computadores diferentes:**

```
jogar.bat -net 1 192.168.0.20 -warp 1 -skill 4 -coop     (no 192.168.0.10)
jogar.bat -net 2 192.168.0.10                            (no 192.168.0.20)
```

**Dois jogos no mesmo computador**, cada um em um terminal:

```
jogar.bat -window -port 5029 -net 1 127.0.0.1:5030 -warp 1 -skill 4 -coop
jogar.bat -window -port 5030 -net 2 127.0.0.1:5029
```

**Com 3 jogadores**, cada um lista os outros dois. Com 4, os outros três:

```
jogar.bat -net 1 192.168.0.20 192.168.0.30 -warp 1 -skill 4 -coop     (no 192.168.0.10)
jogar.bat -net 2 192.168.0.10 192.168.0.30                            (no 192.168.0.20)
jogar.bat -net 3 192.168.0.10 192.168.0.20                            (no 192.168.0.30)
```

- **Quantos jogadores:** o jogo espera a quantidade de endereços que você passar, e só começa com todos.
  A ordem dos endereços não importa, nem quem abre primeiro.

- **Quem manda é o jogador 1:** fase, dificuldade, `-coop`, `-altcoop`, `-deathmatch`, `-altdeath`,
  `-nomonsters` e `-respawn` vão só nele. Já `-fast`, `-timer`, `-avg`, `-dup` e `-loadgame` precisam ir
  em todos.
- **Tipo de partida:** sem opção, é o cooperativo original. Veja a tabela abaixo.
- **Portas:** `-port` é a porta em que este jogo escuta, e a porta depois do IP é a do outro jogador. Sem
  elas, vale a 5029, em UDP.
- **Tela preta** é o jogo esperando os outros jogadores.
- **Conversa:** `T` fala com todos. Com 3 ou 4 jogadores, `G`, `I`, `B` e `R` falam só com o jogador 1, 2,
  3 ou 4, e quem recebe vê `(private)` depois do nome: `Green (private): oi`. Enter envia.
- **Saves:** os dos jogadores 2, 3 e 4 ficam em pastas próprias, como `saves/doom2+jogador2`.

**O que muda em cada tipo de partida:**

| | Sem opção | `-coop` | `-altcoop` | `-deathmatch` | `-altdeath` |
|---|---|---|---|---|---|
| Objetivo | cooperativo | cooperativo | cooperativo | um contra o outro | um contra o outro |
| Seu tiro nos outros jogadores | machuca | não machuca | não machuca | machuca | machuca |
| Munição, vida, armadura e poderes | não voltam | não voltam | voltam em 30 segundos | não voltam | voltam em 30 segundos |
| Armas da fase | ficam no lugar | ficam no lugar | ficam no lugar | ficam no lugar | somem, e voltam em 30 segundos |
| Chaves | cada um pega a sua, e perde ao morrer | cada um pega a sua, e perde ao morrer | um pega, todos recebem, e ninguém perde ao morrer | todos já começam com elas | todos já começam com elas |

- **Arma que fica no lugar:** todos podem pegar, uma vez por vida cada um. As que os monstros largam somem
  ao pegar e não voltam.
- **Itens que voltam:** menos a invulnerabilidade e a invisibilidade.
- **No `-coop` e no `-altcoop`, ainda machucam:** barris, monstros, o seu próprio foguete, se você estiver
  perto da explosão, e teleportar em cima de outro jogador. O tiro para no corpo do outro jogador, não
  atravessa.
- **Ao morrer**, você volta ao início da fase só com a pistola e sem as chaves. No `-altcoop`, volta com as
  chaves, inclusive as que alguém pegou enquanto você estava morto. Na fase seguinte, todos começam sem
  chaves, como sempre.
- O save não guarda o tipo de partida: ao usar `-loadgame`, passe a opção de novo.

**No WSL, com outro computador:** a rede do WSL é separada da rede do Windows, e o outro computador não
chega ao jogo. No Windows 11 22H2 ou mais novo, dá para juntar as duas:

1. No arquivo `.wslconfig`, na sua pasta de usuário do Windows, coloque:

   ```
   [wsl2]
   networkingMode=mirrored
   ```

2. Libere a porta no PowerShell, aberto como administrador:

   ```
   New-NetFirewallHyperVRule -Name DOOM -DisplayName DOOM -Direction Inbound -VMCreatorId '{40E0AC32-46A5-438A-A0B2-2B479E8F2E90}' -Protocol UDP -LocalPorts 5029
   ```

3. Feche o jogo e rode `wsl --shutdown`, para valer na próxima vez.

Esse caminho segue a [documentação da Microsoft](https://learn.microsoft.com/en-us/windows/wsl/networking),
mas ainda não foi testado aqui: até agora só jogamos entre cópias no mesmo computador.

## Parâmetros

Valem no `jogar.sh` e no `jogar.bat`, em qualquer ordem. Exemplo: `jogar.bat -iwad doomu -warp 1 3 -skill 4`

**Abrir o jogo**

| Parâmetro | Para que serve | Se omitir |
|---|---|---|
| `-iwad <WAD>` | escolhe o jogo, pelo nome ou pelo caminho: `-iwad doomu` | o primeiro que achar: `doom2f`, `doom2`, `plutonia`, `tnt`, `doomu`, `doom`, `doom1` |
| `-file <WADs>` | abre mods e fases. Aceita vários, e pode ser repetido | nenhum |
| `-deh <arquivos>` | abre mods com DeHackEd. Aceita vários, e pode ser repetido | só o que vier dentro dos WADs |
| `-window` | abre em janela | tela cheia |
| `-fullscreen` | abre em tela cheia | já é o padrão |
| `-config <arquivo>` | usa outro arquivo de preferências e teclas, com o caminho completo | `~/.doomrc` |
| `@<arquivo>` | lê os parâmetros de um arquivo de texto, com o caminho completo. `-iwad`, `-window` e `-fullscreen` não valem dentro dele | nenhum |

**Partida**

| Parâmetro | Para que serve | Se omitir |
|---|---|---|
| `-warp <fase>` | vai direto para a fase. No Doom 2, `-warp 7`. No Doom 1, episódio e fase: `-warp 1 3` | tela de título. Se outra opção já começar a partida, primeira fase |
| `-episode <1 a 4>` | começa na primeira fase do episódio (Doom 1) | 1 |
| `-skill <1 a 5>` | dificuldade, da mais fácil (1) ao Nightmare (5) | 3 |
| `-loadgame <0 a 5>` | abre direto em um save | nenhum |
| `-nomonsters` | fases sem monstros | com monstros |
| `-respawn` | os monstros mortos voltam | só no Nightmare |
| `-fast` | demônios e tiros dos monstros mais rápidos | só no Nightmare |
| `-turbo <10 a 400>` | velocidade do jogador, em % | 100. Com `-turbo` sem número, 200 |

**Multiplayer** (veja [como jogar](#multiplayer))

| Parâmetro | Para que serve | Se omitir |
|---|---|---|
| `-net <jogador> <endereços>` | jogo em rede: o seu número, de 1 a 4, e o IP ou nome dos outros. Aceita `IP:porta` | um jogador |
| `-port <porta>` | porta UDP em que este jogo escuta, e a dos outros que vierem sem porta | 5029 |
| `-coop` | cooperativo sem dano entre jogadores: tiros, foguetes, plasma, BFG, soco e motosserra não machucam nem empurram os outros. Barris continuam machucando, e o seu foguete ainda machuca você, se estiver perto | os tiros machucam os outros |
| `-altcoop` | tudo do `-coop`, e mais: munição, vida, armadura e poderes voltam 30 segundos depois de pegos, a chave que um jogador pega vai para todos, e quem morre continua com as chaves | os itens não voltam, e cada um pega a sua chave e perde ao morrer |
| `-deathmatch` | um contra o outro. As armas ficam no lugar, e os itens não voltam | cooperativo |
| `-altdeath` | deathmatch em que os itens voltam depois de um tempo | cooperativo |
| `-timer <minutos>` | no deathmatch, a fase acaba depois desse tempo | sem limite |
| `-avg` | no deathmatch, a fase acaba em 20 minutos | sem limite |
| `-dup <1 a 9>` | para rede lenta: manda um comando a cada tantos tiques | 1 |
| `-extratic` | repete o último comando em cada pacote, para rede que perde pacotes | desligado |

**Demos**

O arquivo `.lmp` fica na pasta dos saves do WAD e dos mods em uso, como `saves/doom2`.

| Parâmetro | Para que serve | Se omitir |
|---|---|---|
| `-record <nome>` | grava a partida em `nome.lmp`. A tecla `Q` termina a gravação e fecha o jogo | não grava |
| `-maxdemo <KB>` | tamanho máximo da gravação | 128 |
| `-playdemo <nome>` | toca a gravação e fecha. Também toca as do WAD: `-playdemo demo1` | não toca |
| `-timedemo <nome>` | toca o mais rápido possível e mostra o tempo que levou | não toca |
| `-nodraw` | com `-timedemo`, não desenha nada | desenha |
| `-noblit` | com `-timedemo`, desenha mas não mostra na janela | mostra |

**Técnicos**

| Parâmetro | Para que serve | Se omitir |
|---|---|---|
| `-devparm` | modo de desenvolvedor: pontos que medem a velocidade no rodapé, e F1 salva a tela em um arquivo | desligado |
| `-debugfile` | anota os dados da rede em `debug0.txt`, com o número do jogador menos 1 | não anota |
| `-2`, `-3`, `-4` | tamanho da imagem, em vezes 320x200. A visão 3D em 640x400 só existe no `-2` | `-2` |
| `-disp <tela>` | tela do X em que o jogo abre. O `jogar.sh` já cuida disso | a do `DISPLAY` |
| `-grabmouse` | prende o mouse na janela. O `jogar.sh` sempre usa | solto, abrindo sem o `jogar.sh` |

**Sobras de 1997**, que ainda estão no código, mas não servem aqui:

| Parâmetro | O que era |
|---|---|
| `-shdev`, `-regdev`, `-comdev`, `-wart` | usavam as pastas de trabalho da id Software |
| `-cdrom` | gravava saves e preferências em `c:\doomdata`, para a versão em CD |
| `-statcopy` | passava o resultado da fase a outro programa. Pode fechar o jogo |
| `-geom` | posição da janela. A leitura tem um defeito, e a posição não muda ou o jogo fecha |

O `jogar.sh` também lê algumas variáveis, como `DOOMWADDIR` (pasta dos WADs) e `DOOM_MOUSE_SENS`
(sensibilidade do mouse, 40 se omitir): veja o [PERSONALIZAR.md](PERSONALIZAR.md).

## O que é original, o que mudou e o que é nosso

Comparação com o [código da id Software](https://github.com/id-Software/DOOM), sem contar espaços e
comentários. Nenhum dos 165 arquivos originais foi apagado:

| Situação | Arquivos |
|---|---|
| Original, idêntico | 18 |
| Original, só reformatado com o `.clang-format` (o código é o mesmo) | 91 |
| Original, modificado | 56 |
| Novo, dentro de `DOOM/` | 2 |
| Novo, na raiz | os da tabela [Implementação nossa](#implementação-nossa), mais os guias |

### O que ficou como original

- **Regras do jogo:** as tabelas de inimigos, armas e itens (`info.c`, `d_items.c`), portas, elevadores,
  pisos, luzes e teletransporte. Nos arquivos de inimigos, tiros e colisão (`p_*.c`) entraram só
  correções e a leitura do `.deh`.
- **Base:** memória (`z_zone.c`), matemática (`m_fixed.c`, `tables.c`), números aleatórios
  (`m_random.c`) e carregamento das fases (`p_setup.c`).
- **Rede:** `ipx/` e `sersrc/`, programas para DOS que não são usados aqui.
- **Textos da id Software:** licença, `README` e notas.

### O que foi modificado

| Assunto | O que mudou | Arquivos |
|---|---|---|
| Compilar e abrir no Ubuntu atual | opções de 32 bits, leitura de arquivos em pastas do Windows, cores da janela | `Makefile`, `i_video.c`, `m_misc.c`, `w_wad.c`, `sndserv/wadread.c` |
| Imagem | visão 3D em 640x400 (era 320x200), derretimento da tela em 640x400 e baixo detalhe (F5) funcionando | `r_*.c`, `r_*.h`, `f_wipe.c`, `f_wipe.h`, `i_video.c`, `i_video.h`, `doomdef.h`, `d_main.c`, `hu_lib.c`, `m_menu.c` |
| Música | as funções existiam, mas vazias: agora mandam a música para o `musserver` | `i_sound.c`, `i_sound.h`, `i_system.c`, `s_sound.c` |
| Efeitos sonoros | menos atraso, velocidade certa e sons dos mods | `i_sound.c`, `s_sound.c`, `sndserv/soundsrv.c`, `sndserv/soundsrv.h`, `sndserv/wadread.c` |
| Mouse | troca de arma na rodinha e outros botões padrão | `i_video.c`, `g_game.c`, `p_user.c`, `d_event.h`, `doomdef.h`, `m_misc.c` |
| Mods | `-file` repetido, WADs que trocam só algumas imagens e limites maiores | `d_main.c`, `r_data.c`, `r_things.c`, `p_map.c`, `p_enemy.c`, `g_game.c` |
| Ligação com o `.deh` | números e textos fixos passaram a poder vir do `.deh` | `am_map.c`, `d_main.c`, `f_finale.c`, `g_game.c`, `hu_stuff.c`, `m_menu.c`, `p_inter.c`, `p_pspr.c`, `p_spec.c`, `p_switch.c`, `st_stuff.c`, `wi_stuff.c` |
| Demos | os da versão 1.9, que vêm nos WADs, tocam na tela de título | `g_game.c`, `p_mobj.c`, `p_telept.c`, `p_enemy.c`, `doomstat.h`, `d_main.c`, `m_menu.c` |
| Rede | aceita `IP:porta`, para mais de um jogador no mesmo IP, e as opções `-coop` e `-altcoop` | `i_net.c`, `d_net.c`, `d_main.c`, `doomstat.h`, `g_game.c`, `p_inter.c`, `p_mobj.c` |
| Defeitos de 1997 | saves, códigos `idclev` e `idmus`, F1, quedas do jogo e uso do processador | `d_main.c`, `d_net.c`, `dstrings.c`, `g_game.c`, `hu_stuff.c`, `info.c`, `info.h`, `m_menu.c`, `m_misc.c`, `p_enemy.c`, `p_floor.c`, `p_mobj.c`, `p_saveg.c`, `p_sight.c`, `r_bsp.c`, `r_main.c`, `r_segs.c`, `st_stuff.c`, `w_wad.c`, `wi_stuff.c` |

O antes e o depois de cada correção está no
[PERSONALIZAR.md](PERSONALIZAR.md#correções-no-jogo-original). No código, as mudanças estão marcadas:

```
grep -rn Julio-Rats DOOM
```

### Implementação nossa

Não existe no código da id Software:

| Arquivo | Para que serve |
|---|---|
| `DOOM/linuxdoom-1.10/d_deh.c`, `d_deh.h` | mods com DeHackEd: opção `-deh`, inclusive repetida, `.deh` dentro do WAD e o básico do BEX do Boom |
| `wsl.c` | imagem ampliada para o tamanho da janela, tela cheia, mouse e tiro (no WSL e no Linux) |
| `mouse_win.cs` | mouse no WSL, pelo lado do Windows |
| `musica_wsl.c` | o `musserver`: toca a música do WAD com a biblioteca do fluidsynth |
| `som_wsl.c` | liga o servidor de som original ao PulseAudio |
| `som_win.cs` | efeitos sonoros direto no Windows, sem o atraso do áudio do WSL |
| `jogar.sh`, `jogar.bat` | compilam o que faltar, abrem o jogo e separam os saves por mod |

Parâmetros que criamos, explicados em [Parâmetros](#parâmetros):

| Parâmetro | Para que serve | Onde |
|---|---|---|
| `-coop` | cooperativo sem dano entre jogadores: tiros, foguetes, plasma, BFG, soco e motosserra não machucam nem empurram os outros. Barris continuam machucando, e o foguete ainda machuca quem lançou, se estiver perto | `p_inter.c`, `d_net.c`, `d_main.c` |
| `-altcoop` | tudo do `-coop`, e mais: munição, vida, armadura e poderes voltam 30 segundos depois de pegos, a chave que um jogador pega vai para todos, e quem morre continua com as chaves | os do `-coop`, `p_mobj.c` e `g_game.c` |
| `-net` com `IP:porta` | mais de um jogador no mesmo IP. O `-net` é do original, a porta no endereço é nossa | `i_net.c` |
| `-deh` | mods com DeHackEd. A ideia vem de outros ports, o código é nosso | `d_deh.c` |
| `-iwad` | escolhe o WAD do jogo. A ideia também vem de outros ports | `jogar.sh` |
| `-window`, `-fullscreen` | janela ou tela cheia | `jogar.sh`, `wsl.c` |

O Xephyr, o PulseAudio, o fluidsynth e os sons dele são programas de outros autores, instalados pelo
Ubuntu.

## Licença

GNU GPL v2, a mesma do código original: veja `DOOM/LICENSE.TXT`.
