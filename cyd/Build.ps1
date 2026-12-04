param([string]$DotNetPath='dotnet',[string]$PythonPath='python',[string]$Version)
$ErrorActionPreference='Stop'
$statePath=Join-Path $PSScriptRoot 'version.json'
$state=Get-Content -LiteralPath $statePath -Raw | ConvertFrom-Json
if(!$Version) { $previous=[version]$state.version; $Version=if($state.built){'{0}.{1}.{2}' -f $previous.Major,$previous.Minor,($previous.Build+1)}else{$state.version} }
if($Version -notmatch '^\d+\.\d+\.\d+$'){throw 'Use major.minor.patch'}
$publish=Join-Path $PSScriptRoot "bridge/bin/publish-$Version"
& $DotNetPath publish (Join-Path $PSScriptRoot 'bridge/PlexMonitor.CydBridge.csproj') -c Release --configfile (Join-Path $PSScriptRoot 'bridge/NuGet.Config') -p:Version=$Version "-p:AssemblyName=PlexMonitor-CYD-Bridge-$Version" -o $publish
if($LASTEXITCODE -ne 0){throw 'Bridge build failed'}
New-Item -ItemType Directory -Force (Join-Path $PSScriptRoot 'bin') | Out-Null
Copy-Item (Join-Path $publish "PlexMonitor-CYD-Bridge-$Version.exe") (Join-Path $PSScriptRoot "bin/PlexMonitor-CYD-Bridge-$Version.exe")
if(!$env:PLATFORMIO_CORE_DIR) {$env:PLATFORMIO_CORE_DIR=Join-Path $HOME '.platformio'}
Push-Location (Join-Path $PSScriptRoot 'firmware')
try {
    & $PythonPath -m platformio run
    if($LASTEXITCODE -ne 0){throw 'Firmware build failed'}
    & $PythonPath -m esptool --chip esp32 merge_bin --flash_mode dio --flash_freq 40m --flash_size 4MB -o (Join-Path $PSScriptRoot "bin/PlexMonitor-CYD-$Version-full.bin") 0x1000 .pio/build/cyd/bootloader.bin 0x8000 .pio/build/cyd/partitions.bin 0xe000 "$env:PLATFORMIO_CORE_DIR/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin" 0x10000 .pio/build/cyd/firmware.bin
    if($LASTEXITCODE -ne 0){throw 'Firmware merge failed; install esptool into the selected Python environment'}
} finally { Pop-Location }
Copy-Item (Join-Path $PSScriptRoot 'firmware/.pio/build/cyd/firmware.bin') (Join-Path $PSScriptRoot "bin/PlexMonitor-CYD-$Version-app.bin")
$deviceSettings=Join-Path $PSScriptRoot 'device-settings.json'
if(Test-Path -LiteralPath $deviceSettings) {
    & $PythonPath (Join-Path $PSScriptRoot 'Personalize.py') --template-dir (Join-Path $PSScriptRoot 'bin') --output-dir (Join-Path $PSScriptRoot 'bin') --settings $deviceSettings --version $Version
    if($LASTEXITCODE -ne 0){throw 'Local firmware personalization failed'}
}
@{version=$Version;built=$true} | ConvertTo-Json | Set-Content -LiteralPath $statePath -Encoding UTF8
