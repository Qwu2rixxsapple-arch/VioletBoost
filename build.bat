@echo off
rem Usage: build.bat C:\Qt\6.8.0\msvc2022_64
rem Produces: dist\ (portable folder), VioletBoost-portable.zip and, if Inno Setup is installed, installer_out\VioletBoost-Setup.exe
setlocal
set QT=%~1
if "%QT%"=="" set QT=%QTDIR%
if "%QT%"=="" (echo Specify Qt path, e.g. build.bat C:\Qt\6.8.0\msvc2022_64 & exit /b 1)

cmake -S . -B build -A x64 -DCMAKE_PREFIX_PATH="%QT%" || exit /b 1
cmake --build build --config Release || exit /b 1

if exist dist rmdir /s /q dist
mkdir dist
copy /y build\Release\VioletBoost.exe dist\ >nul
"%QT%\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --compiler-runtime dist\VioletBoost.exe || exit /b 1

powershell -NoProfile -Command "Compress-Archive -Path dist\* -DestinationPath VioletBoost-portable.zip -Force"

set ISCC="%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if exist %ISCC% (
  %ISCC% installer\VioletBoost.iss || exit /b 1
  echo Installer: installer_out\VioletBoost-Setup.exe
) else (
  echo Inno Setup not found - installer skipped. Portable build is in dist\ and VioletBoost-portable.zip
)
echo Done.
