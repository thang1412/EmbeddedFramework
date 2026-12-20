@echo off
setlocal EnableExtensions

rem One-command headless clean build wrapper for any product under Projects/.
rem Usage: build_project.bat [--product <PRODUCT>] [--toolchain cubeide^|keil^|all]
rem                          [--runs N] [--timeout SECONDS] [--dry-run]
rem Every argument is forwarded to Tools/build/build_project.py. The wrapper
rem uses uv when it is installed and falls back to the python on PATH.

set "HERE=%~dp0"
set "ROOT=%HERE%..\.."
for %%d in ("%ROOT%") do set "ROOT=%%~fd"

where uv >nul 2>nul
if errorlevel 1 goto no_uv
uv run --quiet --project "%ROOT%" python "%HERE%build_project.py" %*
exit /b %ERRORLEVEL%

:no_uv
where python >nul 2>nul
if errorlevel 1 (
    echo ERROR: Python 3.11+ or uv is required to run %~nx0.
    exit /b 1
)
echo Note: uv not found; using python from PATH.
python "%HERE%build_project.py" %*
exit /b %ERRORLEVEL%
