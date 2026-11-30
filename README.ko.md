# webOS4 Audio Bridge

[English](README.md)

루팅된 LG webOS 4 TV용 **USB 오디오 출력** 앱입니다. TV의 소리를 TV 스피커 대신, 또는 TV 스피커와 함께 USB 오디오 장치(USB DAC,
USB 스피커, USB 헤드셋)로 재생합니다. USB 음량은 TV 리모컨을 따라가고, 보고 있는 화면을
벗어나지 않는 작은 오버레이 팝업으로 출력을 바꿉니다.

![오버레이 팝업](docs/popup-ko.png)

| 선택 | TV 스피커 | USB 오디오 | 방식 |
|---|---|---|---|
| **TV 스피커** | 켜짐 | 꺼짐 | 브리지 정지, webOS 사운드 출력 `tv_speaker` |
| **USB 오디오** | 꺼짐 | 켜짐 | 사운드 출력 `headphone`으로 스피커를 끔. 볼륨 키는 계속 동작 |
| **TV + USB** | 켜짐 | 켜짐 | 사운드 출력 `tv_speaker`, 브리지 실행 |

- **리모컨 볼륨 연동.** USB 레벨 = webOS 볼륨(음소거 시 0) × *USB 최대치*(기본 100%)의
  선형 진폭입니다. 볼륨 1 ≈ −40dB, 10 ≈ −20dB, 50 ≈ −6dB. 변경은 약 21ms 램프로 클릭을 줄입니다.
- **연결 해제 처리.** *USB 오디오*는 장치가 연결되어 있을 때만 고를 수 있습니다. *USB 오디오*
  상태에서 장치를 뽑으면 TV 스피커로 전환되고, 다시 꽂으면 곧바로 USB로 돌아갑니다(선택은
  기억됨). *TV + USB*는 연결과 관계없이 그대로 유지되며, 다시 꽂으면 USB 재생이 이어집니다.
- **재부팅 후에도 유지.** Homebrew Channel 부팅 훅이 저장된 선택을 다시 적용합니다.
- **다국어.** 팝업과 런처 제목: 영어, 한국어, 일본어, 중국어 간체/번체, 스페인어, 프랑스어,
  독일어(TV 메뉴 언어를 따름).

> 비공식 홈브루 프로젝트이며 LG전자와 관련이 없습니다. TV 펌웨어의 문서화되지 않은
> 오디오 캡처 인터페이스를 사용합니다. 사용에 따른 책임은 사용자에게 있습니다.

## 요구 사항

