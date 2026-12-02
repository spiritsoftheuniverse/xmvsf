param(
    [string]$Donor = 'F:\dev\FBNeo'
)
$ErrorActionPreference = 'Stop'
$destination = Join-Path $PSScriptRoot 'FBNeo'
if (-not (Test-Path -LiteralPath (Join-Path $Donor 'src'))) {
    throw "FBNeo source checkout not found: $Donor"
}
$tracked = @(git -C $Donor -c core.quotepath=false ls-files)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -eq 0) {
    throw "Cannot enumerate tracked FBNeo source files at $Donor"
}
# Copy source/build inputs from the working checkout, not ROMs, saves,
# executables, or its Git metadata. Preserve local tracked donor edits.
$count = 0
foreach ($relative in $tracked) {
    if ($relative -notmatch '^(src/|dep/|deps/|dependencies/|projectfiles/|scripts/|tools/|build/|docs/|makefile[^/]*$|CMakeLists\.txt$|CMakePresets\.json$|README[^/]*$|LICENSE[^/]*$|COPYING[^/]*$)') { continue }
    if ($relative -match '(?i)(^|/)(roms|savestates|nvram|screenshots|obj|\.git|\.github)/|\.(zip|7z|exe|dll|o|obj|pdb|log|xmr|fs)$') { continue }
    $source = Join-Path $Donor $relative
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { continue }
    $target = Join-Path $destination $relative
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
    Copy-Item -LiteralPath $source -Destination $target -Force
    $count++
}
if (-not (Test-Path -LiteralPath (Join-Path $destination 'src\burn\drv\capcom\d_cps1.cpp'))) {
    throw "CPS-1 driver missing after copy; inspect donor checkout."
}
Write-Host "Copied $count tracked FBNeo source/build files to $destination"
git -C $Donor rev-parse HEAD
