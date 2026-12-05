param(
    [ValidateSet("ideam_foundation", "ideam_spatial", "ideam_presentation", "ideam_runtime_sim", "ideam_worldgen", "ideam_narrative_ai")]
    [string]$Pack = "ideam_foundation",
    [int]$MaxErrorLines = 30
)

$logFile = ".scons_last_build.log"
$output = & scons platform=windows target=template_debug packs=$Pack build_docs=no fast_link=yes -j8 2>&1
$exitCode = $LASTEXITCODE
$output | Out-File -FilePath $logFile -Encoding utf8

if ($exitCode -eq 0) {
    Write-Output "BUILD SUCCEEDED: $Pack"
    exit 0
}

Write-Output "BUILD FAILED ($Pack) - showing first $MaxErrorLines error lines (full log: $logFile):"
$errors = $output | Select-String -Pattern "error C\d+|fatal error|error LNK\d+|scons: \*\*\*" -Context 0,1
if ($errors) {
    $errors | Select-Object -First $MaxErrorLines | ForEach-Object { $_.ToString() }
} else {
    $output | Select-Object -Last $MaxErrorLines
}
exit $exitCode