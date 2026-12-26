#!/bin/bash
# Abre o DOOM original no WSL. Uso: ./jogar.sh [opcoes do doom], ex.: ./jogar.sh -warp 1 -skill 4
# Para escolher o WAD: ./jogar.sh -iwad doomu  ou  ./jogar.sh -iwad /pasta/doomu.wad
# Abre em tela cheia. Para abrir em janela: ./jogar.sh -window
# Mods: ./jogar.sh -file mod.wad  ou  ./jogar.sh -file mod.wad -deh mod.deh
# WADs: na pasta do DOOMWADDIR, se ele estiver definido, ou aqui, junto do jogar.sh
# Saves: na pasta saves, separados por WAD e mod
# Dois jogos no mesmo computador: veja "Multiplayer" no README.md
raiz=$(realpath "$(dirname "$0")")
nomes="doom2f doom2 plutonia tnt doomu doom doom1" # os unicos que o jogo reconhece

# -iwad: usa so este WAD, pelo caminho ou pelo nome na pasta dos WADs. O jogo nao
# conhece a opcao, entao ela sai da lista; o resto vai para o jogo
iwad=
args=()
mods=() # nomes dos arquivos dos mods, para separar os saves
export DOOM_FULLSCREEN=1 # quem faz e o wsl.c

# caminho do Windows (C:\pasta\x.wad ou .\x.wad) para o do Linux
caminho() {
    case "$1" in
        [A-Za-z]:*) wslpath -u "$1" ;;
        *) printf '%s\n' "${1//\\//}" ;;
    esac
}

wads=$raiz
[ -n "$DOOMWADDIR" ] && wads=$(realpath -m "$(caminho "$DOOMWADDIR")")

