@echo off
rem Abre o DOOM no WSL. Aceita as mesmas opcoes do jogar.sh, ex.: jogar.bat -warp 1 -skill 4
rem Se o DOOMWADDIR estiver definido no Windows, passa para o WSL (/p converte o caminho)
setlocal
set "WSLENV=DOOMWADDIR/p:%WSLENV%"
wsl.exe -d Ubuntu --cd "%~dp0." --exec ./jogar.sh %*
if errorlevel 1 pause
