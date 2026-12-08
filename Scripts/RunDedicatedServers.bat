@echo off
rem Starts one dedicated server per entry in $Servers of RunDedicatedServers.ps1 (8-player 7777/7778, 2v2 7779/7781, 1v1 7780/7782)
rem with that mode's BP GameMode, and restarts each one with the same mode when its match ends.
rem Place this file and RunDedicatedServers.ps1 next to Project_NFServer.exe.
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0RunDedicatedServers.ps1" %*
