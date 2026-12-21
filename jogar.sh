#!/bin/bash
# Abre o DOOM original no WSL. Uso: ./jogar.sh [opcoes do doom], ex.: ./jogar.sh -warp 1 -skill 4
wads="${DOOMWADDIR:-/mnt/c/DOOM - so nas ferias}"

# Sensibilidade do mouse, em %: menor = camera mais lenta
# (o menu do jogo ajusta em cima deste valor)
export DOOM_MOUSE_SENS="${DOOM_MOUSE_SENS:-40}"

cd "$(dirname "$0")/DOOM/linuxdoom-1.10" || exit 1

# Compila o que faltar (LD_PRELOAD nao aceita espacos: use caminho relativo)
make >/dev/null 2>&1 || { echo "Erro ao compilar: rode 'make' em $PWD"; exit 1; }
lib=../../wsl
[ $lib.so -nt $lib.c ] || gcc -m32 -shared -fPIC -Wall $lib.c -o $lib.so -lXext -lX11 -ldl || exit 1

# O jogo le os WADs e o servidor de som da mesma pasta, que nao pode ter espacos
# no caminho: usa uma pasta de atalhos
export DOOMWADDIR="${XDG_CACHE_HOME:-$HOME/.cache}/doom-wsl"
mkdir -p "$DOOMWADDIR"
rm -f "$DOOMWADDIR"/*.wad "$DOOMWADDIR"/{snd,mus}server
for wad in doom2f doom2 plutonia tnt doomu doom doom1; do
    [ -f "$wads/$wad.wad" ] && ln -s "$(realpath "$wads/$wad.wad")" "$DOOMWADDIR/$wad.wad"
done
ls "$DOOMWADDIR"/*.wad >/dev/null 2>&1 ||
    { echo "Nenhum WAD em '$wads': use DOOMWADDIR=/pasta/do/wad ./jogar.sh"; exit 1; }

# O baixo detalhe (F5 ou Graphic Detail no menu) nao funciona no jogo original e
# quebra a imagem na proxima abertura: volta sempre para o detalhe alto
[ -f ~/.doomrc ] && sed -i -E 's/^(detaillevel[[:space:]]+)1/\10/' ~/.doomrc

# Som: servidor original (sndserv) com a saida no PulseAudio. So liga se o audio
# responder, porque o jogo fecha se o servidor de som cair.
server=../sndserv/linux
if ! pactl info >/dev/null 2>&1; then
    echo "Sem som: instale com 'sudo apt install pulseaudio-utils' ou verifique o audio"
elif mkdir -p $server && make -C ../sndserv \
        CFLAGS="-O -w -m32 -std=gnu89 -include errno.h -DNORMALUNIX -DLINUX" >/dev/null 2>&1 &&
    { [ "$DOOMWADDIR/som.so" -nt ../../som_wsl.c ] ||
      gcc -m32 -shared -fPIC -Wall ../../som_wsl.c -o "$DOOMWADDIR/som.so" -ldl; }; then
    cat > "$DOOMWADDIR/sndserver" <<FIM
#!/bin/sh
exec 3<&-
LD_PRELOAD="$DOOMWADDIR/som.so" exec "$(realpath $server)/sndserver" "\$@"
FIM
    chmod +x "$DOOMWADDIR/sndserver"
    # No WSL, os efeitos vao direto para o Windows (som_win.cs), sem o atraso do
    # audio do WSL. Sem o powershell.exe, saem pelo pacat.
    command -v powershell.exe >/dev/null && export DOOM_SOM_WIN="$(wslpath -w ../../som_win.cs)"
else
    echo "Sem som: erro ao compilar o sndserv"
fi

# Musica: o jogo manda a musica ao musserver, que toca com a biblioteca do fluidsynth
for DOOM_SF2 in "$DOOM_SF2" /usr/share/sounds/sf2/{TimGM6mb,FluidR3_GM,default-GM}.sf2 ""; do
    [ -f "$DOOM_SF2" ] && break
done
export DOOM_SF2
if ! command -v fluidsynth >/dev/null || [ -z "$DOOM_SF2" ]; then
    echo "Sem musica: instale com 'sudo apt install --no-install-recommends fluidsynth timgm6mb-soundfont'"
elif pactl info >/dev/null 2>&1; then
    gcc -O2 -Wall ../../musica_wsl.c -o "$DOOMWADDIR/musserver" -l:libfluidsynth.so.3 || echo "Sem musica: erro ao compilar"
fi

# Prende o mouse na janela, pelo Windows (clique captura, trocar de janela solta)
command -v powershell.exe >/dev/null && exec 3< <(exec powershell.exe -NoProfile -Command \
    "Add-Type -Path '$(wslpath -w ../../mouse_win.cs)'; [DoomMouse]::Run()" 2>/dev/null </dev/null)

# O jogo exige uma tela de 256 cores: o Xephyr fornece uma dentro de uma janela
host=$DISPLAY
Xephyr :2 -ac -resizeable -screen 960x600x8 -title DOOM >/dev/null 2>&1 3<&- &
xephyr=$!
trap 'kill $xephyr 2>/dev/null' EXIT
for _ in $(seq 100); do grep -q 'X11-unix/X2$' /proc/net/unix && break; sleep 0.1; done

DOOM_MOUSE_FD=$([ -e /dev/fd/3 ] && echo 3 || echo -1) DOOM_HOST_DISPLAY=$host LD_PRELOAD=$lib.so DISPLAY=:2 ${DOOM_BIN:-./linux/linuxxdoom} -grabmouse "$@"
