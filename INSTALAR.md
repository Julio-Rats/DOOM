# DOOM no Ubuntu (WSL): o que instalar

Usado aqui com o Ubuntu 26.04 no WSL 2.

## 1. Pacotes

No terminal do Ubuntu:

```bash
sudo dpkg --add-architecture i386
sudo apt update
sudo apt install --no-install-recommends \
    build-essential gcc-multilib \
    libx11-dev:i386 libxext-dev:i386 xserver-xephyr \
    pulseaudio-utils \
    fluidsynth timgm6mb-soundfont
```

A primeira linha é necessária porque o jogo é compilado em 32 bits.

| Pacote | Para que serve |
|---|---|
| `build-essential` | `gcc` e `make`, para compilar |
| `gcc-multilib` | compilar em 32 bits |
| `libx11-dev:i386`, `libxext-dev:i386` | janela do jogo |
| `xserver-xephyr` | tela de 256 cores, que o jogo exige |
| `pulseaudio-utils` | efeitos sonoros e saída de áudio |
| `fluidsynth` | música |
| `timgm6mb-soundfont` | instrumentos da música |

Sem `pulseaudio-utils`, o jogo abre sem música no WSL e mudo no Ubuntu. Sem os dois últimos, abre sem música.

Para conferir:

```bash
for c in gcc make Xephyr pactl fluidsynth; do command -v $c || echo "falta: $c"; done
```

## 2. Arquivo WAD

As fases, imagens e sons ficam no WAD, que não vem com o código. Serve qualquer um destes, com o nome em minúsculas:
`doom1.wad`, `doom.wad`, `doomu.wad`, `doom2.wad`, `doom2f.wad`, `plutonia.wad`, `tnt.wad`.

Coloque o WAD nesta pasta, junto do `jogar.bat` e do `jogar.sh`. Se a variável `DOOMWADDIR` já
estiver definida, no Windows ou no Linux, vale a pasta dela. O script não cria nem altera essa
variável no seu sistema.

Para usar outra pasta só uma vez:

```bash
DOOMWADDIR=/pasta/do/wad ./jogar.sh
```

## 3. Jogar

- **Windows:** abra o `jogar.bat`. Ele espera que a distribuição do WSL se chame `Ubuntu` (confira com `wsl -l`).
- **Terminal do Ubuntu:** rode `./jogar.sh` nesta pasta.

O script compila o que faltar e abre o jogo em tela cheia. Para abrir em janela, use `-window`.
Para começar direto em uma fase: `./jogar.sh -warp 1 -skill 4`.

Para escolher o WAD, use `-iwad` com o caminho dele ou só o nome, se ele estiver na pasta dos WADs:

```
jogar.bat -iwad doomu
jogar.bat -iwad "C:\Jogos\doomu.wad"
./jogar.sh -iwad /pasta/doomu.wad -warp 1 3
```

Se o caminho tiver espaços, deixe entre aspas.

## 4. Linux sem WSL

O mesmo `jogar.sh` funciona, com os mesmos pacotes. O modo é escolhido sozinho:

| | WSL | Linux sem WSL |
|---|---|---|
| Mouse | `mouse_win.cs`, no Windows | o próprio `wsl.c` |
| Efeitos sonoros | `som_win.cs`, direto no Windows | `pacat` (PulseAudio ou PipeWire) |
| Música | `fluidsynth`, pelo áudio do WSL | `fluidsynth`, pelo `pacat` |

O WAD também fica nesta pasta, ou na do `DOOMWADDIR`.
O mouse fica preso na janela do jogo. Trocar de janela solta; voltar prende de novo.
Com o jogo em janela, abrir o menu (Esc) também solta, e fechar o menu prende.
Para forçar o modo do mouse: `DOOM_MOUSE_MODE=wsl` ou `DOOM_MOUSE_MODE=linux`.

Para levar a outro computador, copie esta pasta inteira ou clone este repositório e coloque o WAD.
O da id Software não serve, porque não tem as mudanças feitas aqui.