while [ $# -gt 0 ]; do
    if [ "$1" = -iwad ]; then
        [ -n "$2" ] || { echo "Falta o WAD: -iwad doomu ou -iwad /pasta/doomu.wad"; exit 1; }
        iwad=$(caminho "$2")
        shift
    elif [ "$1" = -fullscreen ]; then
        export DOOM_FULLSCREEN=1 # ja e o padrao
    elif [ "$1" = -window ]; then
        unset DOOM_FULLSCREEN
    else
        # WADs do -file e arquivos do -deh: caminho completo, porque o jogo abre em
        # outra pasta
        arg=$1
        if [[ ${1,,} == *.wad || ${1,,} == *.deh ]]; then
            arg=$(caminho "$1")
            [ -f "$arg" ] && arg=$(realpath "$arg") || { echo "Arquivo nao encontrado: $1"; exit 1; }
            mod=$(basename "${arg,,}")
            mods+=("${mod%.*}")
        fi
        # em rede, todos gravam o save ao mesmo tempo: cada jogador na sua pasta
        [[ $1 == -net && $2 == [2-4] ]] && mods+=("jogador$2")
        args+=("$arg")
    fi
    shift
done
if [ -n "$iwad" ]; then
    achou=
    for wad in "$iwad" "$iwad.wad" "$wads/$iwad" "$wads/$iwad.wad"; do
        [ -f "$wad" ] && { achou=$(realpath "$wad"); break; }
    done
    [ -n "$achou" ] || { echo "WAD nao encontrado: $iwad"; exit 1; }
    # o jogo sabe qual e a versao pelo nome do arquivo
    nome=$(basename "${wad,,}" .wad)
    [[ " $nomes " == *" $nome "* ]] ||
        { echo "O jogo nao reconhece '$nome.wad'. Nomes aceitos: $nomes (para mods, use -file)"; exit 1; }
fi

# Sensibilidade do mouse, em %: menor = camera mais lenta
# (o menu do jogo ajusta em cima deste valor)
export DOOM_MOUSE_SENS="${DOOM_MOUSE_SENS:-40}"

cd "$raiz/DOOM/linuxdoom-1.10" || exit 1

# Compila o que faltar (LD_PRELOAD nao aceita espacos: use caminho relativo)
make >/dev/null 2>&1 || { echo "Erro ao compilar: rode 'make' em $PWD"; exit 1; }
lib=../../wsl
[ $lib.so -nt $lib.c ] || gcc -m32 -shared -fPIC -Wall $lib.c -o $lib.so -lXext -lX11 -ldl || exit 1

# O jogo le os WADs e o servidor de som da mesma pasta, que nao pode ter espacos
# no caminho: usa uma pasta de atalhos. So o processo do jogo recebe esta pasta no
# DOOMWADDIR (ultima linha); o DOOMWADDIR de quem chamou nao muda
atalhos="${XDG_CACHE_HOME:-$HOME/.cache}/doom-wsl"
mkdir -p "$atalhos"
# Tela do Xephyr: a :2 ou, com outro jogo aberto, a proxima livre. O flock reserva a tela
# ate este jogo fechar. Do segundo jogo em diante, a pasta e o titulo da janela sao outros
titulo=DOOM
for tela in $(seq 2 9) ""; do
    [ -n "$tela" ] || { echo "Jogos demais abertos"; exit 1; }
    exec 9>"$atalhos/tela$tela"
    flock -n 9 && ! grep -q "X11-unix/X$tela\$" /proc/net/unix && break
done
[ $tela = 2 ] || { titulo="DOOM $tela"; atalhos=$atalhos/$tela; mkdir -p "$atalhos"; }
rm -f "$atalhos"/*.wad "$atalhos"/{snd,mus}server
if [ -n "$iwad" ]; then
    ln -s "$achou" "$atalhos/$nome.wad"
else
    for wad in $nomes; do
        [ -f "$wads/$wad.wad" ] && ln -s "$(realpath "$wads/$wad.wad")" "$atalhos/$wad.wad"
    done
fi
ls "$atalhos"/*.wad >/dev/null 2>&1 ||
    { echo "Nenhum WAD em '$wads': coloque o WAD nessa pasta, defina o DOOMWADDIR ou use -iwad"; exit 1; }

# Som: servidor original (sndserv). No WSL, os efeitos vao direto para o Windows
# (som_win.cs), sem o atraso do audio do WSL, e tocam mesmo se o PulseAudio travar.
# Sem o powershell.exe, saem pelo pacat. A musica sempre sai pelo PulseAudio.
server=../sndserv/linux
som_win=
command -v powershell.exe >/dev/null && som_win=$(wslpath -w ../../som_win.cs)
# Com o WSL recem-ligado, o audio demora alguns segundos para responder: espera ate 10
audio=
SECONDS=0
if command -v pactl >/dev/null; then
    for _ in $(seq 20); do
        timeout 2 pactl info >/dev/null 2>&1 && { audio=1; break; }
        [ $SECONDS -ge 10 ] && break
        sleep 0.5
    done
fi
if [ -z "$audio" ]; then
    [ -n "$som_win" ] && falta="Sem musica" || falta="Sem som"
    if ! command -v pactl >/dev/null; then
        echo "$falta: instale com 'sudo apt install pulseaudio-utils'"
    elif [ -n "$som_win" ]; then
        echo "$falta: o audio do WSL nao responde. Para voltar, feche o jogo e rode 'wsl --shutdown' no PowerShell"
    else
        echo "$falta: o PulseAudio ou PipeWire nao responde"
    fi
fi
if [ -z "$audio$som_win" ]; then
    : # nao ha por onde tocar os efeitos
elif mkdir -p $server && make -C ../sndserv \
        CFLAGS="-O -w -m32 -std=gnu89 -include errno.h -DNORMALUNIX -DLINUX" >/dev/null 2>&1 &&
    { [ "$atalhos/som.so" -nt ../../som_wsl.c ] ||
      gcc -m32 -shared -fPIC -Wall ../../som_wsl.c -o "$atalhos/som.so" -ldl; }; then
    cat > "$atalhos/sndserver" <<FIM
#!/bin/sh
exec 3<&- 4>&- 9>&-
LD_PRELOAD="$atalhos/som.so" exec "$(realpath $server)/sndserver" "\$@"
FIM
    chmod +x "$atalhos/sndserver"
    [ -n "$som_win" ] && export DOOM_SOM_WIN="$som_win"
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
elif [ -n "$audio" ]; then
    gcc -O2 -Wall ../../musica_wsl.c -o "$atalhos/musserver" -l:libfluidsynth.so.3 || echo "Sem musica: erro ao compilar"
fi

# Prende o mouse na janela, pelo Windows (trocar de janela ou abrir o menu solta).
# O jogo le os movimentos no 3 e avisa do menu no 4
if command -v powershell.exe >/dev/null; then
    coproc MOUSE { exec powershell.exe -NoProfile -NonInteractive -Command \
        "Add-Type -Path '$(wslpath -w ../../mouse_win.cs)'; [DoomMouse]::Run('$titulo')" 2>/dev/null 9>&-; }
    # abre pelo /dev/fd: com o <& o bash fecharia os dois ao abrir o jogo
    exec 3<"/dev/fd/${MOUSE[0]}" 4>"/dev/fd/${MOUSE[1]}"
    # fecha as copias do bash: so ficam o 3 e o 4
    eval "exec ${MOUSE[0]}<&- ${MOUSE[1]}>&-"
fi

# Saves: o jogo grava na pasta em que ele abre. Cada combinacao de WAD e mods tem a
# sua, como saves/doom2+drn+drn_mus, para um mod nao apagar o save de outro. A ordem
# dos arquivos nao importa, e mod.wad com mod.deh conta como um nome so.
# A pasta fica a dois niveis da raiz, como a do codigo: o caminho do wsl.so e o mesmo
jogo=$(realpath "${DOOM_BIN:-./linux/linuxxdoom}")
for base in $nomes; do [ -e "$atalhos/$base.wad" ] && break; done # o que o jogo vai usar
saves="$raiz/saves/$(printf '%s\n' "$base" "$([ ${#mods[@]} -gt 0 ] && printf '%s\n' "${mods[@]}" | sort -u)" | sed '/^$/d' | paste -sd+)"
mkdir -p "$saves" && cd "$saves" || exit 1

# O WSL recem-ligado passa alguns segundos com um monitor de tamanho 0x0, ate o Windows
# se conectar. Abrir em tela cheia antes disso pode derrubar as janelas do WSL, e o jogo
# fecha com "X connection to :2 broken". Espera ate 15 segundos pela conexao
wslg=/mnt/wslg/weston.log
if [ -r $wslg ]; then
    for _ in $(seq 75); do grep -q 'Translated workarea' $wslg && break; sleep 0.2; done
fi

# O jogo exige uma tela de 256 cores: o Xephyr fornece uma dentro de uma janela
host=$DISPLAY
# setpriv: se o jogar.sh for morto a forca, o trap nao roda e a janela ficaria aberta
setpriv --pdeathsig TERM Xephyr :$tela -ac -resizeable -screen 960x600x8 -title "$titulo" >/dev/null 2>&1 3<&- 4>&- 9>&- &
xephyr=$!
trap 'kill $xephyr 2>/dev/null' EXIT
for _ in $(seq 100); do grep -q "X11-unix/X$tela\$" /proc/net/unix && break; sleep 0.1; done

DOOMWADDIR=$atalhos DOOM_MOUSE_FD=$([ -e /dev/fd/3 ] && echo 3 || echo -1) DOOM_MENU_FD=$([ -e /dev/fd/4 ] && echo 4 || echo -1) DOOM_HOST_DISPLAY=$host LD_PRELOAD=$lib.so DISPLAY=:$tela DOOM_TITULO=$titulo "$jogo" -grabmouse "${args[@]}"
