param(
  [Parameter(Mandatory=$true)][string]$Exe,
  [ValidateRange(1,10)][int]$Rounds=3,
  [ValidateRange(1,600)][int]$Warmup=60,
  [ValidateRange(2,3600)][int]$Seconds=300
)
$ErrorActionPreference='Stop'
$Exe=(Resolve-Path -LiteralPath $Exe).Path
$folder=Split-Path -Parent $Exe
if(Get-Process -Name Aurora -ErrorAction SilentlyContinue | Where-Object Path -EQ $Exe){throw 'Use a separate install for measurements.'}
if(-not ('AuroraCounters' -as [type])){
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class AuroraCounters {
    [StructLayout(LayoutKind.Sequential)]
    struct Counters {
        internal uint size, faults;
        internal UIntPtr peak,ws,peakPaged,paged,peakNonPaged,nonPaged,charge,peakCharge,bytes,privateWS;
        internal ulong shared;
    }
    [DllImport("kernel32.dll", SetLastError=true)]
    static extern bool K32GetProcessMemoryInfo(IntPtr handle, ref Counters c, uint length);
    public static ulong PrivateWorkingSet(IntPtr handle) {
        Counters c=new Counters(); c.size=(uint)Marshal.SizeOf(c);
        if (!K32GetProcessMemoryInfo(handle,ref c,c.size) || c.privateWS.ToUInt64()==0)
            throw new InvalidOperationException("Windows PROCESS_MEMORY_COUNTERS_EX2 unavailable");
        return c.privateWS.ToUInt64();
    }
}
'@
}
$result=for($round=1;$round -le $Rounds;$round++){
  $limit=$Warmup+$Seconds+4
  $proc=Start-Process -PassThru -WindowStyle Hidden -FilePath $Exe -ArgumentList "--measure $limit"
  Start-Sleep -Seconds $Warmup
  $members=@(Get-Process -Name Aurora | Where-Object Path -EQ $Exe)
  if($members.Count -ne 2 -or $proc.HasExited){throw 'Missing Aurora or recovery watcher'}
  $clock=[Diagnostics.Stopwatch]::StartNew()
  $samples=for($i=0;$i -le $Seconds;$i++){
    $wait=[int]($i*1000-$clock.ElapsedMilliseconds)
    if($wait -gt 0){Start-Sleep -Milliseconds $wait}
    $cpu=0.0
    $privateBytes=0.0
    foreach($item in $members){
      $item.Refresh()
      if($item.HasExited){throw 'Early termination'}
      $cpu+=$item.TotalProcessorTime.TotalSeconds
      $privateBytes+=[AuroraCounters]::PrivateWorkingSet($item.Handle)
    }
    [pscustomobject]@{Seconds=$clock.Elapsed.TotalSeconds; PrivateMiB=$privateBytes/1MB; CpuSeconds=$cpu}
  }
  $samples | Export-Csv -NoTypeInformation -LiteralPath "$folder\round-$round.csv"
  $mem=@($samples[1..$Seconds].PrivateMiB | Sort-Object)
  $percent=100*($samples[-1].CpuSeconds-$samples[0].CpuSeconds)/($samples[-1].Seconds-$samples[0].Seconds)/[Environment]::ProcessorCount
  if(-not $proc.WaitForExit(9000) -or $proc.ExitCode -ne 0){throw 'Benchmark failed to shut down'}
  [pscustomobject]@{Round=$round;Samples=$Seconds;P95MiB=[math]::Round($mem[[math]::Ceiling(.95*$Seconds)-1],2);PeakMiB=[math]::Round($mem[-1],2);CPUPercent=[math]::Round($percent,5);Threads=[Environment]::ProcessorCount}
}
$result | Export-Csv -NoTypeInformation -LiteralPath "$folder\summary.csv"
$result | Format-Table
