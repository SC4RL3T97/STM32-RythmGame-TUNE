# 조작법과 하드웨어

**한국어** · [English](PLAY.en.md)

[처음으로](../README.md) · [소프트웨어 구조](ENGINE.md)

## 전원을 켜고 한 곡 끝내기

부팅 화면 두 장을 지나 타이틀에서 START를 누르면 단타, 동시 누르기, 홀드를 각각 10초씩 연습합니다. 연습 중 START로 건너뛸 수 있습니다. 타이틀에서 30초를 기다리면 EASY 데모가 약 30초 동안 재생됩니다.

![단타, 동시 입력, 홀드, 옵션, 박자 맞추기, 보정 제안](settings.png)

| 화면 | 동작 |
|---|---|
| 선곡 | A/B로 이동, START로 결정, C로 복귀. 한 곡인 공개판은 같은 곡에 머뭅니다. |
| 난이도 | A/B로 EASY, HARD, EXPERT, OPTIONS, BACK 선택. C/D는 배속 변경, START는 확정. |
| 옵션 | A/B로 항목 이동, C/D로 값 조정. 자동 연주, 0~100% 음량(10% 단위), ±50ms 판정 보정(1ms 단위), 15단계 배속, 캘리브레이션, 리미터. 부팅 음량은 50%. |
| 캘리브레이션 | 네 박을 들은 뒤 A 또는 B로 16회 입력. START로 제안값 적용, D로 재시도, C로 취소. 불규칙한 입력과 보정 한도 도달은 별도로 표시합니다. |
| 연주 | 판정선에서 왼쪽부터 A/B/C/D. 노란 두 노트는 동시에, 긴 노트는 끝까지 누릅니다. START를 짧게 눌렀다 놓으면 중단, 2초 유지하면 재시작, 10초 유지하면 타이틀로 돌아갑니다. |
| 결과 | 수동 플레이에서 C로 통계 전환, D로 재도전, START로 선곡. 중단하거나 자동 연주했을 때는 선택지가 달라집니다. |

![곡 정보와 네 박자 안내, 연주, 홀드, 올 퍼펙트와 실패](stage.png)

배속은 보이는 낙하 시간만 바꿉니다. 평균 오차가 +8ms라면 판정된 입력이 평균 8ms 늦었다는 의미입니다. 통계의 ±20ms 구분과 점수 판정 범위는 다릅니다. 상세 공식은 [판정 방식](ENGINE.md)을 참고하세요.

## 부품 및 연결

**[TUNE v1.0.0](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/releases/tag/v1.0.0)** · [NUCLEO-F401RE BIN](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/releases/download/v1.0.0/TUNE-NUCLEO-F401RE-v1.0.0.bin) · [ST UM1724, Table 29](https://www.st.com/resource/en/user_manual/DM00105823-.pdf#page=59)

![보드 핀과 모듈별 결선도](wiring.png)

![전원 분기 및 펌웨어 설치 순서](setup.png)

| 장치 | 수량 | 보드 → 모듈 |
|---|---:|---|
| NUCLEO-F401RE | 1 | STM32F401RE, Cortex-M4 |
| 산와 OBSA-45UK-LN 또는 접점식 버튼 | 4 | PC10 A, PC11 B, PC2 C, PC3 D |
| START / 내장 USER | 외부 1, 내장 1 | PC4 / PC13. 모든 키는 내부 풀업, 누르면 GND |
| 2.8인치 ILI9341 TFT | 1 | SPI1 PA5 SCK, PA7 MOSI, PB6 CS, PB5 DC, PA9 RESET |
| 0.96인치 SSD1306 OLED | 1 | I²C1 PB8 SCL, PB9 SDA. 0x3C 시도 후 0x3D |
| MAX98357A 모노 앰프와 스피커 | 각 1 | I²S2 PB12 LRCLK, PB13 BCLK, PB15 DIN. 스피커는 앰프 출력 +와 − 사이 |
| WS2812B | 8개씩 2열 | PB4 → 첫 DIN, DOUT → 다음 DIN. 총 16개, GRB |
| DC 잭과 정전압 어댑터 | 각 1 | 발표 제작 예시는 5V 2A. 잭에서 E5V, 앰프, LED로 각각 분기, GND 공통 |

**전원 연결 전** 보드 리비전과 모듈별 전원·로직 전압을 확인하세요. 외부 5V를 E5V에 넣는 MB1136 구성에서는 전원을 끄고 JP5를 E5V 쪽에 놓고 JP1을 제거합니다. 외부 전원을 먼저 켠 뒤 디버깅 USB를 연결합니다. LED와 앰프의 전류를 보드 핀으로 통과시키지 않습니다. 어댑터 용량은 실제 부하에 맞춥니다. [ST NUCLEO-F401RE 자료 및 UM1724](https://www.st.com/en/evaluation-tools/nucleo-f401re.html#documentation)

시연기는 전면 상단에 두 화면, 좌우에 LED 바, 아래에 네 버튼을 두었습니다. 뒤에는 모노 스피커 그릴을, 옆에는 DC 잭과 ST-LINK 연결용 개구부를 두어 조립 후에도 펌웨어를 갱신할 수 있게 했습니다. 배선 고정 전에 각 키와 화면 방향을 먼저 확인하세요.
