@echo off
setlocal
cd /d "%~dp0"
if exist "local\runtime\Scripts\python.exe" goto runtime
where conda >nul 2>nul
if errorlevel 1 goto install
call conda run -n corn-leaf python -c "import flask, waitress, cv2" >nul 2>nul
if errorlevel 1 goto install
call conda run --no-capture-output -n corn-leaf python app.py %*
goto end
:install
python -m venv local\runtime
if errorlevel 1 goto fail
:runtime
local\runtime\Scripts\python.exe -c "import flask,waitress,cv2" >nul 2>nul
if not errorlevel 1 goto run
local\runtime\Scripts\python.exe -m pip install -r requirements.txt
if errorlevel 1 goto fail
:run
local\runtime\Scripts\python.exe app.py %*
:end
if not errorlevel 1 exit /b 0
:fail
echo Check Python 3.11/3.12, local model files and first-run Internet access.
pause
exit /b 1
