@echo off
cd /d "%~dp0"
py -3.10 -m venv venv
if errorlevel 1 (
  echo No se encontro Python 3.10. Instalalo desde python.org y volve a ejecutar este archivo.
  pause
  exit /b 1
)
venv\Scripts\python -m pip install --upgrade pip
venv\Scripts\python -m pip install -r requirements.txt
echo.
echo Listo. Ya podes cerrar esta ventana.
pause