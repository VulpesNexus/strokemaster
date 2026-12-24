# run-ai-fresh.ps1 - run tools\jsx\ai-*.jsx probes in a fresh, quietly launched Illustrator.
#
# Usage (Windows PowerShell 5.1):
#   powershell -NoProfile -File tools\run-ai-fresh.ps1 -OutDir <dir> -RunId sb -Script ai-stroke-behind-proof.jsx
#
# Each call starts its own Illustrator, so every probe gets a fresh process, and quits it again.
# It refuses when Illustrator is already running: that session was started by hand or by another
# session, and a probe must never close its documents or quit it.
#
# - Launch: CreateProcess with SW_SHOWNOACTIVATE, never Start-Process, which takes the focus.
# - Workspace: adobe-workspace-guard.ps1 Save before the launch and Restore after the quit, since
#   Illustrator saves the quietly launched window over the saved layout when it quits.
# - Crash prompt: after an earlier crash Illustrator starts on a "Launch Illustrator" prompt and
#   runs no script until it is answered; a posted BM_CLICK answers it without input or focus.
# - Arguments: the probe reads $.global.ISE_REGION_ARGS = {outDir, runId} plus -ArgJson's fields
#   (forward-slash paths); it is deleted after.
# - Later phases: -Script2 runs further probes, in order, in the same Illustrator, each after
#   -IdleSeconds of idle time, for what Illustrator does only between scripts (timers, deferred
#   redraws). Each result is appended after '|PHASE<n>|'. Each script run is one undo step, so a
#   script's app.undo() and a later app.redo() cannot test a user's undo and redo. Pass the list
#   from an in-process call (& tools\run-ai-fresh.ps1 ... -Script2 a.jsx,b.jsx): powershell -File
#   hands it over as one string, which the pattern refuses.
# - Result: the probe's raw return string goes to <OutDir>\<RunId>-host.txt, and is printed.
# - Quit: every document left open belongs to this launch and is closed without saving, then
#   app.executeMenuCommand('quit'), which quits where Application.Quit sometimes does nothing.
#
# - Version: Illustrator 2026, or 2027 with -Year 2027. The scripts that call this one do not pass it
#   on, so ISE_ILLUSTRATOR_YEAR sets it for all of them.
#
# Pure ASCII: this file is read in the system codepage.
param(
    [Parameter(Mandatory = $true)][string]$OutDir,
    [Parameter(Mandatory = $true)][ValidatePattern('^[A-Za-z0-9][A-Za-z0-9_-]{0,63}$')][string]$RunId,
    [Parameter(Mandatory = $true)][ValidatePattern('^ai-[A-Za-z0-9_-]+\.jsx$')][string]$Script,
    # Further probe arguments, merged into ISE_REGION_ARGS beside outDir and runId.
    [string]$ArgJson = '{}',
    [ValidatePattern('^ai-[A-Za-z0-9_-]+\.jsx$')][string[]]$Script2 = @(),
    [ValidateRange(0, 600)][int]$IdleSeconds = 5,
    [ValidateSet(2026, 2027)][int]$Year = $(if ($env:ISE_ILLUSTRATOR_YEAR) { [int]$env:ISE_ILLUSTRATOR_YEAR } else { 2026 }),
    [string]$Exe = (Join-Path $env:ProgramFiles "Adobe\Adobe Illustrator $Year\Support Files\Contents\Windows\Illustrator.exe"),
    # The versioned ProgID: since Illustrator 2025 was installed beside 2026, the plain
    # Illustrator.Application names 2025, which starts a second Illustrator instead of attaching.
    # Illustrator 2026 is version 30, 2027 is 31.
    [string]$ProgId = "Illustrator.Application.$($Year - 1996)",
    [int]$ReadySeconds = 240,
    [int]$QuitSeconds = 120
)
$ErrorActionPreference = 'Stop'
if ($PSVersionTable.PSEdition -ne 'Desktop') { throw 'Run with Windows PowerShell 5.1 (powershell.exe).' }

