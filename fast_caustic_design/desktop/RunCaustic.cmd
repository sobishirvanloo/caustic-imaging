@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
if not exist "caustic_project_config.json" goto failed
if not exist "build_caustic_project.py" goto failed
set "venv=.caustic-venv\Scripts\python.exe"
if exist "%venv%" goto check
python -I -c "import sys; sys.exit(not ((3,10) <= sys.version_info[:2] < (3,15) and sys.maxsize > 2**32))" || goto failed
python -I -m venv .caustic-venv || goto failed
:check
"%venv%" -I -c "import importlib.metadata as m, numpy, PIL; assert m.version('zospy') == '2.2.0'" 2>nul && goto build
"%venv%" -I -m pip install zospy==2.2.0 pillow numpy || goto failed
:build
"%venv%" -I -u build_caustic_project.py || goto failed
echo Completed. Open caustic_project.zmx in the trace folder printed above.
popd
pause
exit /b 0
:failed
echo Build failed. Check the complete export, 64-bit Python 3.10-3.14, network and OpticStudio API license.
popd
pause
exit /b 1
