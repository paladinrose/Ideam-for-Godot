param(
    [ValidateSet("editor-console", "editor", "scene", "headless-check")]
    [string]$Mode = "editor-console",
    [string]$Scene = "",
    [string]$Script = "res://addons/ideam_agent_bridge/headless_smoke_check.gd",
    [switch]$Verbose,
    [int]$EditorPort = 47777,
    [int]$RuntimePort = 47778
)

$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$exeDir = Join-Path $repoRoot "executable"
$projectDir = Join-Path $repoRoot "godot-project"
$logPath = Join-Path $repoRoot "godot_live.log"

if (-not (Test-Path $exeDir)) {
    Write-Error "Executable directory not found: $exeDir"
    exit 1
}

$useConsoleExe = ($Mode -ne "editor")
$exeCandidate = $null

if ($useConsoleExe) {
    $exeCandidate = Get-ChildItem -Path $exeDir -Filter "Godot_v4.7*_console.exe" -File |
        Sort-Object LastWriteTime -Descending |
        Select-Object -First 1
}

if (-not $exeCandidate) {
    $exeCandidate = Get-ChildItem -Path $exeDir -Filter "Godot_v4.7*.exe" -File |
        Where-Object { $useConsoleExe -or ($_.Name -notlike "*_console.exe") } |
        Sort-Object LastWriteTime -Descending |
        Select-Object -First 1
}

if (-not $exeCandidate) {
    Write-Error "No matching Godot 4.7 executable found in $exeDir"
    exit 1
}

$godotExe = $exeCandidate.FullName

$env:IDEAM_AGENT_BRIDGE_PORT = "$EditorPort"
$env:IDEAM_AGENT_RUNTIME_PORT = "$RuntimePort"

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$timestamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
$header = @(
    "=== Ideam Godot Session ($Mode) ==="
    "Timestamp: $timestamp"
    "Executable: $godotExe"
    "Project: $projectDir"
    "Bridge Ports: editor=$EditorPort runtime=$RuntimePort"
    "=========================================="
)
[System.IO.File]::WriteAllLines($logPath, $header, $utf8NoBom)

$godotArgs = New-Object System.Collections.Generic.List[string]
if ($Mode -eq "editor" -or $Mode -eq "editor-console") {
    $godotArgs.Add("--editor")
    $godotArgs.Add("--path")
    $godotArgs.Add($projectDir)
    if ($Verbose) {
        $godotArgs.Add("--verbose")
    }
} elseif ($Mode -eq "scene") {
    $godotArgs.Add("--path")
    $godotArgs.Add($projectDir)
    if ($Verbose) {
        $godotArgs.Add("--verbose")
    }
    if (-not [string]::IsNullOrWhiteSpace($Scene)) {
        $godotArgs.Add($Scene)
    }
} elseif ($Mode -eq "headless-check") {
    $godotArgs.Add("--headless")
    $godotArgs.Add("--path")
    $godotArgs.Add($projectDir)
    $godotArgs.Add("--script")
    $godotArgs.Add($Script)
    if ($Verbose) {
        $godotArgs.Add("--verbose")
    }
}

if ($Mode -eq "editor") {
    $godotArgs.Add("--log-file")
    $godotArgs.Add($logPath)
    Start-Process -FilePath $godotExe -ArgumentList $godotArgs.ToArray() -WorkingDirectory $projectDir
    Write-Output "Launched Godot Editor GUI ($godotExe); logging to $logPath"
    exit 0
}

$script:godotExit = 0
$prevErrorAction = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& {
    & $godotExe @($godotArgs.ToArray()) 2>&1
    $script:godotExit = $LASTEXITCODE
} | ForEach-Object {
    $line = $_.ToString()
    Write-Output $line
    [System.IO.File]::AppendAllText($logPath, $line + [Environment]::NewLine, $utf8NoBom)
}
$ErrorActionPreference = $prevErrorAction

exit $script:godotExit
