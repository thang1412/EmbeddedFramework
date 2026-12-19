@echo off
setlocal EnableExtensions

rem Compare two checksum manifests by content hash, not by filename.
rem Usage: compare_checksums.bat <manifest_a> <manifest_b>

if "%~2"=="" goto usage

python "%~dp0compare_checksums.py" "%~1" "%~2"
exit /b %ERRORLEVEL%

:usage
echo Usage: %~nx0 ^<manifest_a^> ^<manifest_b^>
exit /b 2
