@echo off
setlocal EnableExtensions

rem Print checksum trailers from one or more Output directories.
rem Usage: checksum_trailer.bat <output-dir> [<output-dir> ...]

if "%~1"=="" (
    echo Usage: %~nx0 ^<output-dir^> [^<output-dir^> ...]
    exit /b 2
)

python "%~dp0checksum_trailer.py" %*
exit /b %ERRORLEVEL%
