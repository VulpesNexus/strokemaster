# The runners that start or attach to InDesign and Illustrator: every one takes the year of the host
# (2026 or 2027) and hands it on, and run-ai-fresh.ps1 leaves nothing pending when Illustrator cannot be started.
# Starts no Adobe application: the launch is given a text file, in a temporary copy of the script
# beside a stand-in for the workspace guard. Exits 1 on the first failure. Pure ASCII.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$tools = Join-Path $root 'tools'
function Assert([bool]$ok, [string]$what) { if (-not $ok) { Write-Output "FAIL: $what"; exit 1 } }

foreach ($name in 'run-jsx.ps1', 'run-id-examples.ps1', 'run-id-review.ps1', 'run-id-tips.ps1', 'run-id-probe.ps1', 'cert-redraw.ps1',
                  'run-ai-fresh.ps1', 'run-ai-jsx.ps1', 'run-ai-probe.ps1') {
    $path = Join-Path $tools $name
    $errors = $null
    $ast = [System.Management.Automation.Language.Parser]::ParseFile($path, [ref]$null, [ref]$errors)
    Assert ($errors.Count -eq 0) "$name parses"
    Assert ('Year' -in @($ast.ParamBlock.Parameters | ForEach-Object { $_.Name.VariablePath.UserPath })) "$name takes -Year"
    $fixed = [regex]::Matches($ast.Extent.Text, 'InDesign\.Application\.20\d\d|Illustrator\.Application\.\d\d|Adobe (InDesign|Illustrator) 20\d\d\\|Illustrator \d\d Settings')
    Assert ($fixed.Count -eq 0) "$name names no fixed version"
    $calls = @($ast.FindAll({ param($n) $n -is [System.Management.Automation.Language.CommandAst] -and $n.CommandElements[0].Extent.Text -match 'run-jsx\.ps1' }, $true))
    Assert (@($calls | Where-Object { $_.Extent.Text -notmatch '-Year \$Year' }).Count -eq 0) "$name hands its year on to run-jsx.ps1"
}

# A COM call starts the program when none runs, so quitting must not begin with one.
foreach ($name in 'run-id-examples.ps1', 'run-id-review.ps1', 'run-id-tips.ps1') {
    $jobs = @([IO.File]::ReadAllLines((Join-Path $tools $name)) | Where-Object { $_ -match 'Start-Job .*New-Object -ComObject' })
    Assert ($jobs.Count -eq 1 -and $jobs[0] -match 'Start-Job \{ if \(-not \(Get-Process -Id \$using:launched ') "$name asks whether its InDesign still runs before it quits it"
}

if (Get-Process Illustrator -ErrorAction SilentlyContinue) {
    Write-Output 'host runners: versions passed; the failed launch was skipped, since Illustrator is running'
    exit 0
}
$work = Join-Path ([IO.Path]::GetTempPath()) ('sm-host-runners-' + [guid]::NewGuid().ToString('N'))
$kept = @{ APPDATA = $env:APPDATA; TEMP = $env:TEMP }
try {
    foreach ($d in 'repo\tools\jsx', '.workspace\tools', 'out', 'temp', 'appdata\Adobe\Adobe Illustrator 31 Settings\en_US') {
        New-Item -ItemType Directory -Force (Join-Path $work $d) | Out-Null
    }
    Copy-Item -LiteralPath (Join-Path $tools 'run-ai-fresh.ps1') -Destination (Join-Path $work 'repo\tools')
    Set-Content -LiteralPath (Join-Path $work 'repo\tools\jsx\ai-none.jsx') -Value '"";' -Encoding ascii
    Set-Content -LiteralPath (Join-Path $work 'appdata\Adobe\Adobe Illustrator 31 Settings\en_US\Adobe Illustrator Prefs') -Value 'prefs' -Encoding ascii
    Set-Content -LiteralPath (Join-Path $work 'not-a-program.exe') -Value 'text' -Encoding ascii
    Set-Content -LiteralPath (Join-Path $work '.workspace\tools\adobe-workspace-guard.ps1') -Encoding ascii -Value (
        'param([string]$Action, [string]$App) Add-Content -LiteralPath (Join-Path $PSScriptRoot "calls.txt") -Value "$Action $App"')
    $env:APPDATA = Join-Path $work 'appdata'
    $env:TEMP = Join-Path $work 'temp'
    $ErrorActionPreference = 'Continue'
    $said = (& powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $work 'repo\tools\run-ai-fresh.ps1') -OutDir (Join-Path $work 'out') `
        -RunId t -Script ai-none.jsx -Year 2027 -Exe (Join-Path $work 'not-a-program.exe') 2>&1 | Out-String) -replace '\s+', ' '
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    Assert ($code -eq 1) 'a launch that fails exits 1'
    Assert ($said -match 'run-ai-fresh failed: Illustrator could not be started') 'and says so, under the script''s own name'
    $calls = @(Get-Content -LiteralPath (Join-Path $work '.workspace\tools\calls.txt'))
    Assert (($calls -join ', ') -eq 'Save Illustrator, Restore Illustrator') 'the workspace snapshot is put back'
    Assert (@(Get-ChildItem -LiteralPath $env:TEMP -Filter 'ise-ai-prefs-*').Count -eq 0) 'no copy of the preferences stays'
} finally {
    $env:APPDATA = $kept.APPDATA
    $env:TEMP = $kept.TEMP
    if (Test-Path -LiteralPath $work) { [IO.Directory]::Delete($work, $true) }
}
Write-Output 'host runners: passed'
