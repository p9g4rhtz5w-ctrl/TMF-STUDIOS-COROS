@echo off
REM Requiere Visual Studio 2022 (Desarrollo para el escritorio con C++), CMake y Git
cd /d "%~dp0"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 || goto error
cmake --build build --config Release --parallel || goto error
echo.
echo LISTO. Los plugins estan en build\TMFCoros_artefacts\Release y build\TMFCorosFX_artefacts\Release
pause
exit /b 0
:error
echo Fallo la compilacion. Copia el primer error que aparezca arriba.
pause
exit /b 1
