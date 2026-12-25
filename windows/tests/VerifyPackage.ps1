param()
$ErrorActionPreference = 'Stop'
$build = Join-Path (Split-Path -Parent (Split-Path -Parent $PSScriptRoot)) 'build'
$zip = Join-Path $build 'release\Aurora-Desktop-Windows-x64-v1.2.3.zip'
$folder = Join-Path $build ('qa-v12-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
Expand-Archive -LiteralPath $zip -DestinationPath $folder
Write-Output "Test directory: $folder"
foreach ($file in 'Aurora.exe','AuroraHelper.exe','Restore.cmd','README.md','LICENSE','media\icons\COPYING','media\cursors\LICENSE.txt') {
    if (-not (Test-Path -LiteralPath (Join-Path $folder $file) -PathType Leaf)) { throw "Missing $file" }
}
$checks = Join-Path $folder 'checks'
if (Test-Path -LiteralPath $checks) { throw 'Package contains test state' }
$exe = Join-Path $folder 'Aurora.exe'
if ((Get-Item -LiteralPath $exe).VersionInfo.FileVersion -ne '1.2.3.0') { throw 'Unexpected executable version' }
function Invoke-AuroraCheck([string]$Mode) {
    $process = Start-Process -FilePath $exe -ArgumentList $Mode -WindowStyle Hidden -PassThru
    if (-not $process.WaitForExit(60000)) { throw "Timeout: $Mode" }
    if ($process.ExitCode -ne 0) { throw "$Mode failed with exit code $($process.ExitCode)" }
}
Invoke-AuroraCheck '--selftest'
$log = Get-Content -LiteralPath "$checks\aurora.log" -Encoding UTF8
if ($log -match '^FAIL ') { throw 'See aurora.log for assertion failures' }
foreach ($check in 'render 0','render 1','scale 200','OLE edge and dock registered','Shell data object shortcut','remove login command idempotently',
                   'settings 6','desktop layout and visibility roundtrip','only two blank clicks toggle the desktop',
                   'inbox and populated group return together after hide','inbox remains visible after last group dissolves',
                   'desktop zones alignment and collision','desktop zone scroll from first to last item',
                   'drawer offline pinyin and initials','IME confirmation cannot launch an app','drawer last item reachable at 200%',
                   'tray overflow preserves clock and logo','tray shared chevron needs exact match',
                   'IME Pinyin mode and unavailable state','IME layout fallback and profile changes',
                   'IME scaled hit regions with and without battery','IME and compact bar avoid weather overlap',
                   'tray collapsed targets cannot receive direct clicks','tray flyout has individual targets',
                   'tray ambiguous name cannot invoke another application',
                   'proxy remarshals AppBar shared memory across processes',
                   'maximized captioned window excluded from fullscreen',
                   'borderless fullscreen window detected',
                   'window overlapping top bar nudged below bar',
                   'tall resizable window clamped to work area height') {
    if ($log -notcontains "PASS $check") { throw "Missing check: $check" }
}
foreach ($snapshot in 'page6.png','drawer.png','drawer-dark.png','zone.png') {
    if ((Get-Item -LiteralPath (Join-Path $checks $snapshot)).Length -lt 256) { throw "Empty snapshot: $snapshot" }
}
Write-Output "$(@($log -match '^PASS ').Count) checks passed"
Invoke-AuroraCheck '--test-crash'
for ($i = 0; $i -lt 100; $i++) {
    Start-Sleep -Milliseconds 100
    $journal = Get-Content -LiteralPath "$checks\session.ini"
    if ($journal -contains 'recovered=1' -and $journal -contains 'active=0') { break }
}
if ($i -eq 100) { throw 'Guardian did not recover simulated session' }
Write-Output 'PASS isolated crash recovery'
Get-FileHash -LiteralPath $zip -Algorithm SHA256 | Format-List
