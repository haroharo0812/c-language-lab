@echo off
cd /d "%~dp0"
if not exist bin\CLangLab.exe call build.bat
start "" bin\CLangLab.exe
