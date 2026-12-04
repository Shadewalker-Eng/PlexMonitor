param([string]$Executable)
$ErrorActionPreference='Stop'
if(!$Executable) {
    $version=(Get-Content -LiteralPath (Join-Path $PSScriptRoot '../version.json') -Raw | ConvertFrom-Json).version
    $Executable=Join-Path $PSScriptRoot "../bin/PlexMonitor-CYD-Bridge-$version.exe"
}
$port=18787
$process=Start-Process -FilePath (Resolve-Path $Executable).Path -ArgumentList '--demo','--bind','127.0.0.1','--port',"$port" -WindowStyle Hidden -PassThru
try {
    $uri="http://127.0.0.1:$port/api/status"
    $ready=$false
    for($i=0;$i -lt 40;$i++) {
        try {$response=Invoke-WebRequest $uri -SkipHttpErrorCheck; if($response.StatusCode -eq 401){$ready=$true;break}} catch {}
        Start-Sleep -Milliseconds 250
    }
    if(!$ready){throw 'Bridge did not start with authentication enabled'}
    $headers=@{'X-Monitor-Key'=(Get-Content (Join-Path ([IO.Path]::GetTempPath()) 'PlexMonitor-CYD-Demo/bridge-key.txt') -Raw).Trim()}
    $response=Invoke-WebRequest $uri -Headers $headers
    $status=$response.Content | ConvertFrom-Json
    if(!$status.online -or $status.sessionCount -ne 2 -or $status.sessions.Count -ne 2 -or $status.history.Count -ne 12 -or $status.localMbps -ne 12.4){throw 'Telemetry contract failed'}
    if($response.Content -match 'Token|Pairing|bridge-key'){throw 'Credentials leaked in telemetry'}
    $wrong=Invoke-WebRequest $uri -Headers @{'X-Monitor-Key'='incorrect'} -SkipHttpErrorCheck
    if($wrong.StatusCode -ne 401){throw 'Wrong key accepted'}
    $get=Invoke-WebRequest "http://127.0.0.1:$port/api/start" -Headers $headers -SkipHttpErrorCheck
    if($get.StatusCode -ne 405){throw 'Start allowed through GET'}
    $post=Invoke-RestMethod "http://127.0.0.1:$port/api/start" -Method Post -Headers $headers
    if($post.message -ne 'Demo: start simulated'){throw 'Demo start failed'}
    if($response.Headers['Cache-Control'] -notcontains 'no-store'){throw 'Telemetry is cacheable'}
    'PASS: status contract, missing/wrong keys, POST-only start, simulated start, cache control, and credential exclusion.'
} finally { if(!$process.HasExited){Stop-Process -Id $process.Id} }
