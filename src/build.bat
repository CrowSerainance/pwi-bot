@echo off
setlocal

set "VCVARS="
for %%P in (
    "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvarsall.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvarsall.bat"
) do (
    if exist %%~P (
        set "VCVARS=%%~P"
        goto :found
    )
)

echo ERROR: Visual Studio 2022 vcvarsall.bat not found.
exit /b 1

:found
call "%VCVARS%" x64 >nul
if errorlevel 1 exit /b 1

pushd "%~dp0"
cl /nologo /utf-8 /O2 /EHsc /std:c++17 /W3 /D_CRT_SECURE_NO_WARNINGS ^
    main.cpp ui.cpp config.cpp logger.cpp input.cpp memory.cpp bot.cpp trivia.cpp tinyexpr.c ^
    /Fe:"..\pwi-bot.exe" /link /SUBSYSTEM:WINDOWS ^
    user32.lib gdi32.lib gdiplus.lib dwmapi.lib comctl32.lib uxtheme.lib shell32.lib psapi.lib
set "ERR=%ERRORLEVEL%"
del /q *.obj 2>nul
popd

exit /b %ERR%
