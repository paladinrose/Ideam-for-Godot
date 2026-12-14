param(
    [ValidateSet("all", "ideam_foundation", "ideam_spatial", "ideam_presentation", "ideam_runtime_sim", "ideam_worldgen", "ideam_narrative_ai")]
    [string]$Pack = "ideam_foundation",
    [ValidateSet("template_debug", "template_release")]
    [string]$Target = "template_debug",
    [switch]$BuildDocs,
    [switch]$StrictIEEE,
    [int]$MaxErrorLines = 30
)

$docsFlag = if ($BuildDocs -and $Target -eq "template_debug") { "yes" } else { "no" }
$fastLinkFlag = if ($Target -eq "template_release") { "no" } else { "yes" }
$strictIeeeFlag = if ($StrictIEEE) { "yes" } else { "no" }

$logFile = ".scons_last_build.log"
$output = & scons platform=windows target=$Target packs=$Pack build_docs=$docsFlag fast_link=$fastLinkFlag strict_ieee=$strictIeeeFlag -j8 2>&1
$exitCode = $LASTEXITCODE
$output | Out-File -FilePath $logFile -Encoding utf8

if ($exitCode -eq 0) {
    Write-Output "BUILD SUCCEEDED: $Pack ($Target, docs=$docsFlag)"
    exit 0
}

Write-Output "BUILD FAILED ($Pack, $Target, docs=$docsFlag) - showing first $MaxErrorLines error lines (full log: $logFile):"
$errors = $output | Select-String -Pattern "error C\d+|fatal error|error LNK\d+|scons: \*\*\*" -Context 0,1
if ($errors) {
    $errors | Select-Object -First $MaxErrorLines | ForEach-Object { $_.ToString() }
} else {
    $output | Select-Object -Last $MaxErrorLines
}
exit $exitCode