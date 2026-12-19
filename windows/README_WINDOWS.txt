============================================================
ZMX_MiSTer Windows 설치 가이드
============================================================

[1] 자동 설치 (권장)
1. 이 ZIP 파일의 압축을 아무 폴더에나 모두 풉니다.
   (압축을 풀지 않고 ZIP 안에서 바로 실행하면 동작하지 않습니다.)
2. MiSTer SD 카드를 Windows PC에 연결합니다.
   - Windows에서는 보통 FAT32/exFAT 데이터 파티션 1개(예: E:\)만 보입니다.
   - 드라이브 루트에 MiSTer, menu.rbf, _Computer 폴더가 있는 드라이브가 맞습니다.
3. install.bat 파일을 더블 클릭하여 실행하고, SD 카드 드라이브 문자(예: E)를 입력합니다.
   - 기존 MiSTer 파일은 MiSTer.bak 으로 자동 백업됩니다.

[2] 수동 복사 방법
sd_root 폴더 안의 파일들을 MiSTer SD 카드 드라이브(예: E:\)에 그대로 복사(덮어쓰기)합니다.

  - sd_root\MiSTer                 ->  E:\MiSTer
  - sd_root\zmxdrive.zxm           ->  E:\zmxdrive.zxm
  - sd_root\_Computer\MSX_*.rbf    ->  E:\_Computer\MSX_*.rbf

[3] 설치 후 확인
1. Windows에서 SD 카드를 '안전하게 제거'한 뒤 MiSTer에 장착합니다.
2. 부팅 후 OSD가 한글 폰트/메뉴로 표시되는지 확인합니다.
3. Computer -> MSX 코어를 실행하면 ZMX Drive 런처가 시작됩니다.
   (.rom / .zip / .dsk / .mv2 파일은 SD 카드나 USB 드라이브에 넣어 바로 실행할 수 있습니다.)
