# ZMX_MiSTer

**ZMX_MiSTer**는 MiSTer FPGA 위에서 MSX 코어(`MSX_MiSTer`), ZMX 브릿지 호스트(`Main_MiSTer`), 그리고 ZMXDrive 플러그인(`zmxdrive.zxm`)을 통합 빌드 및 배포하기 위한 협업용 저장소입니다.

## 저장소 구조

| 경로 | 설명 | 타입 |
| --- | --- | --- |
| `Main_MiSTer/` | MiSTer 메인 바이너리 (`zmx_service`, 한글 OSD 포함) | Git Submodule |
| `MSX_MiSTer/` | MSX FPGA 코어 (ZMX 브릿지 / MV2 오디오·비디오 버퍼 포함) | Git Submodule |
| `zmxdrive/` | `zmxdrive.zxm` 플러그인 소스 (SD/USB ROM/DSK/MV2 로더 및 매퍼) | 본 저장소 포함 |
| `Makefile` | 통합 빌드(`main`, `zmxdrive`, `fpga`, `dist`, `deploy`) | 본 저장소 포함 |
| `deploy.sh` | 타겟 MiSTer 기기로 SSH/SCP 자동 배포 스크립트 | 본 저장소 포함 |

---

## 1. 클론 및 서브모듈 초기화

```bash
git clone --recursive https://github.com/meesokim/ZMX_MiSTer.git
cd ZMX_MiSTer
```

이미 일반 `git clone`을 했다면 아래 명령으로 서브모듈을 초기화하세요:

```bash
make submodules
```

---

## 2. 빌드 환경 준비

- **ARM 크로스 컴파일러** (`arm-none-linux-gnueabihf-gcc`, GCC 10.2-2020.11):
  - `PATH`에 없다면 아래 명령으로 `Main_MiSTer/` 내부에 자동 다운로드/설치할 수 있습니다:
    ```bash
    make toolchain
    ```
- **Z80 Base ROM (`baserom`) 재빌드 시(선택)**: `sdcc`, `python3`
  - `baserom16.b`가 이미 포함되어 있으므로 `sdcc`가 없어도 `zmxdrive.zxm` ARM 빌드는 정상 동작합니다.
- **FPGA 코어(`.rbf`) 빌드 시(선택)**: Intel Quartus Prime Lite (17.0 이상, `quartus_sh`가 `PATH`에 있어야 함)

---

## 3. 빌드 방법

### (1) `MiSTer` + `zmxdrive.zxm` 전체 소프트웨어 빌드

```bash
make
```

개별 빌드도 가능합니다:

```bash
make main       # Main_MiSTer/bin/MiSTer 빌드
make zmxdrive   # zmxdrive/zmxdrive.zxm 빌드 (병렬 빌드 금지 규칙 자동 준수)
```

### (2) MSX FPGA 코어(`.rbf`) 빌드 (선택)

```bash
make fpga       # MSX_MiSTer/output_files/MSX.rbf 생성
```

### (3) 배포용 패키지 디렉토리(`dist/`) 생성

```bash
make dist
```

---

## 4. 타겟 MiSTer 기기에 배포

실행 중인 `MiSTer` 프로세스를 종료한 뒤 파일을 복사하고 재부팅해야 합니다. `deploy.sh`가 이 과정을 자동으로 수행합니다.

```bash
# 기본 IP (192.168.0.134)로 배포
make deploy

# 다른 IP 지정
make deploy MISTER_HOST=192.168.0.100
# 또는
./deploy.sh 192.168.0.100
```

비밀번호 입력을 자동화하려면 프로젝트 루트에 `.env` 파일을 만들고 `sshpass`를 설치할 수 있습니다 (`.env`는 `.gitignore`에 등록되어 있습니다):

```bash
echo 'MISTER_PASS="your_password"' > .env
```

---

## 5. 서브모듈 최신화 / 협업 워크플로우

- `Main_MiSTer` 또는 `MSX_MiSTer` 서브모듈에서 작업 후 커밋/푸시한 뒤, 루트 `ZMX_MiSTer`에서도 서브모듈 커밋 포인터를 업데이트하여 푸시하세요:

```bash
git add Main_MiSTer MSX_MiSTer
git commit -m "Update submodule pointers"
git push
```
