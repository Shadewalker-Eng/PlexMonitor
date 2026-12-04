param([Parameter(Mandatory)][string]$Port,[string]$PythonPath='python',[string]$Version)
$ErrorActionPreference='Stop'
if(!$Version){$Version=(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'version.json') -Raw | ConvertFrom-Json).version}
$image=Join-Path $PSScriptRoot "bin/PlexMonitor-CYD-$Version-full.bin"
if(!(Test-Path -LiteralPath $image)){throw "Firmware missing: $image"}
& $PythonPath -m esptool --chip esp32 --port $Port --baud 460800 --before default_reset --after hard_reset write_flash 0x0 $image
if($LASTEXITCODE -ne 0){throw 'Flash failed. Check COM port, cable, or hold BOOT during connection.'}
