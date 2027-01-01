@echo off
setlocal EnableExtensions

rem Reusable STM32 target wrapper (probe/flash/read/observe) using
rem STM32CubeProgrammer CLI. Usage: target.bat [global options]
rem   <info^|flash^|read32^|regs^|blink> [options]
rem Every argument is forwarded to Tools/hw/target.py. The wrapper uses uv when
rem it is installed and falls back to the python on PATH.

set "HERE=%~dp0"
set "ROOT=%HERE%..\.."
for %%d in ("%ROOT%") do set "ROOT=%%~fd"

where uv >nul 2>nul
if errorlevel 1 goto no_uv
uv run --quiet --project "%ROOT%" python "%HERE%target.py" %*
exit /b %ERRORLEVEL%

:no_uv
where python >nul 2>nul
if errorlevel 1 (
    echo ERROR: Python 3.11+ or uv is required to run %~nx0.
    exit /b 1
)
echo Note: uv not found; using python from PATH.
python "%HERE%target.py" %*
exit /b %ERRORLEVEL%
