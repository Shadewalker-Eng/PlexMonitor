@echo off
cd /d "%~dp0"
powershell.exe -NoProfile -Command "$v=(Get-Content -LiteralPath './version.json' -Raw | ConvertFrom-Json).version; & ('./bin/PlexMonitor-CYD-Bridge-'+$v+'.exe')"
pause
