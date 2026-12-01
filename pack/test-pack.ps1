# Tests a pack folder through its own start-cadmus.bat, hidden and with no video: boot, root
# login, two commands, /etc/shutdown and /etc/syshalt back to MINITOR (test-pack.lua).
# It leaves screenshots in <pack>\snap and their emulated times in <pack>\gate-times.txt;
# the last one, 06-monitor, must show the MINITOR prompt "<-".
# Run it on a copy of the pack: the test writes to the disk image.
param([Parameter(Mandatory)][string]$Pack)
$Pack = (Resolve-Path -LiteralPath $Pack).Path
$lua = Join-Path $PSScriptRoot 'test-pack.lua'
$out = Join-Path $Pack 'test-output.txt'
Remove-Item -LiteralPath (Join-Path $Pack 'gate-times.txt') -ErrorAction SilentlyContinue
$cmd = '/c ""' + $Pack + '\start-cadmus.bat" -video none -autoboot_script "' + $lua + '" -snapshot_directory snap > "' + $out + '" 2>&1 < nul"'
$p = Start-Process cmd.exe -ArgumentList $cmd -WindowStyle Hidden -PassThru
if (-not $p.WaitForExit(600000)) { Stop-Process -Id $p.Id -Force; throw 'no exit after 10 minutes' }
Get-Content -LiteralPath (Join-Path $Pack 'gate-times.txt')
Get-ChildItem -LiteralPath (Join-Path $Pack 'snap') -Recurse -Filter *.png | Select-Object FullName, Length
