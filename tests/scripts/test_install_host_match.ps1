# The installer must refuse a plugin built for another InDesign (host-major.txt beside the
# build), and must treat a build with no record as an InDesign 2026 (21) plugin.
# Writes nothing outside build\_hostmatch-test, needs no elevation, and starts no host. Each
# InDesign that is not installed is skipped.
#   powershell -NoProfile -File tests\scripts\test_install_host_match.ps1
# Pure ASCII: this file is read in the system codepage.
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$installer = Join-Path $repo 'tools\install-indesign-plugin.ps1'
$variant = '_hostmatch-test'
$folder = Join-Path $repo ('build\' + $variant)
$hosts = @{ 21 = 'C:\Program Files\Adobe\Adobe InDesign 2026'; 22 = 'C:\Program Files\Adobe\Adobe InDesign 2027' }
$failed = 0
$ran = 0

function Invoke-Validate([string]$InDesign) {
    # The refusal arrives on the error stream, wrapped to the console width: keep going, and
    # compare with the line breaks folded.
    $ErrorActionPreference = 'Continue'
    $output = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $installer -Variant $variant -InDesign $InDesign -ValidateOnly 2>&1 | Out-String
    $output = $output -replace '\s+', ' '
    return [pscustomobject]@{ Accepted = ($output -match 'VALIDATED: nothing was written\.'); Refused = ($output -match 'it would not load there') }
}

try {
    New-Item -ItemType Directory -Force -Path (Join-Path $folder '(InDesignStrokeEngine Resources)') | Out-Null
    Set-Content -LiteralPath (Join-Path $folder 'InDesignStrokeEngine.pln') -Value 'not a plugin' -Encoding ASCII
    Set-Content -LiteralPath (Join-Path $folder '(InDesignStrokeEngine Resources)\placeholder.idrc') -Value 'x' -Encoding ASCII
    $record = Join-Path $folder 'host-major.txt'
    # record: the build's recorded InDesign ('' for none); target: the InDesign installed into.
    foreach ($case in @(@('', 21, $true), @('', 22, $false), @('21', 21, $true), @('21', 22, $false), @('22', 22, $true), @('22', 21, $false))) {
        $recorded, $target, $expected = $case
        if (-not (Test-Path -LiteralPath (Join-Path $hosts[$target] 'InDesign.exe'))) {
            Write-Output ("SKIP  record '{0}' into InDesign {1}: not installed" -f $recorded, $target)
            continue
        }
        if ($recorded) { Set-Content -LiteralPath $record -Value $recorded -Encoding ASCII }
        elseif (Test-Path -LiteralPath $record) { [IO.File]::Delete($record) }
        $result = Invoke-Validate $hosts[$target]
        $ok = if ($expected) { $result.Accepted -and -not $result.Refused } else { $result.Refused -and -not $result.Accepted }
        $ran++
        if (-not $ok) { $failed++ }
        Write-Output ("{0}  record '{1}' into InDesign {2}: expected {3}" -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $recorded, $target, $(if ($expected) { 'accepted' } else { 'refused' }))
    }
} finally {
    if ([IO.Directory]::Exists($folder)) { [IO.Directory]::Delete($folder, $true) }
}
Write-Output ("{0} {1} run, {2} failed" -f $ran, $(if ($ran -eq 1) { 'case' } else { 'cases' }), $failed)
if ($failed -or -not $ran) { exit 1 }
