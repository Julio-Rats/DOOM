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

## O que foi feito

| Arquivo | Para que serve |
|---|---|
| `jogar.sh`, `jogar.bat` | compilam o que faltar e abrem o jogo |
| `wsl.c` | imagem ampliada para o tamanho da janela, mouse e tiro |
| `mouse_win.cs` | mouse no WSL, pelo lado do Windows |
| `som_wsl.c` | liga o servidor de som original ao PulseAudio |
| `som_win.cs` | efeitos sonoros direto no Windows, sem o atraso do áudio do WSL |
| `musica_wsl.c` | música do WAD tocada com a biblioteca do fluidsynth |

No código original (`DOOM/`) entraram as funções de música, que vieram vazias, o
alto detalhe em 640x400, o baixo detalhe (F5), mods com DeHackEd (`.deh`), mods que
trocam só algumas imagens, `-file` e `-deh` repetidos, a troca
de arma na rodinha do mouse e correções de defeitos. As mudanças estão marcadas:

```
grep -rn Julio-Rats DOOM
```

Os arquivos `.c` e `.h` foram formatados com o `.clang-format` da raiz, sem
mudar o código.

## Licença

GNU GPL v2, a mesma do código original: veja `DOOM/LICENSE.TXT`.
