@echo off
rem Starts only the 8-player (standard_8) dedicated servers on ports 7777/7778.
rem Place this file next to RunDedicatedServers.bat, RunDedicatedServers.ps1 and Project_NFServer.exe.
cd /d "%~dp0"
call "%~dp0RunDedicatedServers.bat" -Only standard_8
