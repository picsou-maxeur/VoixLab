@echo off
REM Compile VoixLab avec Visual Studio 2022 (outils C++ installes).
REM Le .exe final se trouve dans build\VoixLab_artefacts\Release\VoixLab.exe

cmake -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto :error
cmake --build build --config Release
if errorlevel 1 goto :error

echo.
echo OK : build\VoixLab_artefacts\Release\VoixLab.exe
pause
exit /b 0

:error
echo.
echo La compilation a echoue. Verifie que Visual Studio 2022 (charge de travail
echo "Developpement Desktop en C++") et CMake sont installes.
pause
exit /b 1
