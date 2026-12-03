param(
    [Parameter(Mandatory=$true)]
    [int]$ProcessId,
    [int]$ThreadId = 0,
    [int]$Samples = 3000,
    [int]$IntervalMs = 2,
    [Parameter(Mandatory=$true)]
    [string]$OutDir
)

$ErrorActionPreference = "Stop"

if ($ThreadId -eq 0) {
    $process = Get-Process -Id $ProcessId
    $before = @{}
    foreach ($thread in $process.Threads) {
        $before[$thread.Id] = $thread.TotalProcessorTime
    }
    Start-Sleep -Seconds 2
    $process = Get-Process -Id $ProcessId
    $busiestId = 0
    $busiestDelta = [TimeSpan]::Zero
    foreach ($thread in $process.Threads) {
        if ($before.ContainsKey($thread.Id)) {
            $delta = $thread.TotalProcessorTime - $before[$thread.Id]
            if ($delta -gt $busiestDelta) {
                $busiestDelta = $delta
                $busiestId = $thread.Id
            }
        }
    }
    if ($busiestId -eq 0) {
        throw "Could not determine a process thread"
    }
    $ThreadId = $busiestId
}

Write-Host "sampling thread $ThreadId"

$source = @"
using System;
using System.Runtime.InteropServices;
using System.Threading;

public static class RipSampler
{
    [DllImport("kernel32.dll", SetLastError=true)]
    private static extern IntPtr OpenThread(uint access, bool inheritHandle, int threadId);

    [DllImport("kernel32.dll", SetLastError=true)]
    private static extern uint SuspendThread(IntPtr thread);

    [DllImport("kernel32.dll", SetLastError=true)]
    private static extern int ResumeThread(IntPtr thread);

    [DllImport("kernel32.dll", SetLastError=true)]
    private static extern int GetThreadContext(IntPtr thread, IntPtr context);

    [DllImport("kernel32.dll", SetLastError=true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool CloseHandle(IntPtr handle);

    [DllImport("winmm.dll", SetLastError=true)]
    private static extern uint timeBeginPeriod(uint period);

    [DllImport("winmm.dll", SetLastError=true)]
    private static extern uint timeEndPeriod(uint period);

    public static long[] Sample(int tid, int count, int intervalMs, out int failed)
    {
        failed = 0;
        long[] values = new long[count];
        int successful = 0;
        IntPtr thread = OpenThread(0x0002 | 0x0008 | 0x0040, false, tid);
        if (thread == IntPtr.Zero)
            throw new InvalidOperationException("OpenThread failed: " + Marshal.GetLastWin32Error());

        timeBeginPeriod(1);
        try
        {
            for (int i = 0; i < count; i++)
            {
                IntPtr raw = IntPtr.Zero;
                IntPtr context = IntPtr.Zero;
                bool suspended = false;
                try
                {
                    raw = Marshal.AllocHGlobal(1232 + 16);
                    context = new IntPtr((raw.ToInt64() + 15) & ~15L);
                    Marshal.WriteInt32(context, 0x30, 0x00100001);

                    uint suspendResult = SuspendThread(thread);
                    if (suspendResult == unchecked((uint)-1))
                    {
                        failed++;
                    }
                    else
                    {
                        suspended = true;
                        if (GetThreadContext(thread, context) == 0)
                        {
                            failed++;
                        }
                        else
                        {
                            values[successful++] = Marshal.ReadInt64(context, 0xF8);
                        }
                    }
                }
                finally
                {
                    if (suspended)
                        ResumeThread(thread);
                    if (raw != IntPtr.Zero)
                        Marshal.FreeHGlobal(raw);
                }
                Thread.Sleep(intervalMs);
            }
        }
        finally
        {
            timeEndPeriod(1);
            CloseHandle(thread);
        }

        Array.Resize(ref values, successful);
        return values;
    }
}
"@

Add-Type -TypeDefinition $source -Language CSharp

if ($Samples -le 0) {
    throw "Samples must be greater than zero"
}
if ($IntervalMs -lt 0) {
    throw "IntervalMs must be zero or greater"
}

$failed = 0
$rips = [RipSampler]::Sample($ThreadId, $Samples, $IntervalMs, [ref]$failed)

New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

$samplesPath = Join-Path $OutDir "samples.csv"
$sampleLines = @("rip")
foreach ($rip in $rips) {
    $sampleLines += "0x{0:X}" -f $rip
}
Set-Content -Path $samplesPath -Value $sampleLines -Encoding ASCII

$process = Get-Process -Id $ProcessId
$modulesPath = Join-Path $OutDir "modules.csv"
$moduleLines = @("name,base,size")
foreach ($module in $process.Modules) {
    $base = ("0x{0:X}" -f $module.BaseAddress.ToInt64())
    $moduleLines += "{0},{1},{2}" -f $module.ModuleName, $base, $module.ModuleMemorySize
}
Set-Content -Path $modulesPath -Value $moduleLines -Encoding ASCII

Write-Host ("{0} samples, {1} failed, written to {2}" -f $rips.Count, $failed, $OutDir)
