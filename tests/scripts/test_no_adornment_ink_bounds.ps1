# No global text adornment of the engine may report ink bounds of its own: InDesign then
# records the adornment's class with the composed text, and a saved document keeps the
# plugin's ID and name (docs/ROUTE_X_INDESIGN_22_2026-12-12.md). This reads the sources only;
# the certification's state scan is the check on real documents.
#   powershell -NoProfile -File tests\scripts\test_no_adornment_ink_bounds.ps1
# Pure ASCII: this file is read in the system codepage.
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$found = 0
$failed = 0
foreach ($file in Get-ChildItem -LiteralPath (Join-Path $repo 'plugin\source') -Filter *.cpp) {
    $lines = Get-Content -LiteralPath $file.FullName
    for ($i = 0; $i -lt $lines.Count; $i++) {
        if ($lines[$i] -notmatch 'GetHasInkBounds\s*\(\s*\)') { continue }
        # The definition and its body: this line and the few after it, up to the closing brace.
        $body = ($lines[$i..([Math]::Min($i + 6, $lines.Count - 1))] -join ' ')
        $body = $body.Substring(0, $body.IndexOf('}') + 1)
        $found++
        if ($body -match 'return\s+kFalse\s*;' -and $body -notmatch 'kTrue') {
            Write-Output ('PASS  {0}:{1}' -f $file.Name, ($i + 1))
        } else {
            $failed++
            Write-Output ('FAIL  {0}:{1} does not plainly return kFalse: {2}' -f $file.Name, ($i + 1), $body.Trim())
        }
    }
}
Write-Output ('{0} {1} checked, {2} failed' -f $found, $(if ($found -eq 1) { 'definition' } else { 'definitions' }), $failed)
if ($failed -or -not $found) { exit 1 }
