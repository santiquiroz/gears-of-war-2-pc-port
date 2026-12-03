# Repeatable performance benchmark for gow2.exe. Runs one instance and records PresentMon and
# per-thread CPU measurements for menu or campaign chapter scenarios.
#
#   perf-bench.ps1 -OutDir out\perf\baseline
#   perf-bench.ps1 -OutDir out\perf\ch5 -Scenarios menu,ch5 -LoadSec 60 -MeasureSec 90
param(
    [Parameter(Mandatory)] [string]$OutDir,
    [string]$Label = 'run',
    [string]$Scenarios = 'menu,ch1,ch5,ch16',
    [string]$Common = '--fullscreen=true --resolution_scale=2 --gow2_frame_log=true --gow2_update_check=false --gow2_update_auto_install=false',
    [ValidateRange(0, 86400)] [int]$LoadSec = 45,
    [ValidateRange(0, 86400)] [int]$WarmSec = 15,
    [ValidateRange(1, 86400)] [int]$MeasureSec = 60,
    [string]$PresentMon = 'C:\personal\tools\presentmon\PresentMon-2.6.0-x64.exe',
    [switch]$NoIdleGate,
    [switch]$NoOllamaPause,
    [string]$Affinity = '',
    # A user\cache folder from an earlier run, so the measurement skips first-time shader compiles.
    [string]$SeedCache = '',
    # Another gow2.exe (for example an older release) instead of the one in the release build folder.
    [string]$Exe = ''
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not [IO.Path]::IsPathRooted($OutDir)) { $OutDir = Join-Path $root $OutDir }

$helper = Join-Path $PSScriptRoot 'coop-instances.ps1'
$gate = Join-Path $root 'out\idle-gate\wait-idle.ps1'
$report = Join-Path $root 'tools\perf_report.py'
$ollamaToggle = Join-Path $env:USERPROFILE '.claude\scripts\ollama-gpu-toggle.ps1'
$exitCode = 0
$ollamaPaused = $false
$script:presentMonMissingWarned = $false
$failure = $null
$chapterPattern = '^ch([1-9]|1[0-9]|2[0-9])$'
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)

Add-Type @'
using System;
using System.Runtime.InteropServices;

public static class PerfThreadNative {
    [DllImport("kernel32.dll", SetLastError=true)]
    public static extern IntPtr OpenThread(uint access, bool inheritHandle, uint threadId);

    [DllImport("kernel32.dll", SetLastError=true)]
    public static extern int GetThreadDescription(IntPtr thread, out IntPtr description);

    [DllImport("kernel32.dll", SetLastError=true)]
    public static extern IntPtr LocalFree(IntPtr handle);

    [DllImport("kernel32.dll", SetLastError=true)]
    public static extern bool CloseHandle(IntPtr handle);
}
'@

$script:threadNames = @{}
$script:scenarioResults = New-Object System.Collections.ArrayList
$script:threadCpuPrevious = @{}

function Invoke-Helper {
    param(
        [Parameter(ValueFromRemainingArguments = $true)]
        [object[]]$HelperArgs
    )
    $callArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $helper)
    foreach ($item in $HelperArgs) {
        if ($item -is [System.Array]) {
            foreach ($nested in $item) { $callArgs += [string]$nested }
        } else {
            $callArgs += [string]$item
        }
    }
    $callArgs += @('-OutDir', $OutDir)
    $prevErr = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $raw = @(powershell @callArgs 2>&1)
        $code = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $prevErr
    }
    $lines = @($raw | ForEach-Object { "$_" })
    return @{ Code = $code; Lines = $lines }
}

function Wait-IdleGate {
    if ($NoIdleGate) { return }
    if (-not (Test-Path $gate)) { throw "idle gate not found: $gate" }
    while ($true) {
        $prevErr = $ErrorActionPreference
        $ErrorActionPreference = 'Continue'
        try {
            powershell -NoProfile -ExecutionPolicy Bypass -File $gate -Seconds 180 -MaxWaitSec 540
            $code = $LASTEXITCODE
        } finally {
            $ErrorActionPreference = $prevErr
        }
        if ($code -eq 0) { return }
        if ($code -eq 75) {
            Write-Output 'waiting for an idle PC'
            continue
        }
        throw "idle gate failed with exit $code"
    }
}

