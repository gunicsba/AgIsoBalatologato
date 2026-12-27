@echo off
title Balatologato
cd /d "%~dp0"
build\Release\Balatologato.exe --interface 127.0.0.1:30004 --levels levels.txt %*
pause
