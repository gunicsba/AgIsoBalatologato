@echo off
title Balatologato
cd /d "%~dp0"
set program=Balatologato.exe
if not exist %program% set program=build\Release\Balatologato.exe
%program% --interface 127.0.0.1:30004 --levels levels.txt %*
pause
