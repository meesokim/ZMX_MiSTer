@echo off
setlocal EnableDelayedExpansion
chcp 65001 >nul 2>&1

echo ============================================================
echo   ZMX_MiSTer Windows SSH/SCP Network Installer
echo ============================================================
echo.

set "PKG_DIR=%~dp0sd_root"
if not exist "%PKG_DIR%\MiSTer" (
    echo [ERROR] sd_root\MiSTer 파일을 찾을 수 없습니다.
    echo 압축을 모두 푼 뒤 ssh_install.bat을 실행해 주세요.
    pause
    exit /b 1
)

where ssh >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Windows OpenSSH 클라이언트^(ssh^)를 찾을 수 없습니다.
    echo Windows 설정 -^> 선택적 기능에서 'OpenSSH 클라이언트'를 설치해 주세요.
    pause
    exit /b 1
)

where scp >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Windows OpenSSH 클라이언트^(scp^)를 찾을 수 없습니다.
    pause
    exit /b 1
)

echo [안내] MiSTer 런처 화면(OSD/네트워크 정보)에서 확인한 IP 주소를 입력해 주세요.
set "DEFAULT_HOST=192.168.0.134"
set "MISTER_HOST="
set /p "MISTER_HOST=MiSTer 런처에서 확인한 IP 주소를 입력하세요 [기본값: %DEFAULT_HOST%]: "
if "%MISTER_HOST%"=="" set "MISTER_HOST=%DEFAULT_HOST%"

set "DEFAULT_USER=root"
set "MISTER_USER="
set /p "MISTER_USER=SSH 사용자명을 입력하세요 [기본값: %DEFAULT_USER%]: "
if "%MISTER_USER%"=="" set "MISTER_USER=%DEFAULT_USER%"

set "TARGET=%MISTER_USER%@%MISTER_HOST%"
set "SSH_OPTS=-o StrictHostKeyChecking=accept-new"

echo.
echo 대상 기기: %TARGET%
echo [안내] 비밀번호 입력 창이 나오면 1 을 입력해 주세요. (파일 전송 시 여러 번 입력할 수 있습니다.)
echo.

echo [1/4] 실행 중인 MiSTer 프로세스 종료 중...
ssh %SSH_OPTS% %TARGET% "killall MiSTer 2>/dev/null || true; mkdir -p /media/fat/_Computer; sleep 1"
if errorlevel 1 (
    echo [ERROR] SSH 연결에 실패했습니다. IP 주소와 네트워크 연결을 확인하세요.
    pause
    exit /b 1
)

echo [2/4] MiSTer 복사 중 -^> /media/fat/MiSTer
scp %SSH_OPTS% "%PKG_DIR%\MiSTer" "%TARGET%:/media/fat/MiSTer"
if errorlevel 1 (
    echo [ERROR] MiSTer 복사에 실패했습니다.
    pause
    exit /b 1
)

if exist "%PKG_DIR%\zmxdrive.zxm" (
    echo [3/4] zmxdrive.zxm 복사 중 -^> /media/fat/zmxdrive.zxm
    scp %SSH_OPTS% "%PKG_DIR%\zmxdrive.zxm" "%TARGET%:/media/fat/zmxdrive.zxm"
    if errorlevel 1 (
        echo [ERROR] zmxdrive.zxm 복사에 실패했습니다.
        pause
        exit /b 1
    )
)

if exist "%PKG_DIR%\_Computer\*.rbf" (
    for %%F in ("%PKG_DIR%\_Computer\*.rbf") do (
        echo [4/4] %%~nxF 복사 중 -^> /media/fat/_Computer/%%~nxF
        scp %SSH_OPTS% "%%~fF" "%TARGET%:/media/fat/_Computer/%%~nxF"
        if errorlevel 1 (
            echo [ERROR] %%~nxF 복사에 실패했습니다.
            pause
            exit /b 1
        )
    )
)

echo.
echo [완료] 파일 동기화 및 MiSTer 재부팅 중...
ssh %SSH_OPTS% %TARGET% "sync && reboot"

echo.
echo ============================================================
echo   SSH/SCP 설치 및 재부팅 요청이 완료되었습니다!
echo ============================================================
pause
