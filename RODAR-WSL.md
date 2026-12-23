# Rodar o linuxdoom direto no WSL

Passo a passo manual, sem o `jogar.sh`, para o Ubuntu dentro do Windows (WSL 2).
Se o seu Ubuntu está instalado direto no computador, veja o [RODAR-LINUX.md](RODAR-LINUX.md).

O `./jogar.sh` faz tudo isto com um comando só. Este guia mostra o que acontece em cada etapa.
Rode tudo no mesmo terminal do Ubuntu, começando na raiz do projeto (a pasta do `jogar.sh`).

## O que fazer uma vez e o que fazer sempre

| Passo | Quando |
|---|---|
| 1. Instalar os pacotes | só uma vez |
| 2. Preparar a pasta do jogo | só uma vez, menos o `cd`, que é em todo terminal novo |
| 3. Compilar | só uma vez, ou quando o código mudar |
| 4. Abrir a tela | **toda vez** |
| 5. Configurar som, música e mouse | **uma vez por terminal** |
| 6. Ligar o mouse do Windows | **toda vez** |
| 7. Abrir o DOOM | **toda vez** |
| 8. Fechar tudo | **toda vez** |

Já fez a primeira vez? Vá direto para [Jogar de novo](#jogar-de-novo).

## 1. Instalar os pacotes (só uma vez)

```bash
sudo dpkg --add-architecture i386
```
Libera a instalação de bibliotecas de 32 bits. O jogo é de 1997 e só funciona compilado em 32 bits.

```bash
sudo apt update
```
Atualiza a lista de pacotes, agora com os de 32 bits.

```bash
sudo apt install --no-install-recommends build-essential gcc-multilib libx11-dev:i386 libxext-dev:i386 xserver-xephyr pulseaudio-utils fluidsynth timgm6mb-soundfont
```
Instala tudo de uma vez:

- `build-essential` e `gcc-multilib`: compilam o código, inclusive em 32 bits.
- `libx11-dev:i386` e `libxext-dev:i386`: abrem a janela do jogo.
- `xserver-xephyr`: cria a tela de 256 cores.
- `pulseaudio-utils`: traz o `pacat`, que toca o áudio.
- `fluidsynth` e `timgm6mb-soundfont`: tocam a música e trazem os instrumentos.

## 2. Preparar a pasta do jogo (só uma vez)

```bash
cd DOOM/linuxdoom-1.10
```
Entra na pasta do código, partindo da raiz do projeto. **Todos os comandos daqui para baixo rodam nela**, então repita este em todo terminal novo.

```bash
mkdir -p ~/doom-run
```
Cria a pasta onde o jogo procura o WAD e os servidores de som. Ela fica separada porque o caminho não pode ter espaços.

```bash
ln -sf "$(realpath ../../doom2.wad)" ~/doom-run/doom2.wad
```
Cria um atalho para o WAD, que tem as fases, as imagens e os sons. Aqui ele está na raiz do projeto. Para usar outro, troque o nome nos dois lugares. O jogo só reconhece estes nomes, em minúsculas: `doom1.wad`, `doom.wad`, `doomu.wad`, `doom2.wad`, `doom2f.wad`, `plutonia.wad`, `tnt.wad`. Deixe só um na pasta.

```bash
test -r ~/doom-run/doom2.wad && echo OK
```
Confere o atalho. Se não aparecer `OK`, ele está quebrado e o jogo fecha com `W_InitFiles: no files found`.

## 3. Compilar (só uma vez, ou quando o código mudar)

```bash
make
```
Compila o jogo e gera o `linux/linuxxdoom`.

```bash
gcc -m32 -shared -fPIC -Wall ../../wsl.c -o ../../wsl.so -lXext -lX11 -ldl
```
Compila a biblioteca que amplia a imagem, liga a tela cheia e cuida do mouse. Apesar do nome, ela serve para o WSL e para o Linux puro.

```bash
mkdir -p ../sndserv/linux
```
Cria a pasta onde o servidor de efeitos sonoros é compilado.

```bash
make -C ../sndserv CFLAGS="-O -w -m32 -std=gnu89 -include errno.h -DNORMALUNIX -DLINUX"
```
Compila o `sndserver`. As opções fazem o compilador atual aceitar o código antigo.

```bash
gcc -m32 -shared -fPIC -Wall ../../som_wsl.c -o ~/doom-run/som.so -ldl
```
Compila a ponte de som. O `sndserver` escreve em `/dev/dsp`, que não existe mais, e ela desvia o som para o áudio atual.

```bash
printf '#!/bin/sh\nexec 3<&- 4>&-\nLD_PRELOAD="%s" exec "%s" "$@"\n' "$HOME/doom-run/som.so" "$(realpath ../sndserv/linux/sndserver)" > ~/doom-run/sndserver
```
Cria um script pequeno que abre o `sndserver` já com a ponte de som.

```bash
chmod +x ~/doom-run/sndserver
```
Permite que o jogo execute esse script.

```bash
gcc -O2 -Wall ../../musica_wsl.c -o ~/doom-run/musserver -l:libfluidsynth.so.3
```
Compila o `musserver`, que toca a música.

### Para que servem os servidores

O jogo não toca som sozinho. Ele abre outros programas e manda os pedidos para eles:

| Servidor | O que faz | Sem ele |
|---|---|---|
| `Xephyr` | servidor de tela: mostra uma tela de 256 cores dentro de uma janela | o jogo não abre |
| `sndserver` | servidor de efeitos: tiros, portas, monstros | sem efeitos |
| `musserver` | servidor de música | sem música |

O jogo abre o `sndserver` e o `musserver` sozinho, se estiverem na pasta do `DOOMWADDIR`. O Xephyr você abre no passo 4.

## 4. Abrir a tela (toda vez)

```bash
Xephyr :2 -ac -resizeable -screen 960x600x8 -title DOOM >/dev/null 2>&1 &
```
Abre a janela onde o jogo aparece. O jogo exige 256 cores, e as telas atuais não têm esse modo.

- `:2`: número da tela, usado depois em `DISPLAY=:2`.
- `-ac`: deixa o jogo se conectar sem pedir autorização.
- `-resizeable`: permite mudar o tamanho da janela.
- `960x600x8`: tamanho inicial e 8 bits de cor, que são as 256 cores.
- `-title DOOM`: não mude, o código procura a janela por esse nome.
- `&`: deixa a tela aberta e libera o terminal.

```bash
xephyr=$!
```
Guarda o número desse processo, para fechar a tela no final.

## 5. Configurar som, música e mouse (uma vez por terminal)

Estas variáveis só valem no terminal em que foram digitadas.

```bash
export DOOMWADDIR=~/doom-run
```
Diz ao jogo onde estão o WAD, o `sndserver` e o `musserver`.

```bash
export DOOM_SF2=/usr/share/sounds/sf2/TimGM6mb.sf2
```
Diz ao `musserver` quais instrumentos usar. Sem isso, não há música.

```bash
export DOOM_HOST_DISPLAY=$DISPLAY
```
Guarda a sua tela de verdade, onde está a janela do Xephyr. A tela cheia e o mouse dependem disso.

```bash
export DOOM_MOUSE_SENS=40
```
Sensibilidade do mouse, em %. Número maior deixa a câmera mais rápida.

```bash
export DOOM_SOM_WIN="$(wslpath -w ../../som_win.cs)"
```
Só no WSL: manda os efeitos direto para o Windows, sem o atraso do áudio do WSL.

## 6. Ligar o mouse do Windows (toda vez)

Só no WSL. O Linux de dentro do WSL não consegue prender o ponteiro do Windows. Sem este passo,
a câmera gira sozinha quando o ponteiro para perto da borda da janela.

```bash
coproc MOUSE { exec powershell.exe -NoProfile -NonInteractive -Command "Add-Type -Path '$(wslpath -w ../../mouse_win.cs)'; [DoomMouse]::Run()" 2>/dev/null; }
```
Abre no Windows o `mouse_win.cs`, que prende o ponteiro no centro da janela e envia os movimentos.

```bash
exec 3<"/dev/fd/${MOUSE[0]}" 4>"/dev/fd/${MOUSE[1]}"
```
Cria dois canais: o 3 traz os movimentos do mouse, e o 4 avisa quando o menu abre, para soltar o mouse.

```bash
eval "exec ${MOUSE[0]}<&- ${MOUSE[1]}>&-"
```
Fecha as cópias que sobraram desses canais. Assim o programa do mouse termina quando o 3 e o 4 forem fechados.

## 7. Abrir o DOOM (toda vez)

Em janela:

```bash
DOOM_MOUSE_FD=3 DOOM_MENU_FD=4 LD_PRELOAD=../../wsl.so DISPLAY=:2 ./linux/linuxxdoom -grabmouse
```

Em tela cheia:

```bash
DOOM_MOUSE_FD=3 DOOM_MENU_FD=4 DOOM_FULLSCREEN=1 LD_PRELOAD=../../wsl.so DISPLAY=:2 ./linux/linuxxdoom -grabmouse
```

O que cada parte faz:

- `DOOM_FULLSCREEN=1`: abre em tela cheia. Sem ela, abre em janela.
- `LD_PRELOAD=../../wsl.so`: carrega a biblioteca da imagem e do mouse. O caminho é relativo porque não pode ter espaços.
- `DISPLAY=:2`: manda o jogo para a tela do Xephyr.
- `-grabmouse`: liga o mouse no jogo.
- `DOOM_MOUSE_FD=3` e `DOOM_MENU_FD=4`: dizem ao jogo quais são os canais do passo 6.

Para ir direto a uma fase, acrescente `-warp 1 -skill 4` no final.

Para abrir um mod, acrescente os arquivos dele, `.wad` no `-file` e `.deh` no `-deh`:

```bash
DOOM_MOUSE_FD=3 DOOM_MENU_FD=4 DOOM_FULLSCREEN=1 LD_PRELOAD=../../wsl.so DISPLAY=:2 ./linux/linuxxdoom -grabmouse -file ../../wads/mod.wad -deh ../../wads/mod.deh
```

Veja mais em [Mods com DeHackEd](PERSONALIZAR.md#mods-com-dehacked-deh).

## 8. Fechar tudo (toda vez)

```bash
exec 3<&- 4>&-
```
Fecha os canais, e o programa do mouse termina no Windows.

```bash
kill $xephyr
```
Fecha o Xephyr.

## Jogar de novo

**Em todo terminal novo**, na raiz do projeto:

```bash
cd DOOM/linuxdoom-1.10
export DOOMWADDIR=~/doom-run
export DOOM_SF2=/usr/share/sounds/sf2/TimGM6mb.sf2
export DOOM_HOST_DISPLAY=$DISPLAY
export DOOM_MOUSE_SENS=40
export DOOM_SOM_WIN="$(wslpath -w ../../som_win.cs)"
```

**Toda vez que for jogar**, nesta ordem:

```bash
Xephyr :2 -ac -resizeable -screen 960x600x8 -title DOOM >/dev/null 2>&1 &
xephyr=$!
coproc MOUSE { exec powershell.exe -NoProfile -NonInteractive -Command "Add-Type -Path '$(wslpath -w ../../mouse_win.cs)'; [DoomMouse]::Run()" 2>/dev/null; }
exec 3<"/dev/fd/${MOUSE[0]}" 4>"/dev/fd/${MOUSE[1]}"
eval "exec ${MOUSE[0]}<&- ${MOUSE[1]}>&-"
```

Abra o jogo. Em tela cheia:

```bash
DOOM_MOUSE_FD=3 DOOM_MENU_FD=4 DOOM_FULLSCREEN=1 LD_PRELOAD=../../wsl.so DISPLAY=:2 ./linux/linuxxdoom -grabmouse
```

Ou em janela:

```bash
DOOM_MOUSE_FD=3 DOOM_MENU_FD=4 LD_PRELOAD=../../wsl.so DISPLAY=:2 ./linux/linuxxdoom -grabmouse
```

**Depois de sair do jogo:**

```bash
exec 3<&- 4>&-
kill $xephyr
```

Não precisa instalar, refazer o atalho do WAD nem compilar de novo.
