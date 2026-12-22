# Przygotowuje katalog kompilacji: pliki Pogodynki 2,8" + pliki kotla.
# Uzycie (z dowolnego miejsca):  .\przygotuj.ps1 [-Cel sciezka]
param([string]$Cel = "$env:USERPROFILE\dev\esphome-kociol28")
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $Cel | Out-Null
$pog = "$PSScriptRoot\..\esphome-pogodynka"
Copy-Item "$pog\pogodynka.yaml", "$pog\*.h" $Cel -Force
Copy-Item "$PSScriptRoot\kociol.yaml", "$PSScriptRoot\turkus.yaml", "$PSScriptRoot\pogpiwnica.yaml", "$PSScriptRoot\bociek.yaml", "$PSScriptRoot\rybki.yaml", "$PSScriptRoot\pog-st7789.yaml", "$PSScriptRoot\czarny.yaml", "$PSScriptRoot\webasto.yaml", "$PSScriptRoot\miniw.yaml", "$PSScriptRoot\samochod.yaml", "$PSScriptRoot\pogpraca.yaml", "$PSScriptRoot\mobilna1.yaml", "$PSScriptRoot\nowy.yaml", "$PSScriptRoot\*.h", "$PSScriptRoot\changelog.txt", "$PSScriptRoot\.gitignore" $Cel -Force
if (-not (Test-Path "$Cel\secrets.yaml")) { Write-Warning "Brak secrets.yaml w $Cel - skopiuj z $env:USERPROFILE\dev\esphome-espminia" }
Write-Output "Gotowe: $((Resolve-Path $Cel).Path)"
