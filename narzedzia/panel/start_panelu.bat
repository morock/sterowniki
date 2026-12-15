@echo off
rem Bociek Panel: przy pierwszym uruchomieniu tworzy środowisko Pythona i instaluje zeroconf.
chcp 65001 >nul
cd /d "%~dp0"
if not exist .venv\Scripts\python.exe (
  echo Tworzę środowisko Pythona w .venv ...
  py -3 -m venv .venv 2>nul || python -m venv .venv
)
.venv\Scripts\python.exe -m pip install -q --disable-pip-version-check -r requirements.txt
.venv\Scripts\python.exe bociek_panel.py %*
pause
