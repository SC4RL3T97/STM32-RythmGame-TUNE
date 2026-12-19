# 수정할 파일과 호출 관계

**한국어** · [English](CODE.en.md) · [홈](../README.md)

[전체 구조](ARCHITECTURE.md) · [자원 분석](RESOURCES.md) · [부품 선택](PARTS.md) · [개발 이력](HISTORY.md)

경로는 저장소 루트 기준입니다. 화살표는 호출 또는 처리 순서를 나타냅니다. 함수 포인터를 사용하는 장치와 빌드에서 생성되는 파일은 아래에 따로 표시했습니다.

## 보드와 게임
| 소스 | 책임과 연결 지점 |
|---|---|
| [startup.S](../src/startup.S) · [runtime.c](../src/runtime.c) | 리셋 벡터와 IRQ 진입점, C 런타임 없이 필요한 복사·초기화 함수를 제공합니다. 새 인터럽트는 벡터 위치도 확인합니다. |
| [main.c](../src/main.c) · [board.h](../include/board.h) | 오디오 버퍼 작성, 메인 루프 일정, 상태 복사와 저장 시점의 경계입니다. 처리 우선순위를 바꿀 때 먼저 읽습니다. |
| [board_f401.c](../src/board_f401.c) · [board_config.h](../include/board_config.h) | 클럭, GPIO, SPI, I²C, I²S, TIM3와 DMA 레지스터를 설정합니다. 핀 변경은 선언과 실제 포트 설정을 모두 비교합니다. |
| [buttons.c](../src/buttons.c) · [buttons.h](../include/buttons.h) | 키별 후보와 확정 상태를 관리합니다. START 길이 해석은 게임 계층에 남습니다. |
| [game_app.c](../src/game_app.c) · [game_app.h](../include/game_app.h) | 장면, 시작·중단·재시도, 레슨, 데모, 옵션, 보정, 결과를 소유합니다. 새 메뉴는 입력과 출력 상태를 함께 수정합니다. |
| [rhythm.c](../src/rhythm.c) · [rhythm.h](../include/rhythm.h) | RgSong의 음표와 채보를 RgGame이 진행합니다. 판정·홀드·미스·보이스 할당·합성이 연결되는 곳입니다. |
| [audio_hpf.h](../include/audio_hpf.h) · [soft_limiter.h](../include/soft_limiter.h) | audio_fill이 사용하는 정수 필터와 리미터입니다. 임계값을 바꾸면 경계값 검사도 대조합니다. |
| [ui_audio.c](../src/ui_audio.c) · [ui_audio.h](../include/ui_audio.h) | ui_audio_enter가 장면을 준비하고 ui_audio_trigger가 효과를 예약합니다. 메뉴음과 실제 곡의 발음 경로를 구분합니다. |
| [song_catalog.c](../src/song_catalog.c) | 생성된 catalog.inc를 포함해 곡별 세 난이도 심벌을 game_tracks에 연결합니다. |
| [display.c](../src/display.c) · [display.h](../include/display.h) · [duo_ui.inc](../src/duo_ui.inc) · [oled_large.inc](../src/oled_large.inc) | game_frame이 화면용 상태를 만들고 display_frame이 변경 영역을 그립니다. 두 include 파일에는 장면 구성과 큰 OLED 글자 처리 코드가 있습니다. |
| [tft_ili9341.c](../src/tft_ili9341.c) · [tft_ili9341.h](../include/tft_ili9341.h) | tft_ili9341_blit에서 TftBus를 거쳐 board_tft_queue와 board_tft_finish로 연결됩니다. 전송 완료 전에 버퍼를 재사용하지 않습니다. |
| [oled_ssd1306.c](../src/oled_ssd1306.c) · [oled_ssd1306.h](../include/oled_ssd1306.h) · [spectrum.inc](../src/spectrum.inc) | oled_page와 spectrum_send가 OledBus의 board_oled_write를 통해 페이지와 하단 막대를 보냅니다. |
| [rgb_led.c](../src/rgb_led.c) · [rgb_led.h](../include/rgb_led.h) | rgb_led_render → rgb_led_loading → board_rgb_led_submit. 색상 배열을 PWM 폭으로 바꾸는 단계는 rgb_led_encode입니다. |
| [save_store.c](../src/save_store.c) · [save_store.h](../include/save_store.h) · [save_flash_f401.c](../src/save_flash_f401.c) | save_open이 유효한 기록을 선택하고 save_apply가 복원합니다. save_append는 SaveFlash 콜백을 통해 읽기·기록·소거를 분리합니다. |
| [game_screen.c](../src/game_screen.c) · [game_screen.h](../include/game_screen.h) | rg_draw_game은 240×320 세로형 보조 렌더러입니다. 현재 가로형 게임 UI 수정은 display.c부터 시작합니다. |