function Save-Json($path, $value) {
    $text = ConvertTo-Json -InputObject $value -Depth 3
    [IO.File]::WriteAllText($path, $text, $utf8NoBom)
}

function Save-Scenarios {
    Save-Json (Join-Path $OutDir 'scenarios.json') @($script:scenarioResults.ToArray())
}

function Get-ThreadName([int]$tid) {
    $key = "$tid"
    if ($script:threadNames.ContainsKey($key)) { return $script:threadNames[$key] }
    $name = ''
    $handle = [IntPtr]::Zero
    $description = [IntPtr]::Zero
    try {
        $handle = [PerfThreadNative]::OpenThread(0x0800, $false, [uint32]$tid)
        if ($handle -ne [IntPtr]::Zero) {
            $hr = [PerfThreadNative]::GetThreadDescription($handle, [ref]$description)
            if ($hr -eq 0 -and $description -ne [IntPtr]::Zero) {
                $name = [Runtime.InteropServices.Marshal]::PtrToStringUni($description)
                [PerfThreadNative]::LocalFree($description) | Out-Null
            }
        }
    } catch {
        $name = ''
    } finally {
        if ($handle -ne [IntPtr]::Zero) { [PerfThreadNative]::CloseHandle($handle) | Out-Null }
    }
    if (-not $name) { $name = '' }
    $script:threadNames[$key] = $name
    return $name
}

function Escape-Csv([string]$text) {
    if ($null -eq $text) { return '' }
    return '"' + (($text -replace '"', '""')) + '"'
}

