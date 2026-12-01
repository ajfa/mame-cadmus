# Assembles the Windows pack folder: start-cadmus.bat, instructions.txt, mame\cadmus.exe,
# roms\cadmus\minitor_r900-323.bin, disk\munix.chd (+ munix.7z backup if 7-Zip is found),
# optionally tape\munix.tap, and ini\ui.ini (hides MAME's red "not working" warning page).
#
#   .\make-pack.ps1 -Exe ..\mame\cadmus.exe -Rom minitor_r900-323.bin -Disk munix.chd -Out "Cadmus MUNIX V.3"
param(
    [Parameter(Mandatory)][string]$Exe,
    [Parameter(Mandatory)][string]$Rom,
    [Parameter(Mandatory)][string]$Disk,
    [Parameter(Mandatory)][string]$Out,
    [string]$Tape
)
$ErrorActionPreference = 'Stop'
if (Test-Path -LiteralPath $Out) { throw "$Out already exists" }
$here = $PSScriptRoot
foreach ($d in 'mame', 'roms\cadmus', 'disk', 'ini') { New-Item -ItemType Directory -Force (Join-Path $Out $d) | Out-Null }
# written with CRLF whatever the checkout did: cmd.exe misreads ^ continuations on LF lines
foreach ($f in 'start-cadmus.bat', 'instructions.txt') {
    $text = (Get-Content -LiteralPath (Join-Path $here $f) -Raw) -replace "`r?`n", "`r`n"
    [IO.File]::WriteAllText((Join-Path (Resolve-Path -LiteralPath $Out).Path $f), $text, [Text.Encoding]::ASCII)
}
Copy-Item -LiteralPath $Exe (Join-Path $Out 'mame\cadmus.exe')
Copy-Item -LiteralPath $Rom (Join-Path $Out 'roms\cadmus\minitor_r900-323.bin')
Copy-Item -LiteralPath $Disk (Join-Path $Out 'disk\munix.chd')
if ($Tape) {
    New-Item -ItemType Directory -Force (Join-Path $Out 'tape') | Out-Null
    Copy-Item -LiteralPath $Tape (Join-Path $Out 'tape\munix.tap')
}
Set-Content -LiteralPath (Join-Path $Out 'ini\ui.ini') -Value "[ui]`r`nskip_warnings 1" -NoNewline -Encoding ascii

$sha = (Get-FileHash -LiteralPath (Join-Path $Out 'roms\cadmus\minitor_r900-323.bin') -Algorithm SHA1).Hash
if ($sha -ne 'F53BD1797131ABB012F20CB59AE75F2E85D581C0') { Write-Warning "ROM SHA-1 is $sha, not the one MAME expects" }

$7z = @((Get-Command 7z -ErrorAction SilentlyContinue).Source, "$env:ProgramFiles\7-Zip\7z.exe") | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if ($7z) {
    Push-Location (Join-Path $Out 'disk')
    & $7z a -mx=9 munix.7z munix.chd | Out-Null
    Pop-Location
} else { Write-Warning '7-Zip not found: no disk\munix.7z backup' }
Get-ChildItem -LiteralPath $Out -Recurse -File | Select-Object @{ n = 'File'; e = { $_.FullName.Substring((Resolve-Path $Out).Path.Length + 1) } }, Length
