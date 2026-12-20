@echo off
rem ===================================================================
rem  Hush (NINE HANDS | DSP) - compilation locale Windows
rem  Meme chaine que le build GitHub : CMake + Visual Studio 2022, JUCE 8.0.15
rem  Prerequis : Visual Studio 2022 (charge "Developpement Desktop en C++"),
rem              CMake 3.22 ou plus (JUCE est telecharge au premier build, sans git).
rem  Sans Internet : mettez le dossier JUCE 8.0.15 dans Hush\JUCE.
rem  Option : build_windows.bat install  -> copie aussi le .vst3 dans
rem           C:\Program Files\Common Files\VST3 (lancer en administrateur)
rem ===================================================================
setlocal
cd /d "%~dp0"

where cmake >nul 2>nul || (echo [Hush] CMake introuvable : installez-le depuis https://cmake.org/download/ & goto :fail)

rem un dossier trop long fait echouer la decompression de JUCE (limite de 260 caracteres de Windows)
set "HERE=%CD%"
if not "%HERE:~90%"=="" echo [Hush] Attention : chemin long (%HERE%). En cas d'erreur, deplacez le dossier vers C:\Hush

rem une configuration precedente ratee peut bloquer : on repart de zero
if exist build\_deps\juce-subbuild rmdir /s /q build\_deps\juce-subbuild
if exist build\CMakeCache.txt if not exist build\_deps\juce-src\CMakeLists.txt rmdir /s /q build

echo [Hush] Configuration...
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto :fail

echo [Hush] Compilation (Release)...
cmake --build build --config Release --parallel || goto :fail

set "OUT=build\Hush_artefacts\Release\VST3\Hush.vst3"
if not exist "%OUT%" (echo [Hush] Plugin introuvable apres la compilation & goto :fail)

if not exist dist mkdir dist
if exist "dist\Hush.vst3" rmdir /s /q "dist\Hush.vst3"
xcopy /e /i /q /y "%OUT%" "dist\Hush.vst3" >nul
echo [Hush] OK : dist\Hush.vst3

if /i "%~1"=="install" (
    xcopy /e /i /q /y "%OUT%" "%CommonProgramFiles%\VST3\Hush.vst3" >nul && echo [Hush] Installe dans %CommonProgramFiles%\VST3 || echo [Hush] Copie impossible : relancez en administrateur
)
echo.
echo Copiez dist\Hush.vst3 dans C:\Program Files\Common Files\VST3 puis relancez un scan des plugins dans Reaper.
pause
exit /b 0

:fail
echo.
echo [Hush] La compilation a echoue.
pause
exit /b 1
