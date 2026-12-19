# ZMX_MiSTer

**ZMX_MiSTer**는 MiSTer FPGA의 MSX 코어(`MSX_MiSTer`) 위에서 **롬팩 실행과 MV2 플레이어 기능을 함께 제공하여, 실제 MSX 실기를 사용하는 것처럼 편하게 즐기기 위해 만든 프로젝트**입니다.

SD 카드나 USB 드라이브에 담아 둔 MSX 게임(`.rom`, `.zip`), 디스크 이미지(`.dsk`), MV2 동영상(`.mv2`)을 번거로운 변환 없이 원본 파일 그대로 실행할 수 있어, 레트로 환경의 불편함은 줄이고 즐기는 재미를 키우는 데 초점을 맞추었습니다.

---

## 프로젝트 배경과 설계 철학

### 1. RPMP의 실기 감성을 MiSTer로 계승
과거 **RPMP (Raspberry Pi as a MSX rom Pack)** 프로젝트에서는 라즈베리파이 제로(Raspberry Pi Zero)를 실제 MSX 카트리지 슬롯에 연결해 `.zip`, `.rom`, `.dsk` 파일을 실기에서 그대로 구동할 수 있도록 만들었습니다.  
`ZMX_MiSTer`는 그 RPMP의 핵심 코드와 동작 방식을 그대로 계승하여, MiSTer FPGA 환경 안에서도 실기에 롬팩을 꽂아 쓰던 그 경험과 기능을 자연스럽게 누릴 수 있도록 이식하고 MV2 플레이어 기능까지 확장했습니다.

### 2. `Main_MiSTer` 한글화와 최소 수정 원칙
ZMX 기능을 연동하기 위해 MiSTer의 메인 런처인 `Main_MiSTer`를 수정하는 과정에서, 우리나라 MSX 및 레트로 놀이 문화인 **한글화** 흐름에 발맞춰 한글 폰트와 일부 한글 OSD를 함께 적용했습니다.

동시에, `Main_MiSTer`에 너무 많은 수정이 쌓이면 원본(업스트림) `Main_MiSTer`의 업데이트를 따라가기 어려워집니다. 따라서 다음과 같은 원칙을 지킵니다:
- **기존 MiSTer의 모든 기능은 최대한 원본과 동일하게 유지**합니다.
- 원본 대비 변경 범위는 **한글화(폰트/OSD)**와 **ZMX Drive 연동(`zmx_service`)**에 꼭 필요한 최소한으로만 제한합니다.
- 실제 롬팩/디스크/MV2 처리 로직은 별도 동적 플러그인(`zmxdrive.zxm`)으로 분리하여 유지보수와 업스트림 병합이 수월하도록 설계했습니다.

---

## 시스템 동작 구조

![ZMX_MiSTer 시스템 아키텍처](docs/zmx_architecture.svg)

`ZMX_MiSTer`는 **HPS(ARM Cortex-A9 Linux)**의 편리한 파일 처리·스트리밍 능력과 **FPGA(`MSX_MiSTer`)**의 정확한 하드웨어 재현 능력을 MiSTer `EXT_BUS`(SPI)로 결합한 **하이브리드 카트리지 슬롯 브리지** 구조로 동작합니다.

1. **런처 탐색 및 가상 디스크(`.dsk`) 모드 — 실시간 슬롯 브리지**
   - MSX가 부팅되면 `zmxdrive.zxm`에 내장된 Z80 Base ROM(`baserom16.b`)이 카트리지 슬롯(Slot 1 또는 Slot 2)을 통해 MSX 화면에 파일 브라우저 런처를 띄웁니다.
   - MSX CPU가 카트리지 영역(`Page 1·2: 0x4000~0xBFFF`)이나 I/O 포트에 접근하면 FPGA의 `zmx_bridge`가 `cpu_wait_n`을 제어하고, `Main_MiSTer`의 `zmx_service`가 `EXT_BUS` SPI(`POLL / ADDR / RESP`)로 트랜잭션을 중계하여 `zmxdrive.zxm`(`msxread`/`msxwrite`)이 SD/USB 파일 탐색 및 가상 디스크(`.dsk`)를 실시간 처리합니다.
   - `Page 0`(BIOS)과 `Page 3`(Main RAM / 스택 / `0xFFFF`)은 FPGA 게이팅으로 보호하여 시스템 안정성을 유지합니다.

