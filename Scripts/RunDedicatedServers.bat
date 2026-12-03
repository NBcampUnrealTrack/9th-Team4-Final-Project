@echo off
rem Starts dedicated servers on 7777 and 7778 and restarts each one when its match ends.
rem Place this file and RunDedicatedServers.ps1 next to Project_NFServer.exe.
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0RunDedicatedServers.ps1" %*