- [Homebrew Channel](https://github.com/webosbrew/webos-homebrew-channel)과 루트 서비스가
  동작하는 **루팅된** LG webOS TV(Homebrew Channel 설정에서 루트 상태 확인).
- 이 앱이 쓰는 DILE/HAL PCM 캡처 인터페이스가 있는 펌웨어. **검증 기기:** LG M16PP 플랫폼,
  webOS 4.4.3(`goldilocks-gorongosa`), 펌웨어 05.50.70, 커널 4.4.84, glibc 2.24.
  다른 webOS 4.x 기기도 동작할 수 있으며, 인터페이스가 없으면 팝업이 *지원되지 않음*으로
  표시합니다. webOS 5 이상은 시험하지 않았습니다.
- **USB Audio Class 1 또는 2** 재생 장치. [USB 장치 호환성](docs/USB-AUDIO.ko.md) 참고.

## 설치

**이 프로젝트의 Homebrew Channel 저장소에서 (권장, 업데이트 받기):**

1. Homebrew Channel → 설정 → **Add repository**에
   `https://hiskyzen.github.io/webOS4-Audio-Bridge/repo` 입력
   (또는 루트 셸에서
   `luna-send-pub -n 1 luna://com.webos.applicationManager/launch '{"id":"org.webosbrew.hbchannel","params":{"launchMode":"addRepository","url":"https://hiskyzen.github.io/webOS4-Audio-Bridge/repo"}}'`).
2. 앱 목록에서 **USB Audio Output**을 설치합니다.

**수동 설치:** [릴리스](https://github.com/HiSkyZen/webOS4-Audio-Bridge/releases)에서 `.ipk`를
받아 `ares-install` 또는 `luna-send … appInstallService/dev/install`로 설치합니다.

공식 webOS Homebrew 저장소 등록은 별도로 진행될 수 있으며, 위의 자체 저장소가 기본 배포
경로입니다.

런처에서 **USB 오디오 출력**을 열고 ▲▼로 고른 뒤 OK를 누릅니다. 적용 후 약 1초 뒤 닫히며,
뒤로 버튼으로 바로 닫을 수 있습니다.

### 삭제

먼저 **TV 스피커**를 고른 뒤 앱을 삭제하세요. (잊었다면 다음 부팅 때 부팅 훅이 출력을 TV
스피커로 되돌리고 스스로 삭제됩니다.)

## 명령줄 (선택, 루트 셸)

```sh
C=/media/developer/apps/usr/palm/applications/com.hiskyzen.usbaudio/bin/tv-audio.sh
sh $C mode usb|both|tv   # 팝업과 같음 (usb는 장치 연결 필요)
sh $C status             # 모드, 사운드 출력, 브리지 카운터
sh $C max 30             # USB 최대치: TV 볼륨 100일 때 USB 30%
sh $C devices            # 연결된 USB 오디오 재생 장치
sh $C dac <ALSA id>      # 여러 장치 중 하나를 우선 사용 (기본: auto)
sh $C log                # 최근 브리지 로그
```

설정은 `/var/lib/lg-pcm-usb`(`mode`, `usb-max`, `dac`), 실행 상태와 로그는
`/tmp/lg-pcm-usb-runtime`에 있습니다. 부팅 훅 `/var/lib/webosbrew/init.d/S90lg-pcm-usb`는
부팅 약 10초 뒤 저장된 *USB 오디오* / *TV + USB*를 다시 적용하며, *TV 스피커*가 저장되어
있으면 TV 자체 출력 설정을 건드리지 않습니다.

## 동작 원리

```
TV 오디오 DSP ─► DILE PCM 캡처 콜백 ─► lock-free 링 ─► 게인 (TV 볼륨 × USB 최대치)
                                                          │
           luna://com.webos.audio/getVolume (구독) ───────┘──► ALSA ─► USB 장치
```

- `bin/lg-pcm-usb`(C, ARMv7)는 펌웨어의 `libdile_audio_pcm` / `libhal_audio_pcm`을 `dlopen`으로
  불러 PCM 콜백(검증 TV에서 48kHz·스테레오·16비트)을 등록하고 ALSA로 USB 장치에 재생합니다.
  콜백은 미리 할당한 링 버퍼에 복사만 하고, 재생은 메인 스레드의 nonblocking 경로에서
  underrun/suspend 복구와 상한 있는 큐(120ms)로 처리합니다.
- 캡처 지점이 TV 볼륨·음소거 **이전**이므로, 브리지가 webOS 볼륨 구독(현재 활성 볼륨
  시나리오: TV 스피커, *USB 오디오* 모드에서는 헤드폰)으로 직접 음량을 적용합니다.
- `bin/tv-audio.sh`(POSIX sh)는 제어기입니다. 출력 모드, 장치 재연결 시 브리지 재시작과
  *USB 오디오* 모드의 출력 전환을 맡는 감시 루프, 팝업용 상태 JSON, 부팅 훅을 담당합니다.
- 팝업(`app/`, webOS 4 Chromium 53용 ES5)은 오버레이 창이며, Homebrew Channel 루트 `exec`
  서비스로 제어기의 고정 명령만 실행합니다.

## 문제 해결

| 증상 | 확인 |
|---|---|
| 루트 서비스에 연결할 수 없다고 표시 | Homebrew Channel 루트 상태, 루팅 후 재부팅 |
| *USB 오디오*가 회색 | USB 오디오 재생 장치 없음: `sh $C devices`, `dmesg` |
| TV가 지원되지 않는다고 표시 | `/tmp/lg-pcm-usb-runtime/probe.log` |
| USB에서 소리가 안 남 | `sh $C status`, `sh $C log`, `/proc/asound/card*/stream0`(`Status: Running`) |
| *USB 오디오*인데 TV 스피커에서 소리가 남 | `luna-send -n 1 luna://com.webos.service.apiadapter/audio/getSoundOutput '{}' </dev/null`이 `headphone`인지 |

## 빌드

필요: [Zig 0.13.0](https://ziglang.org/download/#release-0.13.0)(ARM 크로스 컴파일러로 사용),
Python 3, 테스트용 POSIX 셸.

```sh
sh scripts/build.sh --tests      # dist/lg-pcm-usb (+ build/ 테스트 도구)
sh scripts/test.sh               # 오프라인 제어기 테스트 (dash/BusyBox)
python3 scripts/package_ipk.py   # dist/com.hiskyzen.usbaudio_<ver>_all.ipk + .manifest.json
```

Windows(PowerShell): `scripts/setup-tools.ps1`, `scripts/build.ps1`, `scripts/test.ps1`.
ipk는 Python 표준 라이브러리만으로 만듭니다(ares-cli 불필요). 다른 ARM 크로스 툴체인용 CMake
파일도 있습니다.

### 릴리스

`.github/workflows/github-actions-build.yml`은 푸시마다 테스트·빌드·패키징을
합니다. `v*` 태그를 푸시하면 GitHub 릴리스(ipk, manifest)를 만들고 `dist/repo`(repo.webosbrew.org
형식의 `repo`/`apps.json`, ipk, manifest, 아이콘으로 된 자체 Homebrew Channel 저장소)를 GitHub Pages에
게시합니다. 최초 1회 설정: Settings → Pages → Source를 **GitHub Actions**로, Settings →
Environments → `github-pages`에 태그 규칙 `v*` 추가(기본값은 `main`만 배포 가능). 릴리스가 이미
있으면 파일만 교체하며, 태그를 골라 *Run workflow*로 다시 배포할 수 있습니다. 먼저 `app/appinfo.json`의 `version`과
`CHANGELOG.md`를 올리세요. 로컬에서는 `python3 scripts/package_ipk.py --repo-base <URL>`로 같은
파일을 만듭니다.

### SSH 개발 설치

```sh
python3 scripts/deploy.py --host 192.168.11.121
sh scripts/test.sh --tv          # + TV에서 ARM 브리지 테스트 (합성 캡처)
```

SSH는 시스템 OpenSSH 클라이언트로 **공개키 인증만** 사용합니다(에이전트, `~/.ssh` 키,
`~/.ssh/config`, `known_hosts`; 비밀번호 입력은 비활성화). `LG_TV_HOST`, `LG_TV_USER`,
`LG_TV_PORT`, `LG_TV_IDENTITY`로 바꿀 수 있습니다. `deploy.py`는 저장된 출력 모드를 유지하고
1.2 이전 설치를 옮깁니다.

## 한계

- 한 번에 USB 장치 하나(처음 연결된 장치 또는 `dac`로 지정한 장치).
- TV와 DAC 클록 사이의 적응형 리샘플링이 없습니다. 큐가 120ms를 넘으면 잘라내므로 긴
  재생 중 드물게 끊김이 생길 수 있습니다.
- TV 자체 블루투스 오디오 출력이나 다른 캡처 사용자와의 동시 사용은 시험하지 않았습니다.
  펌웨어 캡처 인터페이스는 문서화되지 않았으며 바뀔 수 있습니다.

## 라이선스

[MIT](LICENSE) © 2026 HiSkyZen. 개발에 AI 도움(Claude)을 받았습니다. [변경 기록](CHANGELOG.md) 참고.
