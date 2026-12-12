@echo off
setlocal
pushd "%~dp0"
set "TEMP=%CD%"
set "TMP=%CD%"
set "inc=old"
if /i "%1"=="new" set "inc=..\..\src\movement"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /fp:precise /I"%inc%" bench.cpp || exit /b 1
bench.exe
popd
