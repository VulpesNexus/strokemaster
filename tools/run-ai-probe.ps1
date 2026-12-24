# Attach-only Illustrator probe runner. Never launch a second Illustrator instance.
# Invoke with Windows PowerShell 5.1: powershell -NoProfile -File tools\run-ai-probe.ps1.
# Illustrator 2026 (version 30), or 2027 (31) with -Year 2027 or ISE_ILLUSTRATOR_YEAR.
param([string]$Script = 'ai-probe-outline-dom.jsx', [string]$ArgJson = '{}', [string]$Output = '',
    [ValidateSet(2026, 2027)][int]$Year = $(if ($env:ISE_ILLUSTRATOR_YEAR) { [int]$env:ISE_ILLUSTRATOR_YEAR } else { 2026 }))
$ErrorActionPreference = 'Stop'
if ($PSVersionTable.PSEdition -ne 'Desktop') { throw 'Run this file using Windows PowerShell 5.1 (powershell.exe).' }
$null = $ArgJson | ConvertFrom-Json
$target = Join-Path (Join-Path $PSScriptRoot 'jsx') $Script
if (-not (Test-Path -LiteralPath $target -PathType Leaf)) { throw 'Probe script does not exist.' }
$literal = ConvertTo-Json -InputObject ($target -replace '\\', '/') -Compress
$ai = [Runtime.InteropServices.Marshal]::GetActiveObject("Illustrator.Application.$($Year - 1996)")
$js = 'var __iseResult; $.global.ISE_AI_ARGS=' + $ArgJson + '; try { __iseResult=$.evalFile(new File(' + $literal + ')); } finally { delete $.global.ISE_AI_ARGS; } __iseResult;'
$result = [string]$ai.DoJavaScript($js)
if (-not $result) { throw 'Illustrator returned no result; probe status is unknown.' }
if ($Output) {
    [System.IO.File]::WriteAllText($Output, $result, (New-Object System.Text.UTF8Encoding($false)))
}
Write-Output $result
$record = $result | ConvertFrom-Json
if ($record.passed -ne $true) { throw 'Probe failed or did not certify its checks; inspect the result.' }