$target = Join-Path (Join-Path $PSScriptRoot 'jsx') $Script
if (-not (Test-Path -LiteralPath $target -PathType Leaf)) { throw "probe not found: $target" }
$later = @($Script2 | ForEach-Object { Join-Path (Join-Path $PSScriptRoot 'jsx') $_ })
foreach ($path in $later) { if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "probe not found: $path" } }
if (-not (Test-Path -LiteralPath $Exe -PathType Leaf)) { throw "Illustrator not found: $Exe" }
$out = (Resolve-Path -LiteralPath $OutDir).ProviderPath
$resultFile = Join-Path $out ($RunId + '-host.txt')
if (Test-Path -LiteralPath $resultFile) { throw "refusing to overwrite $resultFile" }
# Parsed before any launch. Windows PowerShell strips the double quotes from a JSON argument
# passed through powershell -File, so pass -ArgJson from an in-process call (& script.ps1).
try { $extraArgs = $ArgJson | ConvertFrom-Json } catch { throw ('-ArgJson is not valid JSON: ' + $_.Exception.Message) }
if (Get-Process Illustrator -ErrorAction SilentlyContinue) {
    throw 'Illustrator is already running; this runner only drives an instance it launched itself.'
}
$prefs = Get-ChildItem -LiteralPath (Join-Path $env:APPDATA "Adobe\Adobe Illustrator $($Year - 1996) Settings") -Recurse -Filter 'Adobe Illustrator Prefs' -ErrorAction SilentlyContinue |
    Select-Object -First 1 -ExpandProperty FullName
$prefsCopy = Join-Path $env:TEMP ('ise-ai-prefs-' + $RunId + '.bak')
$guard = Join-Path $PSScriptRoot '..\..\.workspace\tools\adobe-workspace-guard.ps1'
$hasGuard = Test-Path -LiteralPath $guard

if (-not ('SmAiLaunch' -as [type])) {
    Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class SmAiLaunch {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct STARTUPINFO { public int cb; public string lpReserved, lpDesktop, lpTitle; public int dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags; public short wShowWindow, cbReserved2; public IntPtr lpReserved2, hStdInput, hStdOutput, hStdError; }
    [StructLayout(LayoutKind.Sequential)]
    struct PROCESS_INFORMATION { public IntPtr hProcess, hThread; public int dwProcessId, dwThreadId; }
    delegate bool EnumProc(IntPtr hwnd, IntPtr lParam);
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern bool CreateProcessW(string app, string cmd, IntPtr pa, IntPtr ta, bool inherit, int flags, IntPtr env, string dir, ref STARTUPINFO si, out PROCESS_INFORMATION pi);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr lParam);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr parent, EnumProc cb, IntPtr lParam);
    [DllImport("user32.dll")] static extern int GetWindowThreadProcessId(IntPtr hwnd, out int pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr hwnd, StringBuilder text, int size);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr hwnd, int msg, IntPtr wParam, IntPtr lParam);

    // STARTF_USESHOWWINDOW with SW_SHOWNOACTIVATE. Returns the process id, or the negated Win32 error.
    public static int Start(string exe, string dir) {
        var si = new STARTUPINFO();
        si.cb = Marshal.SizeOf(si);
        si.dwFlags = 1;
        si.wShowWindow = 4;
        PROCESS_INFORMATION pi;
        if (!CreateProcessW(exe, "\"" + exe + "\"", IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, dir, ref si, out pi))
            return -Marshal.GetLastWin32Error();
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return pi.dwProcessId;
    }

    // Posts BM_CLICK to the crash prompt's "Launch Illustrator" button.
    public static bool AnswerCrashPrompt(int pid) {
        bool clicked = false;
        EnumWindows((top, unused) => {
            int owner;
            GetWindowThreadProcessId(top, out owner);
            if (owner != pid) return true;
            EnumChildWindows(top, (child, unused2) => {
                var text = new StringBuilder(128);
                GetWindowTextW(child, text, text.Capacity);
                if (text.ToString() != "&Launch Illustrator") return true;
                PostMessageW(child, 0x00F5, IntPtr.Zero, IntPtr.Zero);
                clicked = true;
                return false;
            }, IntPtr.Zero);
            return !clicked;
        }, IntPtr.Zero);
        return clicked;
    }
}
"@
}

function Get-Host-Ai { [Runtime.InteropServices.Marshal]::GetActiveObject($ProgId) }

