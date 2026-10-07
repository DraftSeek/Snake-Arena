@echo off
REM ---- Snake Arena build script -------------------------------------------
REM Requires w64devkit (g++ 16.2.0) at D:\w64devkit-x64\w64devkit\bin
REM and Python 3.13 at D:\Python3.13\python.exe (for build.py + icon scripts).
setlocal
set ROOT=%~dp0
set TMP=%ROOT%_tmp
set TEMP=%ROOT%_tmp
if not exist "%TMP%" mkdir "%TMP%"

echo [1/4] concatenating src/part*.h -^> Snake.cpp
D:\Python3.13\python.exe "%ROOT%build.py" || goto :err

set PATH=D:\w64devkit-x64\w64devkit\bin;%PATH%

REM ---- [2/4] application icon --------------------------------------------
REM Regenerated every build so the .ico can never drift from make_icon.py.
REM Produces icon\snake.ico + icon\snake_icon.png (multi-size: 256..16).
echo [2/4] generating application icon
pushd "%ROOT%icon"
D:\Python3.13\python.exe make_icon.py || (popd & goto :err)
D:\Python3.13\python.exe make_mark.py || (popd & goto :err)

REM ---- [3/4] resource script -> object -----------------------------------
REM Bundles the icon, the version resource, and the application manifest.
REM The manifest is what stops Windows Game Bar from probing the window and
REM popping "no app can open this ms-gamingoverlay link".
echo [3/4] compiling resources (icon + version + manifest)
windres -i snake.rc -o snake_res.o || (popd & goto :err)
popd

REM ---- [4/4] compile + link ----------------------------------------------
echo [4/4] compiling and linking
g++ -std=c++17 -O2 -Wall -Wformat -mwindows "%ROOT%Snake.cpp" "%ROOT%icon\snake_res.o" ^
    -o "%ROOT%Snake.exe" ^
    -lgdi32 -luser32 -lwinmm -static -static-libgcc -static-libstdc++ || goto :err

echo.
echo BUILD OK -^> Snake.exe
echo.
echo Optional checks:
echo   Snake.exe --shot out.bmp ^<seconds^> ^<action^>   headless sim + BMP
echo   Snake.exe --audio out.raw ^<seconds^> ^<mode^>    offline soundtrack render
echo   Snake.exe --audiotest ^<seconds^>                 live waveOut stream check
exit /b 0

:err
echo.
echo BUILD FAILED
exit /b 1