2. **게임 롬팩(`.rom` / `.zip`) 실행 — 고속 SDRAM 핸드오프 & 0 WAIT 하드웨어 구동**
   - 런처에서 게임을 선택하면 `zmxdrive.zxm`이 `.zip` 압축 해제와 매퍼 종류(`Konami SCC`, `ASCII-8K`, `Konami 4`, `ASCII-16K`, `Plain`, `Generic 8K`)를 판별합니다.
   - 이후 `CMD_ZMX_ROM_START / DATA / END` 프로토콜과 FPGA 8192-word FIFO를 통해 롬 전체를 MSX 코어의 SDRAM 카트리지 영역으로 초고속 스트리밍한 뒤 코어를 클린 리셋합니다.
   - 게임이 시작되면 `zmx_bridge`는 카트리지 메모리 가로채기를 해제하며, 이후 MSX CPU(Z80/R800)는 **0 WAIT 상태로 FPGA 하드웨어 매퍼(`megaram.vhd`)를 직접 구동**해 실기와 100% 동일한 속도로 게임을 실행합니다.

3. **MV2 동영상(`.mv2`) 재생 — VRAM DMA & 스테레오 오디오 스트리밍**
   - `zmxdrive.zxm`의 MV2 스트리머가 SD/USB의 `.mv2` 파일에서 VRAM 프레임과 16-bit 스테레오 PCM 오디오를 디코딩해 `CMD_ZMX_MV2_FRAME / AUDIO / SWAP` 경로로 FPGA에 스트리밍합니다.
   - FPGA `zmx_bridge`의 VRAM DMA 버퍼와 오디오 출력(`audio_l`/`audio_r`)이 `emsx_top`의 V9958 VDP 및 사운드 믹서와 결합되어 HDMI/Analog RGB로 매끄럽게 출력됩니다.

---

## 저장소 구조

| 경로 | 설명 | 타입 |
| --- | --- | --- |
| `Main_MiSTer/` | MiSTer 메인 바이너리 (업스트림 최소 패치: 한글 OSD/폰트, `zmx_service`) | Git Submodule |
| `MSX_MiSTer/` | MSX FPGA 코어 (`zmx_bridge`, 하드웨어 매퍼 핸드오프, MV2 VRAM/오디오 버퍼) | Git Submodule |
| `zmxdrive/` | `zmxdrive.zxm` 플러그인 소스 (RPMP 기반 ROM/ZIP/DSK/MV2 로더 및 `baserom16.b`) | 본 저장소 포함 |
| `docs/` | 시스템 아키텍처 다이어그램 (`zmx_architecture.svg`) | 본 저장소 포함 |
| `windows/` | Windows용 설치 스크립트 (`install.bat`, `ssh_install.bat`, `README_WINDOWS.txt`) | 본 저장소 포함 |
| `Makefile` | 통합 빌드(`main`, `zmxdrive`, `fpga`, `dist`, `win-zip`, `deploy`) | 본 저장소 포함 |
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

### (3) 배포용 패키지 디렉토리(`dist/`) 및 Windows 설치 ZIP 생성

