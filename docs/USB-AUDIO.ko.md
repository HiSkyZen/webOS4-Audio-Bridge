# USB 오디오 장치 호환성

[English](USB-AUDIO.md)

브리지는 TV의 Linux `snd-usb-audio` 드라이버로 재생하므로, 원칙적으로 **USB Audio Class(UAC)
재생 장치**라면 동작합니다. USB DAC·동글, USB 오디오 입력이 있는 USB 스피커·사운드바, USB
헤드셋, 오디오 인터페이스가 해당합니다.

## 검증 TV가 제공하는 것

| | 검증 TV (M16PP, webOS 4.4.3) |
|---|---|
| 커널 / 드라이버 | Linux 4.4.84, `snd-usb-audio` 로드됨 |
| USB 호스트 컨트롤러 | xHCI(USB 3.0·2.0 루트 허브), EHCI 3개(고속), OHCI 3개(전속) |
| UAC 버전 | UAC1, UAC2(Linux 4.4). UAC3 지원은 Linux 4.17부터이며, UAC3 장치는 보통 UAC1/2 구성도 제공하므로 그쪽으로 동작 |
| ALSA 사용자 공간 | `plug` 레이어(`plughw:`)를 포함한 alsa-lib |
| 버스 전원 | 일반 USB 2.0 포트 한도. 전력 소모가 큰 DAC/앰프는 유전원 허브나 별도 전원 필요 |

## 장치를 여는 방법

1. 제어기는 `/proc/asound/cardN/stream0`에 `Playback:` 항목이 있는 첫 사운드 카드(또는
   `tv-audio.sh dac <id>`로 지정한 카드)의 PCM 장치 0, 즉 `hw:N,0`을 씁니다.
2. 브리지는 먼저 캡처 형식 그대로 `hw:N,0`을 엽니다. S16_LE, 48kHz, 스테레오(검증 TV의
   HAL 형식)이며, 볼륨 스케일링 외에는 비트 단위로 그대로입니다.
3. 장치가 이 형식을 거부하면(24/32비트 전용 DAC, 44.1kHz 전용 장치, 모노 또는 다채널 전용
   장치) `plughw:N,0`으로 다시 열어 alsa-lib가 변환합니다.
   - **샘플 형식:** 16 → 24/32비트는 무손실(0으로 채움)입니다.
   - **채널:** alsa-lib 기본 라우팅으로 스테레오를 모노 또는 다채널 장치의 앞 두 채널에
     대응합니다.
   - **샘플레이트:** 48 → 44.1kHz는 alsa-lib 내장 선형 리샘플러를 씁니다. 동작은 하지만 전용
     리샘플러보다 품질이 낮으므로 48kHz를 받는 장치(대부분의 UAC 장치)를 권장합니다.

변환 중이면 로그(`tv-audio.sh log`)에 `ALSA output via plughw:N,0 (converted)`가 남습니다.
장치가 지원하는 형식은 `cat /proc/asound/cardN/stream0`(altsetting별 형식·채널·레이트)로
확인합니다.

## 동작이 예상되는 장치

- UAC1 전속 장치(대부분의 USB-C/3.5mm 동글, USB 스피커, 헤드셋).
- UAC2 고속 DAC(24/32비트·고레이트 지원 장치 포함, 48kHz로 재생).
- 재생과 녹음을 모두 가진 장치(헤드셋): 재생만 사용합니다.
- 여러 장치를 동시에 연결: 하나만 사용합니다(처음 찾은 장치 또는 `dac <id>`).

## 지원하지 않음

- USB Audio Class가 아닌 장치(전용 드라이버·펌웨어 업로드가 필요한 장치, 전용 모드의 일부
  구형 Creative/ASUS 카드).
- UAC가 아닌 블루투스 어댑터/송신기(TV 자체 블루투스 출력을 사용).
- USB 오디오 "액세서리"로 동작하는 휴대폰·컴퓨터.
- 헤드셋의 HID 버튼(장치의 볼륨/음소거 키)은 연결하지 않았습니다. TV 리모컨을 쓰세요.
- 장치 자체의 하드웨어 볼륨은 건드리지 않습니다. 적당한 최대치로 한 번 맞추고 TV
  리모컨으로 조절하세요.

## 클록

TV 오디오 클록과 DAC 클록은 독립이며 적응형 리샘플링이 없습니다. 브리지는 최대 120ms만
쌓습니다. DAC가 느리면 가장 오래된 오디오를 잘라내고, 빠르면 underrun을 복구합니다. 둘 다
오래 재생한 뒤 짧은 끊김을 만들 수 있으며, `tv-audio.sh status`의 `dropped_bytes`, `xruns`로
확인할 수 있습니다.

## 검증한 장치

| 장치 | USB | 결과 |
|---|---|---|
| Apple USB-C to 3.5 mm 헤드폰 잭 어댑터 | UAC, 전속(OHCI) | 동작, `hw:` 직접(S16_LE 48kHz) |

다른 장치 보고를 환영합니다. `cat /proc/asound/cards`, `cat /proc/asound/cardN/stream0`,
`tv-audio.sh log` 결과를 함께 알려 주세요.