## 편집기와 빌드 도구
| 파일 | 처리 경로 |
|---|---|
| [Start.bat](../Start.bat) · [Start.command](../Start.command) · [chart_editor.py](../chart_editor.py) | 가상환경 준비 → 실행 인수 해석 → Project → Studio.run. 난이도와 재생성 옵션을 받습니다. |
| [studio.py](../editor/studio.py) · [grid.py](../editor/grid.py) | Studio.event와 do가 메뉴·키를 해석합니다. Editor.click과 place가 화면 좌표를 채보 위치로 바꿉니다. |
| [project.py](../editor/project.py) | Chart가 실행 취소, 화음 분리, 동타와 홀드를 관리합니다. Project.stage가 세 파일을 검사하고 save가 백업 후 교체합니다. |
| [preview.py](../editor/preview.py) · [host.c](../editor/host.c) | prepare → 임시 공유 라이브러리 → boot → audio와 screen → record_save. TFT 명령을 메모리 픽셀로 재구성합니다. |
| [template.py](../tools/template.py) · [midi.py](../tools/midi.py) | compose로 예제곡을 다시 만들고 read_midi로 시간·채널·음높이·파트를 읽습니다. 예제 재생성은 기존 파일을 덮어씁니다. |
| [catalog.py](../tools/catalog.py) · [pack.py](../tools/pack.py) | sync가 헤더와 곡 목록을 쓰고 패커가 각 곡과 난이도를 순회합니다. 자동 생성 파일은 직접 편집하지 않습니다. |
| [arrange.py](../tools/arrange.py) · [chart.py](../tools/chart.py) · [convert.py](../tools/convert.py) | arrange가 배치하고 build_chart가 연결을 검사하며 convert가 C 배열을 출력합니다. 자동 배치만 바꾸려면 첫 파일부터 수정합니다. |
| [spectrum.py](../tools/spectrum.py) · [spectrum_pcm.c](../tools/spectrum_pcm.c) · [pcm.c](../tools/pcm.c) | spectrum_pcm은 곡별 자동 연주 파형을 내보내고 spectrum.py가 주파수 막대로 압축합니다. pcm.c는 전체 난이도 필터 시험용입니다. |
| [build.py](../build.py) · [host.py](../tools/host.py) · [link_macos.py](../tools/link_macos.py) · [stm32f401re.ld](../stm32f401re.ld) | PC 컴파일 옵션, ARM 컴파일, 링크를 분리합니다. 공개 빌드는 두 OS 모두 Python 링커를 호출합니다. ld 파일만 고쳐서는 기본 BIN이 바뀌지 않습니다. |

## 변경 후 확인할 범위
| 변경 | 실행과 관찰 |
|---|---|
| [check_game.c](../tests/check_game.c) | 첫 입력과 마지막 음, 수동 입력·자동 연주, 홀드와 결과 상태를 확인합니다. |
| [check_hpf.c](../tests/check_hpf.c) · [check_limiter.c](../tests/check_limiter.c) · [check_poly.c](../tests/check_poly.c) | 주파수별 응답, 리미터 대칭성과 출력 경계, 보이스 증가·교체 시의 연속성을 각각 봅니다. |
| [editor_test.py](../tests/editor_test.py) | 임시 폴더에서 저장·재로드, 잘못된 홀드 거부, 두 번째 곡 추가, 외부 변경 감지, 자동 연주 결과를 확인합니다. |

가상환경에서 `python -B tests/editor_test.py`와 `python -B build.py`를 실행합니다. 전자는 PC 조작 경로를, 후자는 C 테스트와 ARM 링크를 포함합니다. 장치별 점검은 [문제 해결 문서](DEBUG.md)를 참고하세요.