```bash
make dist       # dist/ 디렉토리 생성
make win-zip    # dist/ZMX_MiSTer_Windows.zip 생성 (install.bat 포함)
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

## 5. Windows에서 MiSTer SD 카드 마운트 후 설치 가이드

네트워크 배포(`deploy.sh`) 대신 **MiSTer SD 카드를 Windows PC에 직접 꽂아서(마운트해서)** 설치하려면 `ZMX_MiSTer_Windows.zip` (`make win-zip`으로 생성)을 사용하면 편리합니다.

### (1) Windows 설치 패키지 다운로드
- **다운로드 페이지**: https://meesokim.github.io/ZMX_MiSTer/
- **직접 다운로드 (`ZMX_MiSTer_Windows.zip`)**: https://meesokim.github.io/ZMX_MiSTer/ZMX_MiSTer_Windows.zip

### (2) Windows에서 SD 카드 드라이브 확인하기
MiSTer SD 카드를 Windows 리더기에 연결하면 다음과 같이 보입니다:
- MiSTer SD 카드는 Linux 파티션과 데이터 파티션(FAT32/exFAT)으로 나뉘어 있으며, **Windows 탐색기에는 데이터 파티션 드라이브(예: `E:\`)만 표시**됩니다. (포맷하라는 창이 뜨는 숨겨진 파티션이 있더라도 절대 포맷하지 말고 취소하세요.)
- 정상적인 MiSTer 데이터 드라이브 루트(`E:\`)에는 `MiSTer`, `menu.rbf`, `_Computer` 폴더 등이 들어 있습니다.

### (2) 방법 A: `install.bat`로 SD 카드 자동 설치 (권장)
1. `ZMX_MiSTer_Windows.zip`의 압축을 임의의 폴더에 **모두 풉니다**. (ZIP 파일 안에서 바로 실행하면 동작하지 않습니다.)
2. 폴더 안의 **`install.bat`** 을 더블 클릭해 실행합니다.
3. 자동으로 검색된 MiSTer SD 카드 드라이브 문자를 확인한 뒤, 대상 드라이브 문자(예: `E`)를 입력하고 Enter를 누릅니다.
   - 기존 `E:\MiSTer` 파일은 `E:\MiSTer.bak` 으로 자동 백업됩니다.
   - `MiSTer`, `zmxdrive.zxm`, `_Computer\MSX_*.rbf` 파일이 지정된 위치에 자동 복사됩니다.

### (2-2) 방법 B: `ssh_install.bat`로 네트워크(SSH/SCP) 설치
SD 카드를 MiSTer에서 빼지 않고 Windows에서 네트워크로 바로 설치하려면 **`ssh_install.bat`** 을 실행하세요. (Windows 10/11 기본 내장 `ssh`/`scp` 사용)
1. 압축을 푼 폴더에서 **`ssh_install.bat`** 을 더블 클릭합니다.
2. **MiSTer 런처 화면에서 확인한 IP 주소**와 사용자명(기본값: `root`)을 입력합니다.
3. 비밀번호 입력 요청이 나오면 **`1`** 을 입력하세요. (파일 전송 단계마다 비밀번호를 다시 물을 수 있습니다.)
4. 실행 중인 `MiSTer` 프로세스 종료 → `/media/fat/` 경로로 파일 복사 → 자동 재부팅까지 한 번에 진행됩니다.

### (3) 방법 C: Windows 탐색기에서 수동 복사
직접 복사하려면 압축을 푼 `sd_root\` 폴더 안의 파일들을 MiSTer SD 카드 드라이브(예: `E:\`)에 아래 경로대로 복사(덮어쓰기)하세요:

| 패키지 내 파일 (`sd_root\`) | 복사할 SD 카드 경로 (예: `E:\` 기준) | 설명 |
| --- | --- | --- |
| `sd_root\MiSTer` | `E:\MiSTer` | 한글 OSD 및 `zmx_service`가 포함된 메인 바이너리 (기존 파일 백업 권장) |
| `sd_root\zmxdrive.zxm` | `E:\zmxdrive.zxm` | ZMX Drive 플러그인 (SD/USB ROM·DSK·MV2 로더) |
| `sd_root\_Computer\MSX_*.rbf` | `E:\_Computer\MSX_*.rbf` | ZMX Bridge가 포함된 MSX FPGA 코어 |

> [!TIP]
> 기존에 `_Computer` 폴더 안에 예전 버전의 `MSX_YYYYMMDD.rbf`가 있다면 충돌이나 혼동을 피하기 위해 삭제하거나 다른 백업 폴더로 옮겨 두는 것을 권장합니다.

### (4) 설치 완료 및 실행 확인
1. Windows 작업 표시줄의 **하드웨어 안전하게 제거**를 눌러 SD 카드를 분리합니다.
2. SD 카드를 MiSTer 기기에 장착하고 전원을 켭니다.
3. 부팅 후 OSD가 한글 폰트로 표시되는지 확인하고, `Computer` → `MSX` 코어를 실행하면 ZMX Drive 런처가 동작합니다.
4. MSX 게임(`.rom`, `.zip`), 디스크(`.dsk`), 영상(`.mv2`) 파일은 SD 카드나 USB 드라이브에 원하는 폴더를 만들어 넣어 두면 바로 실행할 수 있습니다.

---

## 6. 서브모듈 최신화 / 협업 워크플로우

`Main_MiSTer` 또는 `MSX_MiSTer` 서브모듈에서 작업 후 커밋/푸시한 뒤, 루트 `ZMX_MiSTer`에서도 서브모듈 커밋 포인터를 업데이트하여 푸시하세요:

```bash
git add Main_MiSTer MSX_MiSTer
git commit -m "Update submodule pointers"
git push
```

---

## 함께 만들어가요 (커뮤니티 & 기여 환영)

이 프로젝트는 MSX를 사랑하는 분들과 함께 만들어 가는 열린 공간입니다.

- **PR / 이슈 환영**: 버그 제보, 한글화 개선, 호환성 향상, 아이디어 제안 등 어떤 수정사항이든 편하게 공유해 주시면 최대한 반영하고 함께 발전시켜 나가겠습니다.
- **자유로운 클론과 포크**: 본 저장소를 클로닝하거나 포크하여 각자의 스타일에 맞는 독자적인 저장소로 운영하시는 것도 언제든 환영합니다.

MiSTer를 통해 MSX 생활을 더욱 편하고 즐겁게 누리시고, MiSTer의 장점을 실기의 감성과 연결하는 즐거움을 많은 분들과 함께 나눌 수 있기를 바랍니다.