$launched = 0
$saved = $false
$failure = $null
try {
    if ($hasGuard) { & $guard Save -App Illustrator | Out-Null; $saved = $true }
    # Illustrator files every new document in its preferences' recent sizes (File > New), and
    # writes the file at quit; scripted documents filled that list (2026-10-15). The
    # preferences are copied before the launch and put back after the quit.
    if ($prefs -and (Test-Path -LiteralPath $prefs)) { Copy-Item -LiteralPath $prefs -Destination $prefsCopy -Force }
    $launched = [SmAiLaunch]::Start($Exe, (Split-Path -Parent $Exe))
    if ($launched -le 0) { throw ('Illustrator could not be started: Win32 error {0}.' -f (-$launched)) }

    # GetActiveObject answers before Illustrator will run a script, so wait for a script to run.
    $ai = $null
    $deadline = (Get-Date).AddSeconds($ReadySeconds)
    while (-not $ai -and (Get-Date) -lt $deadline) {
        try {
            $candidate = Get-Host-Ai
            $null = $candidate.DoJavaScript('app.documents.length + "";')
            $ai = $candidate
        } catch {
            [SmAiLaunch]::AnswerCrashPrompt($launched) | Out-Null
            Start-Sleep -Seconds 3
        }
    }
    if (-not $ai) { throw 'Illustrator started but never became ready to run a script.' }
    $version = [string]$ai.DoJavaScript('app.version + "";')

    $probeTable = [ordered]@{}
    $extraArgs.PSObject.Properties | ForEach-Object { $probeTable[$_.Name] = $_.Value }
    $probeTable['outDir'] = ($out -replace '\\', '/')
    $probeTable['runId'] = $RunId
    $probeArgs = $probeTable | ConvertTo-Json -Compress
    function Get-ProbeJs([string]$path) {
        $literal = ConvertTo-Json -InputObject ($path -replace '\\', '/') -Compress
        return '(function(){var had=Object.prototype.hasOwnProperty.call($.global,"ISE_REGION_ARGS"),previous=$.global.ISE_REGION_ARGS;' +
               'try{$.global.ISE_REGION_ARGS=' + $probeArgs + ';return String($.evalFile(new File(' + $literal + ')));}' +
               'catch(e){return "WRAPPER ERROR "+e.message+" line "+e.line;}' +
               'finally{if(had){$.global.ISE_REGION_ARGS=previous;}else{delete $.global.ISE_REGION_ARGS;}}})();'
    }
    # Written after every phase, so a later phase's failure keeps the earlier results.
    $raw = 'host=' + $version + '|' + [string]$ai.DoJavaScript((Get-ProbeJs $target))
    [IO.File]::WriteAllText($resultFile, $raw, (New-Object Text.UTF8Encoding($false)))
    $phase = 1
    foreach ($next in $later) {
        Start-Sleep -Seconds $IdleSeconds
        $phase++
        $raw = $raw + '|PHASE' + $phase + '|' + [string]$ai.DoJavaScript((Get-ProbeJs $next))
        [IO.File]::WriteAllText($resultFile, $raw, (New-Object Text.UTF8Encoding($false)))
    }
    Write-Output $raw
} catch {
    $failure = $_
} finally {
    if ($launched -gt 0) {
        $process = Get-Process -Id $launched -ErrorAction SilentlyContinue
        if ($process) {
            try {
                $ai = Get-Host-Ai
                $null = $ai.DoJavaScript('while (app.documents.length) app.documents[0].close(SaveOptions.DONOTSAVECHANGES); app.executeMenuCommand("quit"); "";')
            } catch {}
            if (-not $process.WaitForExit($QuitSeconds * 1000)) {
                $failure = [string]$failure + ' Illustrator did not quit; it is left running and the workspace snapshot pending.'
            }
        }
        if (-not (Get-Process -Id $launched -ErrorAction SilentlyContinue) -and $prefs -and (Test-Path -LiteralPath $prefsCopy)) {
            Copy-Item -LiteralPath $prefsCopy -Destination $prefs -Force
            Remove-Item -LiteralPath $prefsCopy -Force
        }
        if ($hasGuard -and -not (Get-Process -Id $launched -ErrorAction SilentlyContinue)) {
            & $guard Restore -App Illustrator | Out-Null
        }
    } else {
        # Never started, so nothing changed: no snapshot and no copy of the preferences stay behind.
        if (Test-Path -LiteralPath $prefsCopy) { Remove-Item -LiteralPath $prefsCopy -Force }
        if ($saved) { & $guard Restore -App Illustrator | Out-Null }
    }
}
if ($failure) { Write-Error ('run-ai-fresh failed: ' + [string]$failure); exit 1 }
