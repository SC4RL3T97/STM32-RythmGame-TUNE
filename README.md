# TUNE · STM32 4키 리듬게임

**한국어** · [English](README.en.md)

**NUCLEO-F401RE 한 대로 화면, 입력, 채점, 16음 합성과 조명을 처리하는 독립형 아케이드 게임.**
A standalone four-key rhythm game for STM32F401RE, with real-time synthesis and a MIDI-to-C build pipeline.

네 개의 버튼으로 멜로디를 직접 연주합니다. 노트를 놓치면 그 음이 빠지고 반주와 드럼은 계속됩니다. 플레이 중에는 PC나 SD 카드가 필요 없습니다.

![타이틀, 곡 선택, 난이도 설정, 연주, 결과, 타이밍 통계](docs/flow.png)

**[게임과 조립](docs/PLAY.md) · [MIDI 넣기](docs/MUSIC.md) · [펌웨어 설계](docs/ENGINE.md) · [개발 중 만난 11가지 문제와 해결 과정](docs/DEBUG.md)**

**설계와 개발 과정**　[전체 구조](docs/ARCHITECTURE.md) · [소스와 함수](docs/CODE.md) · [자원 분석](docs/RESOURCES.md) · [부품 선택](docs/PARTS.md) · [개발 이력](docs/HISTORY.md)

## 채보 편집기 · Windows / macOS

[전체 프로젝트 ZIP 다운로드](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/archive/refs/heads/main.zip) · [설치 및 사용법](docs/EDITOR.md)

압축을 풀고 Python 3.12를 설치하세요. Windows는 **Start.bat**, macOS는 터미널에서 **sh Start.command**로 실행합니다. 게임 실행과 펌웨어 빌드에는 Clang과 운영체제별 C 개발 도구가 필요합니다.

![TUNE Chart Studio](docs/editor.png)

## 내 곡 추가하기

FL Studio 등 MIDI 편집기에서 [Test.mid](midi/Test.mid)를 열고 **연주음(Main - Playable), 배경음(Backing), 드럼(Drums)** 세 트랙을 편집하세요. 새 파일로 저장한 뒤 [catalog.json](catalog.json)에 등록하고 빌드하면 EASY·HARD·EXPERT 채보가 자동으로 만들어집니다. [두 번째 곡 추가와 노트 직접 편집](docs/MUSIC.md)

## 빌드 없이 바로 설치하기

**[TUNE v1.0.0](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/releases/tag/v1.0.0)** · [NUCLEO-F401RE BIN](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/releases/download/v1.0.0/TUNE-NUCLEO-F401RE-v1.0.0.bin) · [ST UM1724, Table 29](https://www.st.com/resource/en/user_manual/DM00105823-.pdf#page=59)

![보드 핀과 모듈별 결선도](docs/wiring.png)

![전원 분기 및 펌웨어 설치 순서](docs/setup.png)

## 처음 실행하기

공개판은 새로 작곡한 [PULSE LAB](midi/Test.mid) 한 곡으로 시작합니다. 120 BPM, 4/4박자, 16마디로 약 32초입니다. 세 난이도의 입력 수는 60 / 68 / 113개입니다. 위 이미지는 펌웨어 렌더러로 만든 예시입니다.

**수록 가능 곡 수** — 개발 당시 NUCLEO-F401RE 실물 보드에서 6곡을 수록해 테스트했습니다. 곡당 난이도는 3개로, 총 18개 채보를 사용했습니다. 남은 플래시 용량과 빈 슬롯이 허용하는 만큼 곡을 추가할 수 있습니다. 현재 곡 목록은 최대 9곡을 지원합니다.

[편집기](docs/EDITOR.md)의 **Build**를 사용하거나 의존성을 설치한 가상환경에서 저장소 루트의 `python -B build.py`를 실행하세요.

- **보드 없이 검증** — 한 명령으로 MIDI 변환, OLED 데이터 생성, 호스트의 수동 입력 모의 테스트와 자동 연주, 오디오 검사, ARM 링크를 수행합니다. 마지막에 `OK  build/TUNE.bin`이 표시됩니다.
- **보드에서 실행** — [전원과 핀 배치](docs/PLAY.md)를 확인하세요. ST-LINK USB로 연결한 뒤 STM32CubeProgrammer에서 ST-LINK/SWD를 선택하고 `build/TUNE.bin`을 `0x08000000`에 기록합니다. Verify 후 리셋합니다. 기존 보드의 기록이 필요하면 쓰기 전에 플래시를 백업하세요.
- **첫 테스트** — 타이틀에서 START, 다시 START로 연습을 건너뛰고 PULSE LAB → EASY를 선택하세요. 파란 USER 버튼으로 첫 곡의 EXPERT 자동 연주도 확인할 수 있습니다.

## 무엇을 바꿀 수 있나요?

| 목적 | 시작할 파일 |
|---|---|
| 내 MIDI로 교체 | [곡 목록](catalog.json), [예제 생성기](tools/template.py), [채보 생성기](tools/arrange.py) |
| 판정 범위, 동시 발음, 음색 | [상수와 데이터](include/rhythm.h), [엔진](src/rhythm.c) |
| 조작, 튜토리얼, 옵션, 결과 | [게임 상태](src/game_app.c), [버튼](src/buttons.c) |
| 화면과 조명 | [렌더러](src/display.c), [화면 구성](src/duo_ui.inc), [LED](src/rgb_led.c) |
| 핀, DMA, 인터럽트 | [핀 정의](include/board_config.h), [보드 제어](src/board_f401.c), [실행 루프](src/main.c) |
| 기록과 설정 | [저장 형식](src/save_store.c), [플래시](src/save_flash_f401.c) |

## 공개판의 범위

기존 시연판은 4곡 12채보였습니다. 공개판은 같은 게임 구조에 새 예제곡과 범용 변환기를 사용합니다. 시연판 곡의 MIDI·연주 데이터·채보·스펙트럼·바이너리와 실명이 담긴 발표 원본은 포함하지 않습니다. 발표의 기술 내용은 위 문서에 정리했습니다. 외장 CAD와 시연 영상은 포함하지 않습니다.

[MIT License](LICENSE) · 소스, 문서 및 이 저장소에서 생성한 예제곡에 적용합니다. 추가 곡은 배포 권한을 확인하고 사용하세요.