function Start-PresentMonCapture([int]$gamePid, [string]$scenario) {
    if (-not (Test-Path $PresentMon)) {
        if (-not $script:presentMonMissingWarned) {
            Write-Warning "PresentMon missing; continuing without capture: $PresentMon"
            $script:presentMonMissingWarned = $true
        }
        return $null
    }
    $csv = Join-Path $OutDir "$scenario-pm.csv"
    $pmArgs = "--process_id $gamePid --output_file `"$csv`" --timed $MeasureSec --terminate_after_timed --no_console_stats --stop_existing_session --session_name gow2_perf_bench"
    return Start-Process -FilePath $PresentMon -ArgumentList $pmArgs -PassThru -WindowStyle Hidden
}

function Test-GameRunning([int]$gamePid) {
    $process = Get-Process -Id $gamePid -ErrorAction SilentlyContinue
    return [bool]$process
}

function Get-ThreadsCsvPath([string]$scenario) {
    return Join-Path $OutDir "$scenario-threads.csv"
}

function Initialize-ThreadsCsv([string]$csv) {
    [IO.File]::WriteAllText($csv, "time,tid,name,cpu_ms`r`n", $utf8NoBom)
    $script:threadCpuPrevious = @{}
}

function Measure-ThreadCpu([int]$gamePid, [string]$csv) {
    try {
        $process = Get-Process -Id $gamePid -ErrorAction Stop
        $threads = @($process.Threads)
    } catch {
        return
    }
    $rows = New-Object System.Text.StringBuilder
    foreach ($thread in $threads) {
        try {
            $tid = "$($thread.Id)"
            $cpu = $thread.TotalProcessorTime
            if ($null -eq $cpu) { continue }
            $now = $cpu.TotalMilliseconds
            if ($script:threadCpuPrevious.ContainsKey($tid)) {
                $delta = [Math]::Round($now - [double]$script:threadCpuPrevious[$tid], 1)
                if ($delta -ge 0) {
                    $name = Get-ThreadName ([int]$thread.Id)
                    $time = Get-Date -Format o
                    $row = '{0},{1},{2},{3}' -f $time, $thread.Id, (Escape-Csv $name), $delta.ToString([Globalization.CultureInfo]::InvariantCulture)
                    [void]$rows.AppendLine($row)
                }
            }
            $script:threadCpuPrevious[$tid] = $now
        } catch {
            # the thread ended or is not readable; skip it this round
        }
    }
    if ($rows.Length -gt 0) { [IO.File]::AppendAllText($csv, $rows.ToString(), $utf8NoBom) }
}

function Invoke-Scenario([string]$scenario, [int]$gamePid) {
    if ($scenario -eq 'menu') {
        Write-Output 'scenario menu'
    } elseif ($scenario -match $chapterPattern) {
        $chapter = [int]$Matches[1]
        Write-Output "scenario chapter $chapter"
        $travel = Invoke-Helper 'chapter' '-Chapter' "$chapter" '-TimeoutSec' '60'
        if ($travel.Code -ne 0) { throw "chapter $chapter travel failed: $($travel.Lines -join ' | ')" }
        Start-Sleep -Seconds $LoadSec
    } else {
        throw "invalid scenario '$scenario': use menu or ch1..ch29"
    }

    if ($WarmSec -gt 0) { Start-Sleep -Seconds $WarmSec }

    $start = Get-Date -Format o
    $threadsCsv = Get-ThreadsCsvPath $scenario
    $pmCsv = Join-Path $OutDir "$scenario-pm.csv"
    Initialize-ThreadsCsv $threadsCsv
    Measure-ThreadCpu $gamePid $threadsCsv
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $pm = Start-PresentMonCapture $gamePid $scenario
    $held = $false

    while ($clock.Elapsed.TotalSeconds -lt $MeasureSec) {
        if (-not $held -and $clock.Elapsed.TotalSeconds -ge ($MeasureSec / 2.0)) {
            $hold = Invoke-Helper 'hold' '-Instance' '1' '-Pad' 'RX=1'
            if ($hold.Code -ne 0) { Write-Output "warning: could not hold camera at half of $scenario" }
            $held = $true
        }

        $remaining = $MeasureSec - $clock.Elapsed.TotalSeconds
        $sleep = [Math]::Min(2.0, [Math]::Max(0.05, $remaining))
        Start-Sleep -Milliseconds ([int]($sleep * 1000))

        if (-not (Test-GameRunning $gamePid)) {
            Write-Output "game exited during $scenario after $([Math]::Round($clock.Elapsed.TotalSeconds, 1)) seconds"
            break
        }

        Measure-ThreadCpu $gamePid $threadsCsv
    }

    # Close the window on a CPU sample: the release helper takes seconds that are not sampled.
    Measure-ThreadCpu $gamePid $threadsCsv
    $end = Get-Date -Format o
    if ($held) {
        Invoke-Helper 'release' '-Instance' '1' | Out-Null
    }

    if ($pm) {
        try { $pm.WaitForExit(15000) | Out-Null } catch {}
    }
    if (-not (Test-GameRunning $gamePid)) {
        Write-Output "game not running after $scenario"
    }

    $presentMonFile = $null
    if ((Test-Path $PresentMon) -and (Test-Path $pmCsv)) { $presentMonFile = "$scenario-pm.csv" }
    [void]$script:scenarioResults.Add([pscustomobject]@{
        name = $scenario
        start = $start
        end = $end
        presentmon_csv = $presentMonFile
        threads_csv = (Split-Path -Leaf $threadsCsv)
    })
    Save-Scenarios
    Write-Output "scenario $scenario complete"
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$scenarioList = @(
    $Scenarios -split ',' |
    ForEach-Object { $_.Trim() } |
    Where-Object { $_ }
)
if ($scenarioList.Count -eq 0) { throw 'Scenarios is empty' }
foreach ($scenario in $scenarioList) {
    if ($scenario -ne 'menu' -and $scenario -notmatch $chapterPattern) {
        throw "invalid scenario '$scenario': use menu or ch1..ch29"
    }
}

$gpus = @()
try {
    $gpus = @(Get-CimInstance Win32_VideoController -ErrorAction SilentlyContinue | ForEach-Object { $_.Name })
} catch {}

$run = [pscustomobject]@{
    label = $Label
    common = $Common
    scenarios = $scenarioList
    timestamp = Get-Date -Format o
    gpus = $gpus
}
Save-Json (Join-Path $OutDir 'run.json') $run

try {
    if (-not $NoOllamaPause) {
        if (Test-Path $ollamaToggle) {
            $prevErr = $ErrorActionPreference
            $ErrorActionPreference = 'Continue'
            try {
                $statusOutput = @(powershell -NoProfile -ExecutionPolicy Bypass -File $ollamaToggle status 2>&1)
                $statusCode = $LASTEXITCODE
            } finally {
                $ErrorActionPreference = $prevErr
            }
            $statusText = $statusOutput -join ' '
            $ollamaIsRunning = ($statusCode -eq 0) `
                -and ($statusText -match '(?i)\b(corriendo|running|active)\b') `
                -and ($statusText -notmatch '(?i)\b(pausado|not\s+running|not\s+active)\b')
            if ($ollamaIsRunning) {
                $prevErr = $ErrorActionPreference
                $ErrorActionPreference = 'Continue'
                try {
                    powershell -NoProfile -ExecutionPolicy Bypass -File $ollamaToggle pause 2>&1 | Out-Null
                    if ($LASTEXITCODE -eq 0) { $ollamaPaused = $true }
                } finally {
                    $ErrorActionPreference = $prevErr
                }
            }
        }
    }

    Wait-IdleGate
    Write-Output 'starting benchmark game'
    $startArgs = @('start', '-Count', '1', '-Common', $Common)
    if ($SeedCache) { $startArgs += @('-SeedCache', $SeedCache) }
    if ($Exe) { $startArgs += @('-Exe', $Exe) }
    $started = Invoke-Helper @startArgs
    if ($started.Code -ne 0) { throw "game start failed: $($started.Lines -join ' | ')" }

    $ready = Invoke-Helper 'waitlog' '-Instance' '1' '-Pattern' 'DEVCMD on:' '-SinceStart' '-TimeoutSec' '180'
    if ($ready.Code -ne 0) { throw "no 'DEVCMD on:' in the instance log: $($ready.Lines -join ' | ')" }

    $stateFile = Join-Path $OutDir 'instances.json'
    if (-not (Test-Path $stateFile)) { throw "instance state not found: $stateFile" }
    $state = @(Get-Content $stateFile -Raw | ConvertFrom-Json | ForEach-Object { $_ })
    $item = $state | Where-Object { $_.Index -eq 1 } | Select-Object -First 1
    if (-not $item) { throw 'instance 1 is missing from instances.json' }
    $gamePid = [int]$item.Pid
    Write-Output "benchmark game pid $gamePid"
    # Hex logical-processor mask, e.g. FFF = first CCD of a 12-core Ryzen.
    if ($Affinity) { (Get-Process -Id $gamePid).ProcessorAffinity = [IntPtr][Convert]::ToInt64($Affinity, 16) }

    foreach ($scenario in $scenarioList) {
        if (-not (Test-GameRunning $gamePid)) {
            Write-Output "game exited before $scenario"
            break
        }
        Invoke-Scenario $scenario $gamePid
    }
} catch {
    $failure = $_
} finally {
    Write-Output 'stopping benchmark game'
    $stop = Invoke-Helper 'stop'
    if ($stop.Code -eq 3) {
        $exitCode = 3
        Write-Output 'the user came back: run aborted'
    } elseif ($stop.Code -ne 0) {
        Write-Output "warning: benchmark stop failed with exit $($stop.Code)"
    }

    $logSource = Join-Path $OutDir 'inst1\game.log'
    $logDest = Join-Path $OutDir 'game.log'
    if (Test-Path $logSource) {
        try {
            $source = [IO.File]::Open($logSource, [IO.FileMode]::Open, [IO.FileAccess]::Read, ([IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete))
            try {
                $dest = [IO.File]::Create($logDest)
                try { $source.CopyTo($dest) } finally { $dest.Dispose() }
            } finally { $source.Dispose() }
        } catch {
            Write-Output "warning: could not copy game log: $($_.Exception.Message)"
        }
    }

    if ($ollamaPaused) {
        if (Test-Path $ollamaToggle) {
            $prevErr = $ErrorActionPreference
            $ErrorActionPreference = 'Continue'
            try {
                powershell -NoProfile -ExecutionPolicy Bypass -File $ollamaToggle resume 2>&1 | Out-Null
            } finally {
                $ErrorActionPreference = $prevErr
            }
        }
    }

    if (Test-Path $report) {
        $prevErr = $ErrorActionPreference
        $ErrorActionPreference = 'Continue'
        try {
            python $report $OutDir
            if ($LASTEXITCODE -ne 0) { Write-Output "warning: perf report failed with exit $LASTEXITCODE" }
        } catch {
            Write-Output "warning: perf report failed: $($_.Exception.Message)"
        } finally {
            $ErrorActionPreference = $prevErr
        }
    } else {
        Write-Output "warning: perf report missing: $report"
    }
}

if ($exitCode -eq 3) { exit 3 }
if ($failure) { Write-Error $failure; exit 1 }
exit $exitCode
