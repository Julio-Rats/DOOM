@echo off
rem Abre o DOOM no WSL. Aceita as mesmas opcoes do jogar.sh, ex.: jogar.bat -warp 1 -skill 4
wsl.exe -d Ubuntu --cd "%~dp0." --exec ./jogar.sh %*
if errorlevel 1 pause
