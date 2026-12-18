@echo off
rem ======================================================================
rem  TOLANA (NINE HANDS | DSP) - compilation locale du VST3 sous Windows
rem  Prerequis : Visual Studio 2022 (charge "Developpement Desktop en C++")
rem              CMake 3.22+ et Git dans le PATH
rem  JUCE 8.0.15 est telecharge automatiquement (depot public juce-framework).
rem  Pour utiliser un JUCE deja present :  COMPILER_WINDOWS.bat C:\chemin\vers\JUCE
rem ======================================================================
setlocal
cd /d "%~dp0"
set JUCEOPT=
if not "%~1"=="" set JUCEOPT=-DJUCE_DIR="%~1"
cmake -B build -G "Visual Studio 17 2022" -A x64 %JUCEOPT% || goto :err
cmake --build build --config Release --parallel || goto :err
echo.
echo  OK : build\Tolana_artefacts\Release\VST3\Tolana.vst3
echo  Copiez ce dossier dans C:\Program Files\Common Files\VST3\ puis Re-scan dans Reaper.
pause
exit /b 0
:err
echo.
echo  ECHEC de la compilation (voir les messages ci-dessus).
pause
exit /b 1
