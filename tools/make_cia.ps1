# Builds nt3ds_runtime.cia from the ELF. Needs makerom and bannertool (put them in tools\cia\ or on PATH).
# Usage: powershell -File tools\make_cia.ps1 [-Audio meta\banner.wav]
param([string]$Audio = "meta\banner.wav", [string]$Cgfx = "meta\banner.cgfx")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
function Find-Tool($name) {
    $local = Join-Path $root "tools\cia\$name.exe"
    if (Test-Path $local) { return $local }
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    throw "No encuentro $name. Colocalo en tools\cia\ o en el PATH."
}
$makerom = Find-Tool "makerom"
$bannertool = Find-Tool "bannertool"
if (-not (Test-Path "nt3ds_runtime.elf")) { throw "Falta nt3ds_runtime.elf: compila primero con make." }
New-Item -ItemType Directory -Force "build\cia" | Out-Null
# The banner is the animated 3D one (-Cgfx <file> for another); -Cgfx "" uses the flat image.
if ($Cgfx -and -not (Test-Path $Cgfx)) { throw "Falta el banner animado: $Cgfx" }
$image = if ($Cgfx) { @("-ci", $Cgfx) } else { @("-i", "meta\banner.png") }
$bnrArgs = @("makebanner") + $image + @("-o", "build\cia\banner.bnr")
# bannertool needs a tune: without one a silent WAV is made (PowerShell drops an empty -ca "").
if (-not (Test-Path $Audio)) {
    Write-Warning "Sin audio: $Audio no existe; el banner quedara en silencio."
    $Audio = Join-Path $root "build\cia\silence.wav"
    $bytes = 22050 * 2   # one second, 22050 Hz, mono, 16 bit
    $w = New-Object IO.BinaryWriter([IO.File]::Create($Audio))
    $w.Write([char[]]"RIFF"); $w.Write([int](36 + $bytes)); $w.Write([char[]]"WAVEfmt ")
    $w.Write([int]16); $w.Write([int16]1); $w.Write([int16]1); $w.Write([int]22050); $w.Write([int]44100)
    $w.Write([int16]2); $w.Write([int16]16); $w.Write([char[]]"data"); $w.Write([int]$bytes)
    $w.Write((New-Object byte[] $bytes)); $w.Close()
}
$bnrArgs += @("-a", $Audio)
& $bannertool @bnrArgs
if ($LASTEXITCODE -ne 0) { throw "bannertool makebanner fallo" }
& $bannertool makesmdh -i meta\icon.png -s "Nuclear Throne 3DS" -l "Nuclear Throne for Nintendo 3DS" -p "NessunaFiore" -o build\cia\icon.icn
if ($LASTEXITCODE -ne 0) { throw "bannertool makesmdh fallo" }
& $makerom -f cia -o nt3ds_runtime.cia -elf nt3ds_runtime.elf -rsf meta\nt3ds.rsf -icon build\cia\icon.icn -banner build\cia\banner.bnr -exefslogo -target t -major 5 -minor 0 -micro 0 -DAPP_ROMFS=romfs
if ($LASTEXITCODE -ne 0) { throw "makerom fallo" }
Get-Item nt3ds_runtime.cia | Select-Object Name, Length
