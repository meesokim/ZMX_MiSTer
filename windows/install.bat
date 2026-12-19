@echo off
setlocal EnableDelayedExpansion
chcp 65001 >nul 2>&1

echo ============================================================
echo   ZMX_MiSTer Windows SD Card Installer
echo ============================================================
echo.

set "PKG_DIR=%~dp0sd_root"
if not exist "%PKG_DIR%\MiSTer" (
    echo [ERROR] sd_root\MiSTer 파일을 찾을 수 없습니다.
    echo 압축을 모두 푼 뒤 install.bat을 실행해 주세요.
    pause
    exit /b 1
)

echo [1] 연결된 드라이브에서 MiSTer SD 카드를 검색하는 중...
set "FOUND_DRIVES="
for %%D in (D E F G H I J K L M N O P Q R S T U V W X Y Z) do (
    if exist "%%D:\menu.rbf" (
        echo     - 발견: %%D:\ ^(menu.rbf 확인^)
        set "FOUND_DRIVES=!FOUND_DRIVES! %%D"
    ) else if exist "%%D:\MiSTer" (
        echo     - 발견: %%D:\ ^(MiSTer 확인^)
        set "FOUND_DRIVES=!FOUND_DRIVES! %%D"
    )
)

echo.
set "TARGET_DRIVE="
set /p "TARGET_DRIVE=MiSTer SD 카드의 드라이브 문자를 입력하세요 (예: E): "
if "%TARGET_DRIVE%"=="" (
    echo [ERROR] 드라이브 문자가 입력되지 않았습니다.
    pause
    exit /b 1
)

set "TARGET_DRIVE=%TARGET_DRIVE:~0,1%"
set "TARGET_ROOT=%TARGET_DRIVE%:\"

if not exist "%TARGET_ROOT%" (
    echo [ERROR] %TARGET_ROOT% 드라이브를 찾을 수 없습니다.
    pause
    exit /b 1
)

if not exist "%TARGET_ROOT%menu.rbf" if not exist "%TARGET_ROOT%MiSTer" if not exist "%TARGET_ROOT%_Computer" (
    echo.
    echo [WARNING] %TARGET_ROOT% 에서 MiSTer SD 카드 기본 파일^(menu.rbf / MiSTer / _Computer^)이 보이지 않습니다.
    set /p "CONFIRM=정말 %TARGET_ROOT% 에 설치하시겠습니까? (Y/N): "
    if /i not "!CONFIRM!"=="Y" (
        echo 설치를 취소했습니다.
        pause
        exit /b 0
    )
)

echo.
echo [2] 파일 복사를 시작합니다 -> %TARGET_ROOT%
echo.

if exist "%TARGET_ROOT%MiSTer" (
    echo   - 기존 MiSTer 백업 -> %TARGET_ROOT%MiSTer.bak
    copy /Y "%TARGET_ROOT%MiSTer" "%TARGET_ROOT%MiSTer.bak" >nul
)

echo   - 복사 중: MiSTer -^> %TARGET_ROOT%MiSTer
copy /Y "%PKG_DIR%\MiSTer" "%TARGET_ROOT%MiSTer" >nul
if errorlevel 1 (
    echo [ERROR] MiSTer 복사에 실패했습니다.
    pause
    exit /b 1
)

if exist "%PKG_DIR%\zmxdrive.zxm" (
    echo   - 복사 중: zmxdrive.zxm -^> %TARGET_ROOT%zmxdrive.zxm
    copy /Y "%PKG_DIR%\zmxdrive.zxm" "%TARGET_ROOT%zmxdrive.zxm" >nul
    if errorlevel 1 (
        echo [ERROR] zmxdrive.zxm 복사에 실패했습니다.
        pause
        exit /b 1
    )
)

if exist "%PKG_DIR%\_Computer\*.rbf" (
    if not exist "%TARGET_ROOT%_Computer" (
        mkdir "%TARGET_ROOT%_Computer"
    )
    for %%F in ("%PKG_DIR%\_Computer\*.rbf") do (
        echo   - 복사 중: _Computer\%%~nxF -^> %TARGET_ROOT%_Computer\%%~nxF
        copy /Y "%%~fF" "%TARGET_ROOT%_Computer\%%~nxF" >nul
        if errorlevel 1 (
            echo [ERROR] %%~nxF 복사에 실패했습니다.
            pause
            exit /b 1
        )
    )
)

echo.
echo ============================================================
echo   설치가 완료되었습니다!
echo ============================================================
echo.
echo [다음 단계]
echo  1. 작업 표시줄에서 SD 카드를 '안전하게 제거'하세요.
echo  2. SD 카드를 MiSTer 기기에 장착하고 전원을 켜세요.
echo  3. Computer -^> MSX 코어를 실행하면 ZMX Drive가 동작합니다.
echo.
pause
