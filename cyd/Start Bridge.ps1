$ErrorActionPreference='Stop'
$version=(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'version.json') -Raw | ConvertFrom-Json).version
& (Join-Path $PSScriptRoot "bin/PlexMonitor-CYD-Bridge-$version.exe")
