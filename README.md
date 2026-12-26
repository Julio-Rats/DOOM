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

## O que é original, o que mudou e o que é nosso

Comparação com o [código da id Software](https://github.com/id-Software/DOOM), sem contar espaços e
comentários. Nenhum dos 165 arquivos originais foi apagado:

| Situação | Arquivos |
|---|---|
| Original, idêntico | 18 |
| Original, só reformatado com o `.clang-format` (o código é o mesmo) | 97 |
| Original, modificado | 50 |
| Novo, dentro de `DOOM/` | 2 |
| Novo, na raiz | os da tabela [Implementação nossa](#implementação-nossa), mais os guias |

### O que ficou como original

- **Regras do jogo:** as tabelas de inimigos, armas e itens (`info.c`, `d_items.c`), portas, elevadores,
  pisos, luzes e teletransporte. Nos arquivos de inimigos, tiros e colisão (`p_*.c`) entraram só
  correções e a leitura do `.deh`.
- **Base:** memória (`z_zone.c`), matemática (`m_fixed.c`, `tables.c`), números aleatórios
  (`m_random.c`) e carregamento das fases (`p_setup.c`).
- **Rede:** `i_net.c`, `ipx/` e `sersrc/`. Não testamos o jogo em rede, e `ipx/` e `sersrc/` são
  programas para DOS, que não são usados aqui.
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
| Rede | aceita `IP:porta`, para mais de um jogador no mesmo IP, e a opção `-coop` | `i_net.c`, `d_net.c`, `d_main.c`, `doomstat.h`, `p_inter.c` |
| Defeitos de 1997 | saves, códigos `idclev` e `idmus`, F1, quedas do jogo e uso do processador | `d_main.c`, `d_net.c`, `dstrings.c`, `g_game.c`, `hu_stuff.c`, `info.c`, `info.h`, `m_menu.c`, `m_misc.c`, `p_enemy.c`, `p_floor.c`, `p_mobj.c`, `p_saveg.c`, `p_sight.c`, `r_bsp.c`, `r_main.c`, `st_stuff.c`, `w_wad.c`, `wi_stuff.c` |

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

O Xephyr, o PulseAudio, o fluidsynth e os sons dele são programas de outros autores, instalados pelo
Ubuntu.

## Licença

GNU GPL v2, a mesma do código original: veja `DOOM/LICENSE.TXT`.
