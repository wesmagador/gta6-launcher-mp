@echo off
setlocal
cd /d "%~dp0"

set "ZIG=D:\Programas\Zip\zig.exe"
set "ZIG_GLOBAL_CACHE_DIR=%~dp0build\zig-global"
set "ZIG_LOCAL_CACHE_DIR=%~dp0build\zig-local"

if not exist build mkdir build
if not exist dist mkdir dist

set "BUILD_WARN=0"

echo [1/2] Compilando recursos src\launcher.rc...
"%ZIG%" rc /I src /fo build\launcher.res src\launcher.rc
if errorlevel 1 exit /b 1

echo [2/2] Compilando dist\ViceMPLauncher.exe...
"%ZIG%" c++ -target x86_64-windows-gnu -std=c++17 -O2 -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DNOMINMAX -Wall -Wextra -Wno-unknown-pragmas src\launcher.cpp build\launcher.res -o build\ViceMPLauncher.exe -luser32 -lgdi32 -lcomctl32 -lcomdlg32 -lshell32 -lole32 -lws2_32 -Wl,--subsystem,windows
if errorlevel 1 exit /b 1
copy /Y "build\ViceMPLauncher.exe" "dist\ViceMPLauncher.exe" >nul
if errorlevel 1 (
    echo [AVISO] Nao foi possivel sobrescrever dist\ViceMPLauncher.exe ^(feche o launcher se quiser atualizar^).
    set "BUILD_WARN=1"
)
if exist "D:\Jogos Portados\GTA 6" (
    copy /Y "build\ViceMPLauncher.exe" "D:\Jogos Portados\GTA 6\ViceMPLauncher.exe" >nul
    if errorlevel 1 (
        echo [AVISO] Nao foi possivel copiar para D:\Jogos Portados\GTA 6\ViceMPLauncher.exe ^(feche o launcher se estiver aberto^).
        set "BUILD_WARN=1"
    ) else (
        echo [OK] Copiado para D:\Jogos Portados\GTA 6\ViceMPLauncher.exe
    )
)

if "%BUILD_WARN%"=="1" (
    echo Build concluido com avisos ^(algum arquivo em uso foi ignorado^).
) else (
    echo Build concluido com sucesso!
)
exit /b 0
