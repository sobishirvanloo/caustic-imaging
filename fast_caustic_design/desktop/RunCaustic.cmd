@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
if not exist "caustic_project_config.json" goto failed
if not exist "build_caustic_project.py" goto failed
set "venv=.caustic-venv\Scripts\python.exe"
if exist "%venv%" goto check

call :find_python
if not defined PYCMD goto nopython
echo Using Python: %PYCMD%
%PYCMD% -I -m venv .caustic-venv || goto failed

:check
"%venv%" -I -c "import importlib.metadata as m, numpy, PIL; assert m.version('zospy') == '2.2.0'" 2>nul && goto build
echo Installing Zemax automation packages (first run only)...
"%venv%" -I -m pip install zospy==2.2.0 pillow numpy || goto failed

:build
echo Building, ray-tracing, and opening Zemax output automatically...
"%venv%" -I -u build_caustic_project.py --open-zmx || goto failed
echo Completed! The verification report and caustic_project.zmx were opened automatically.
echo See latest_trace.txt for the output folder path.
popd
if not "%CAUSTIC_NO_PAUSE%"=="1" pause
exit /b 0

:find_python
set "PYCMD="
python -I -c "import sys; sys.exit(not ((3,10) <= sys.version_info[:2] < (3,15) and sys.maxsize > 2**32))" >nul 2>&1 && (set "PYCMD=python" & exit /b 0)
py -3 -I -c "import sys; sys.exit(not ((3,10) <= sys.version_info[:2] < (3,15) and sys.maxsize > 2**32))" >nul 2>&1 && (set "PYCMD=py -3" & exit /b 0)
for /d %%D in ("%LOCALAPPDATA%\Programs\Python\Python3*") do (
    if exist "%%~D\python.exe" (
        "%%~D\python.exe" -I -c "import sys; sys.exit(not ((3,10) <= sys.version_info[:2] < (3,15) and sys.maxsize > 2**32))" >nul 2>&1 && (set PYCMD="%%~D\python.exe" & exit /b 0)
    )
)
exit /b 1

:nopython
echo 64-bit Python 3.10-3.14 was not found on this machine.
echo Install Python from https://www.python.org/downloads/windows/ and retry.
goto failed

:failed
echo Build failed. Check the complete export, 64-bit Python 3.10-3.14, network and OpticStudio API license.
popd
if not "%CAUSTIC_NO_PAUSE%"=="1" pause
exit /b 1
