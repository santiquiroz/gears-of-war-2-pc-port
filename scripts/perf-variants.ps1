# Unattended A/B perf comparison of graphics variants, one game launch per variant: scripts\perf-variants.ps1 [-Only name...] [-SelfTest]
param(
    [string]$Root = 'C:\personal\gow2-recomp',
    [int]$Chapter = 2,
    [int]$Rounds = 2,
    [int]$LoadSec = 50,
    [int]$WarmSec = 25,
    [int]$MeasureSec = 60,
    [string[]]$Only = @(),
    [ValidateSet('throughput', 'pacing')][string]$Set = 'throughput',
    [switch]$SelfTest
)
$ErrorActionPreference = 'Stop'
function Get-Median([double[]]$v) {
    if ($null -eq $v -or $v.Count -eq 0) { return $null }
    $s = @($v | Sort-Object)
    $mid = [int][math]::Floor($s.Count / 2)
    if ($s.Count % 2 -eq 1) { return $s[$mid] }
    return ($s[$mid - 1] + $s[$mid]) / 2
}
function ConvertFrom-LogTime([string]$line) {
    $m = [regex]::Match($line, '^\[(\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d+)\]')
    if (-not $m.Success) { return $null }
    $d = [datetime]::MinValue
    $ok = [datetime]::TryParseExact($m.Groups[1].Value, 'yyyy-MM-dd HH:mm:ss.fff', [Globalization.CultureInfo]::InvariantCulture, [Globalization.DateTimeStyles]::None, [ref]$d)
    if (-not $ok) { return $null }
    return $d
}
function Get-FieldNum([string]$line, [string]$key) {
    $m = [regex]::Match($line, [regex]::Escape($key) + '=([0-9]+(?:\.[0-9]+)?)')
    if (-not $m.Success) { return $null }
    return [double]::Parse($m.Groups[1].Value, [Globalization.CultureInfo]::InvariantCulture)
}
function Get-GpuMs([string]$line) {
    $m = [regex]::Match($line, 'GPU\s+([0-9]+(?:\.[0-9]+)?)\s*ms')
    if (-not $m.Success) { return $null }
    return [double]::Parse($m.Groups[1].Value, [Globalization.CultureInfo]::InvariantCulture)
}
function Get-StatusText([string]$line) {
    $m = [regex]::Match($line, "-> '([^']*)'")
    if (-not $m.Success) { return '' }
    return $m.Groups[1].Value
}
function Get-WindowLines([string[]]$lines, [datetime]$t0, [datetime]$t1) {
    $r = @()
    foreach ($x in $lines) {
        $t = ConvertFrom-LogTime $x
        if ($null -eq $t) { continue }
        if ($t -lt $t0) { continue }
        if ($t -gt $t1) { continue }
        $r += $x
    }
    return $r
}
function Get-FramesLines([string[]]$win) {
    $r = @()
    foreach ($x in $win) { if ($x -match 'FRAMESTATS') { $r += $x } }
    return $r
}
function Get-FieldList([string[]]$win, [string]$key) {
    $r = @()
    foreach ($x in $win) {
        $v = Get-FieldNum $x $key
        if ($null -ne $v) { $r += $v }
    }
    return $r
}
function Get-GpuList([string[]]$win) {
    $r = @()
    foreach ($x in $win) {
        if ($x -notmatch 'upscale status') { continue }
        $v = Get-GpuMs $x
        if ($null -ne $v) { $r += $v }
    }
    return $r
}
function Get-LastStatus([string[]]$win) {
    $s = ''
    foreach ($x in $win) {
        if ($x -notmatch 'upscale status') { continue }
        $t = Get-StatusText $x
        if ($t -ne '') { $s = $t }
    }
    return $s
}
function Get-MaxNum([double[]]$v) {
    if ($null -eq $v -or $v.Count -eq 0) { return $null }
    $m = $v[0]
    foreach ($x in $v) { if ($x -gt $m) { $m = $x } }
    return $m
}
function Get-RunSummary([string[]]$lines, [datetime]$t0, [datetime]$t1) {
    $win = @(Get-WindowLines $lines $t0 $t1)
    $fr = @(Get-FramesLines $win)
    $over = 0
    foreach ($x in @(Get-FieldList $fr 'over_50_ms')) { $over += [long]$x }
    return [pscustomobject]@{
        frames_lines = $fr.Count
        fps_median = Get-Median @(Get-FieldList $fr 'fps')
        p50_median = Get-Median @(Get-FieldList $fr 'p50_ms')
        p95_median = Get-Median @(Get-FieldList $fr 'p95_ms')
        p99_max = Get-MaxNum @(Get-FieldList $fr 'p99_ms')
        over50_sum = $over
        nr_gpu_ms_median = Get-Median @(Get-GpuList $win)
        status = Get-LastStatus $win
    }
}
if ($SelfTest) {
    $t0 = [datetime]::ParseExact('2026-12-07 15:35:00', 'yyyy-MM-dd HH:mm:ss', [Globalization.CultureInfo]::InvariantCulture)
    $t1 = [datetime]::ParseExact('2026-12-07 15:36:00', 'yyyy-MM-dd HH:mm:ss', [Globalization.CultureInfo]::InvariantCulture)
    $sample = @(
        '[2026-12-07 15:34:59.000] [info] [core] [t1] FRAMESTATS frames=100 fps=99.00 p50_ms=1.000 p95_ms=2.000 p99_ms=3.000 over_33_ms=0 over_50_ms=100 over_100_ms=0',
        '[2026-12-07 15:35:10.000] [info] [core] [t1] FRAMESTATS frames=200 fps=40.00 p50_ms=20.000 p95_ms=30.000 p99_ms=50.000 over_33_ms=0 over_50_ms=1 over_100_ms=0',
        '[2026-12-07 15:35:20.000] [info] [core] [t1] FRAMESTATS frames=200 fps=42.00 p50_ms=22.000 p95_ms=32.000 p99_ms=60.000 over_33_ms=0 over_50_ms=2 over_100_ms=0',
        '[2026-12-07 15:35:30.000] [info] [core] [t1] FRAMESTATS frames=200 fps=44.00 p50_ms=24.000 p95_ms=34.000 p99_ms=70.000 over_33_ms=0 over_50_ms=3 over_100_ms=0',
        '[2026-12-07 15:35:40.000] [warning] [gpu] [t2] GOW2 upscale status -> ''mode A, GPU 34.5 ms'' (set ok=true, read back ''ok'')',
        '[2026-12-07 15:35:50.000] [warning] [gpu] [t2] GOW2 upscale status -> ''mode B, GPU 36.5 ms'' (set ok=true, read back ''ok'')'
    )
    $s = Get-RunSummary $sample $t0 $t1
    if ($s.frames_lines -ne 3) { throw "frames_lines $($s.frames_lines)" }
    if ($s.fps_median -ne 42) { throw "fps_median $($s.fps_median)" }
    if ($s.p50_median -ne 22) { throw "p50_median $($s.p50_median)" }
    if ($s.p95_median -ne 32) { throw "p95_median $($s.p95_median)" }
    if ($s.p99_max -ne 70) { throw "p99_max $($s.p99_max)" }
    if ($s.over50_sum -ne 6) { throw "over50_sum $($s.over50_sum)" }
    if ($s.nr_gpu_ms_median -ne 35.5) { throw "nr_gpu_ms_median $($s.nr_gpu_ms_median)" }
    if ($s.status -ne 'mode B, GPU 36.5 ms') { throw "status $($s.status)" }
    if ((Get-Median @(1, 3, 2, 4)) -ne 2.5) { throw 'median even failed' }
    if ($null -ne (Get-Median @())) { throw 'median empty should be null' }
    Write-Output 'selftest ok'
    exit 0
}
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$out = Join-Path $Root "out\perf-variants\$stamp"
$helper = Join-Path $Root 'scripts\coop-instances.ps1'
$gate = Join-Path $Root 'out\idle-gate\wait-idle.ps1'
$seed = Join-Path $Root 'out\nr-live\20261203-192257\inst1\user'
$nrDir = Join-Path $env:LOCALAPPDATA 'GearsOfWar2PC\nr'
New-Item -ItemType Directory -Force $out | Out-Null
$script:rows = @()
function Log([string]$m) { $line = "$(Get-Date -Format HH:mm:ss) $m"; Add-Content -Path (Join-Path $out 'job.log') -Value $line; Write-Host $line }
function Helper {
    $d = $args[0]
    $rest = @($args | Select-Object -Skip 1)
    $a = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $helper) + $rest + @('-OutDir', $d)
    $r = (& powershell @a 2>&1 | Out-String).Trim()
    Log "  $($args[1]) -> $r"
    return $LASTEXITCODE
}
function Format-Num($x) {
    if ($null -eq $x) { return '' }
    return ([double]$x).ToString('G', [Globalization.CultureInfo]::InvariantCulture)
}
function Format-CsvText([string]$s) {
    if ($s -match '[",\r\n]') { return '"' + ($s -replace '"', '""') + '"' }
    return $s
}
function Format-CsvRow($row) {
    $cells = @("$($row.round)", $row.variant, "$($row.frames_lines)", (Format-Num $row.fps_median), (Format-Num $row.p50_median), (Format-Num $row.p95_median), (Format-Num $row.p99_max), "$($row.over50_sum)", (Format-Num $row.nr_gpu_ms_median), (Format-CsvText $row.status))
    return $cells -join ','
}
function Select-Nums($items, [string]$field) {
    $r = @()
    foreach ($i in $items) {
        $v = $i.$field
        if ($null -ne $v) { $r += [double]$v }
    }
    return $r
}
function Get-MaxField($items, [string]$field) {
    $m = $null
    foreach ($i in $items) {
        $v = $i.$field
        if ($null -ne $v -and ($null -eq $m -or $v -gt $m)) { $m = $v }
    }
    return $m
}
function Format-MdText([string]$s) { return ($s -replace '\|', '\|') }
function Write-Results {
    $csv = @('round,variant,frames_lines,fps_median,p50_median,p95_median,p99_max,over50_sum,nr_gpu_ms_median,status')
    foreach ($row in $script:rows) { $csv += Format-CsvRow $row }
    Set-Content -Path (Join-Path $out 'results.csv') -Value $csv -Encoding UTF8
    $md = @('# perf variants', '', '| variant | fps median | p95 median | p99 max | nr gpu ms median | status |', '|---|---|---|---|---|---|')
    foreach ($name in @($script:rows | Select-Object -ExpandProperty variant -Unique | Sort-Object)) {
        $vr = @($script:rows | Where-Object { $_.variant -eq $name })
        $last = $vr[$vr.Count - 1].status
        $md += ('| {0} | {1} | {2} | {3} | {4} | {5} |' -f $name, (Format-Num (Get-Median @(Select-Nums $vr 'fps_median'))), (Format-Num (Get-Median @(Select-Nums $vr 'p95_median'))), (Format-Num (Get-MaxField $vr 'p99_max')), (Format-Num (Get-Median @(Select-Nums $vr 'nr_gpu_ms_median'))), (Format-MdText $last))
    }
    Set-Content -Path (Join-Path $out 'summary.md') -Value $md -Encoding UTF8
}
$common = "--fullscreen=true --resolution_scale=2 --gow2_temporal=true --gow2_upscaler=fsr4 --gow2_nr_dir=`"$nrDir`" --gow2_nr_priority=high --gow2_nr_intensity=1 --present_hdr=false --gow2_frame_log=true --gow2_update_check=false --gow2_update_auto_install=false --gow2_skip_intro_movies=true --gow2_show_fps=false"
$variants = [ordered]@{
    'a-native-nr-off' = '--vsync=false --gow2_fps_cap=0 --gow2_render_scale=100 --gow2_frame_generation=off --gow2_nr=false'
    'b-native-ht-r3' = '--vsync=false --gow2_fps_cap=0 --gow2_render_scale=100 --gow2_frame_generation=off --gow2_nr=true --gow2_nr_small=false --gow2_nr_reuse=3'
    'c-native-small-r3' = '--vsync=false --gow2_fps_cap=0 --gow2_render_scale=100 --gow2_frame_generation=off --gow2_nr=true --gow2_nr_small=true --gow2_nr_reuse=3'
    'd-75-small-r3' = '--vsync=false --gow2_fps_cap=0 --gow2_render_scale=75 --gow2_frame_generation=off --gow2_nr=true --gow2_nr_small=true --gow2_nr_reuse=3'
    'e-75-small-r3-fg' = '--vsync=false --gow2_fps_cap=0 --gow2_render_scale=75 --gow2_frame_generation=fsr3 --gow2_nr=true --gow2_nr_small=true --gow2_nr_reuse=3'
    'f-75-small-r4-fg' = '--vsync=false --gow2_fps_cap=0 --gow2_render_scale=75 --gow2_frame_generation=fsr3 --gow2_nr=true --gow2_nr_small=true --gow2_nr_reuse=4'
    'g-75-ht-r4-fg' = '--vsync=false --gow2_fps_cap=0 --gow2_render_scale=75 --gow2_frame_generation=fsr3 --gow2_nr=true --gow2_nr_small=false --gow2_nr_reuse=4'
    'h-75-nr-off-fg' = '--vsync=false --gow2_fps_cap=0 --gow2_render_scale=75 --gow2_frame_generation=fsr3 --gow2_nr=false'
}
$pacing = [ordered]@{
    'p1-vsync-nr-off' = '--vsync=true --gow2_fps_cap=0 --gow2_frame_generation=off --gow2_nr=false'
    'p2-vsync-ht-r3' = '--vsync=true --gow2_fps_cap=0 --gow2_frame_generation=off --gow2_nr=true --gow2_nr_small=false --gow2_nr_reuse=3'
    'p3-vsync-small-r3' = '--vsync=true --gow2_fps_cap=0 --gow2_frame_generation=off --gow2_nr=true --gow2_nr_small=true --gow2_nr_reuse=3'
    'p4-cap60-small-r3' = '--vsync=false --gow2_fps_cap=60 --gow2_frame_generation=off --gow2_nr=true --gow2_nr_small=true --gow2_nr_reuse=3'
    'p5-cap60-small-r0' = '--vsync=false --gow2_fps_cap=60 --gow2_frame_generation=off --gow2_nr=true --gow2_nr_small=true --gow2_nr_reuse=0'
    'p6-vsync-small-r3-fg' = '--vsync=true --gow2_fps_cap=0 --gow2_frame_generation=fsr3 --gow2_nr=true --gow2_nr_small=true --gow2_nr_reuse=3'
    'p7-vsync-ht-r3-fg' = '--vsync=true --gow2_fps_cap=0 --gow2_frame_generation=fsr3 --gow2_nr=true --gow2_nr_small=false --gow2_nr_reuse=3'
    'p8-cap60-ht-r3' = '--vsync=false --gow2_fps_cap=60 --gow2_frame_generation=off --gow2_nr=true --gow2_nr_small=false --gow2_nr_reuse=3'
}
if ($Set -eq 'pacing') { $variants = $pacing }
$names = @($variants.Keys | Where-Object { $Only.Count -eq 0 -or $Only -contains $_ })
$wasOllama = [bool](Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith("$env:LOCALAPPDATA\Programs\Ollama", 'OrdinalIgnoreCase') })
try {
    if ($wasOllama) { & "$env:USERPROFILE\.claude\scripts\ollama-gpu-toggle.ps1" pause }
    for ($r = 1; $r -le $Rounds; $r++) {
        $order = @($names)
        if ($r % 2 -eq 0) { [array]::Reverse($order) }
        foreach ($name in $order) {
            $flags = $variants[$name]
            do { & powershell -NoProfile -ExecutionPolicy Bypass -File $gate -Seconds 180 -MaxWaitSec 540; $g = $LASTEXITCODE } while ($g -eq 75)
            if ($g -ne 0) { Log "idle gate exit $g"; Write-Results; exit $g }
            $runDir = Join-Path $out ("r{0}-{1}" -f $r, $name)
            New-Item -ItemType Directory -Force $runDir | Out-Null
            $code = Helper $runDir start -Count 1 -Width 2560 -Height 1440 -SeedUser $seed -Common "$common $flags"
            if ($code -ne 0) { Log "start failed $code"; Write-Results; exit 1 }
            $t0 = [datetime]::MinValue
            $t1 = [datetime]::MinValue
            $stop = 0
            try {
                if ((Helper $runDir waitlog -Instance 1 -Pattern 'DEVCMD on:' -TimeoutSec 180) -ne 0) { throw 'no DEVCMD' }
                Start-Sleep -Seconds 10
                if ((Helper $runDir chapter -Chapter $Chapter -TimeoutSec 60) -ne 0) { throw "chapter $Chapter failed" }
                Start-Sleep -Seconds ($LoadSec + $WarmSec)
                $t0 = Get-Date
                Start-Sleep -Seconds $MeasureSec
                $t1 = Get-Date
            } finally {
                $stop = Helper $runDir stop
                Log "stop exit $stop"
            }
            if ($stop -eq 3) { Log 'user came back: results so far kept'; Write-Results; exit 3 }
            $logFile = Join-Path $runDir 'inst1\game.log'
            $glines = @()
            if (Test-Path $logFile) { $glines = @(Get-Content -Path $logFile) }
            $s = Get-RunSummary $glines $t0 $t1
            $script:rows += [pscustomobject]@{ round = $r; variant = $name; frames_lines = $s.frames_lines; fps_median = $s.fps_median; p50_median = $s.p50_median; p95_median = $s.p95_median; p99_max = $s.p99_max; over50_sum = $s.over50_sum; nr_gpu_ms_median = $s.nr_gpu_ms_median; status = $s.status }
            Write-Results
        }
    }
} catch { Log "error: $_"; Write-Results; throw } finally {
    if ($wasOllama) { & "$env:USERPROFILE\.claude\scripts\ollama-gpu-toggle.ps1" resume }
}
Log 'done'
