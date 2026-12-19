@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem Main post-build entry for STM32F446RE.
rem Kept device-specific: artifact names, bootloader/merge choices, and future
rem image rules belong here. Common staging/hash logic lives in Tools/build.
rem
rem The toolchain Debug intermediate directory holds the debug/flash image;
rem Output holds the versioned artifacts for distribution/release traceability.
rem
rem Usage:
rem   Build_STM32F446RE.bat <toolchain> <artifact_dir> <output_dir>

if "%~3"=="" goto usage

set "TOOLCHAIN=%~1"
set "SOURCE=%~2"
set "OUTPUT=%~3"
set "ROOT=%~dp0..\.."
set "PYTHON=python"

where %PYTHON% >nul 2>nul
if errorlevel 1 (
    echo ERROR: Python is required for artifact staging.
    exit /b 1
)

%PYTHON% "%ROOT%\Tools\build\stage_artifacts.py" ^
    --toolchain "%TOOLCHAIN%" ^
    --role app ^
    --mcu STM32F446RE ^
    --board NUCLEO-F446RE ^
    --artifact-base NUCLEO_F446RE ^
    --model-header "%ROOT%\Projects\NUCLEO_F446RE\Src\model_defines.h" ^
    --source "%SOURCE%" ^
    --output "%OUTPUT%"
if errorlevel 1 exit /b 1

if exist "%OUTPUT%\checksums.previous.xor16" (
    call "%ROOT%\Tools\build\compare_checksums.bat" ^
        "%OUTPUT%\checksums.previous.xor16" ^
        "%OUTPUT%\checksums.xor16" ^
        > "%OUTPUT%\checksum-compare.txt"
    set "COMPARE_RC=!ERRORLEVEL!"
    type "%OUTPUT%\checksum-compare.txt"
) else (
    echo CHECKSUM COMPARE: BASELINE_CREATED
)

rem Bootloader merge hook:
rem when a bootloader is introduced, merge app + bootloader here, then stage
rem both pre-merge images and the merged image with distinct role values.

exit /b 0

:usage
echo Usage: %~nx0 ^<toolchain^> ^<artifact_dir^> ^<output_dir^>
echo Example: %~nx0 cubeide . ..\Output
exit /b 2
