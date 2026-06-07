@echo off
REM Drisa Installer
REM Installs Drisa Voice Assistant to C:\Drisa

echo ========================================
echo Drisa Voice Assistant - Installer
echo ========================================
echo.

REM Check if running as admin
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo ERROR: Please run as Administrator!
    pause
    exit /b 1
)

set INSTALL_DIR=C:\Drisa

REM Create directory structure
echo Creating directories...
mkdir "%INSTALL_DIR%" 2>nul
mkdir "%INSTALL_DIR%\models" 2>nul
mkdir "%INSTALL_DIR%\src\cpp" 2>nul
mkdir "%INSTALL_DIR%\src\python" 2>nul
mkdir "%INSTALL_DIR%\deps\raylib" 2>nul
mkdir "%INSTALL_DIR%\scripts" 2>nul

REM Copy files
echo Copying files...
xcopy /Y /E "%~dp0src\cpp\*" "%INSTALL_DIR%\src\cpp\"
xcopy /Y /E "%~dp0src\python\*" "%INSTALL_DIR%\src\python\"
xcopy /Y /E "%~dp0models\*" "%INSTALL_DIR%\models\"
xcopy /Y /E "%~dp0deps\raylib\*" "%INSTALL_DIR%\deps\raylib\"
xcopy /Y /E "%~dp0scripts\*" "%INSTALL_DIR%\scripts\"

REM Copy executables to root
xcopy /Y "%~dp0*.exe" "%INSTALL_DIR%\"
xcopy /Y "%~dp0*.dll" "%INSTALL_DIR%\"
xcopy /Y "%~dp0*.py" "%INSTALL_DIR%\"

REM Add to PATH
echo Adding to PATH...
setx /M PATH "%PATH%;%INSTALL_DIR%"

REM Register auto-start
echo Registering auto-start...
reg add "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v "Drisa" /t REG_SZ /d "%INSTALL_DIR%\drisa.exe" /f

echo.
echo ========================================
echo Installation complete!
echo Drisa installed to: %INSTALL_DIR%
echo.
echo Run 'drisa.exe' to start the assistant.
echo ========================================
pause
