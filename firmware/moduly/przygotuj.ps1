# Przygotowuje katalog kompilacji wspólnego programu (2,8"): wszystkie pliki z firmware\moduly.
# secrets.yaml w katalogu kompilacji zostaje (nie jest kopiowany ani nadpisywany).
# Uzycie (z dowolnego miejsca):  .\przygotuj.ps1 [-Cel sciezka]
# 7" i 4,3": python plytki\7\przygotuj7.py  /  python plytki\43\przygotuj43.py
param([string]$Cel = "$env:USERPROFILE\dev\esphome-kociol28")
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $Cel | Out-Null
Get-ChildItem "$PSScriptRoot\*" -Include *.yaml, *.h, podzial_awaryjny.csv, changelog.txt -Exclude secrets.yaml -File | Copy-Item -Destination $Cel -Force
Copy-Item "$PSScriptRoot\skladniki" -Destination $Cel -Recurse -Force
if (-not (Test-Path "$Cel\secrets.yaml")) { Write-Warning "Brak secrets.yaml w $Cel - skopiuj z $env:USERPROFILE\dev\esphome-espminia" }
elseif (-not (Select-String -Path "$Cel\secrets.yaml" -Pattern '^pogoda_miasto:' -Quiet)) { Write-Warning "Dopisz do secrets.yaml: pogoda_miasto, pogoda_lat, pogoda_lon (wzor: secrets.przyklad.yaml)" }
Write-Output "Gotowe: $((Resolve-Path $Cel).Path)"
