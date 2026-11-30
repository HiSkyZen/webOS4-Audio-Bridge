# webOS4 Audio Bridge

[한국어](README.ko.md)

**USB Audio Output** for rooted LG webOS 4 TVs: play the TV's sound through a USB audio device (USB DAC, USB speaker,
USB headset) instead of, or together with, the TV speaker. The USB volume follows
the TV remote, and a small overlay popup switches the output without leaving
what you are watching.

![Overlay popup](docs/popup-en.png)

| Choice | TV speaker | USB audio | How |
|---|---|---|---|
| **TV speaker** | on | off | Bridge stopped, webOS sound output `tv_speaker` |
| **USB audio** | off | on | Sound output `headphone` silences the speaker; volume keys still work |
| **TV + USB** | on | on | Sound output `tv_speaker`, bridge running |

- **Volume follows the remote.** USB level = webOS volume (0 when muted) × *USB max*
  (default 100 %), applied as linear amplitude: volume 1 ≈ −40 dB, 10 ≈ −20 dB,
  50 ≈ −6 dB. Changes are ramped (~21 ms) to avoid clicks.
- **Unplugging is handled.** *USB audio* is only selectable while a device is
  connected. If the device is unplugged in *USB audio* mode, sound moves to the TV
  speaker and moves back as soon as the device is reconnected; the choice is
  remembered. *TV + USB* is kept whether or not a device is connected, and USB
  playback resumes on reconnect.
- **Remembered across reboots** through a Homebrew Channel boot hook.
- **Localized** popup and launcher title: English, Korean, Japanese, Simplified
  and Traditional Chinese, Spanish, French, German (follows the TV menu language).

> This is an unofficial homebrew project, not affiliated with or endorsed by LG
> Electronics. It uses an undocumented audio capture interface
> of the TV firmware. Use at your own risk.

## Requirements

- A **rooted** LG webOS TV with [Homebrew Channel](https://github.com/webosbrew/webos-homebrew-channel)
  and its root service working (Homebrew Channel → Settings shows root status).
- A TV whose firmware has the DILE/HAL PCM capture interface this app uses.
  **Tested:** LG M16PP platform, webOS 4.4.3 (`goldilocks-gorongosa`), firmware
  05.50.70, kernel 4.4.84, glibc 2.24. Other webOS 4.x models may work; the popup
  reports *not supported* when the interface is missing. webOS 5+ is untested.
- A **USB Audio Class 1 or 2** playback device. See [USB device compatibility](docs/USB-AUDIO.md).

## Install

**From this project's Homebrew Channel repository (recommended, gets updates):**

1. Homebrew Channel → Settings → **Add repository**, enter
   `https://hiskyzen.github.io/webOS4-Audio-Bridge/repo`
   (or from a root shell:
   `luna-send-pub -n 1 luna://com.webos.applicationManager/launch '{"id":"org.webosbrew.hbchannel","params":{"launchMode":"addRepository","url":"https://hiskyzen.github.io/webOS4-Audio-Bridge/repo"}}'`).
2. Install **USB Audio Output** from the app list.

**Manually:** download the `.ipk` from the [releases](https://github.com/HiSkyZen/webOS4-Audio-Bridge/releases)
and install it with `ares-install` or `luna-send … appInstallService/dev/install`.

A listing in the official webOS Homebrew repository may follow; the project's own
repository above stays the primary channel.

Open **USB Audio Output** from the launcher, then pick an output with ▲▼ and OK.
The popup closes about a second after applying; Back closes it at once.

### Uninstall

Choose **TV speaker** first, then uninstall the app. (If you forget, the boot hook
switches the output back to the TV speaker on the next boot and removes itself.)

## Command line (optional, root shell)

```sh
C=/media/developer/apps/usr/palm/applications/com.hiskyzen.usbaudio/bin/tv-audio.sh
sh $C mode usb|both|tv   # same as the popup (usb needs a connected device)
sh $C status             # mode, sound output, bridge counters
sh $C max 30             # USB max: TV volume 100 -> 30 % on USB
sh $C devices            # connected USB audio playback devices
sh $C dac <ALSA id>      # prefer one device when several are connected (default: auto)
sh $C log                # recent bridge log
```

Settings live in `/var/lib/lg-pcm-usb` (`mode`, `usb-max`, `dac`); runtime state and
logs in `/tmp/lg-pcm-usb-runtime`. The boot hook is
`/var/lib/webosbrew/init.d/S90lg-pcm-usb`; it re-applies a saved *USB audio* or
*TV + USB* choice about 10 s after boot and leaves the TV's own output setting
alone when *TV speaker* is saved.

## How it works

```
TV audio DSP ─► DILE PCM capture callback ─► lock-free ring ─► gain (TV volume × USB max)
                                                                  │
                    luna://com.webos.audio/getVolume (subscribed) ┘──► ALSA ─► USB device
```

- `bin/lg-pcm-usb` (C, ARMv7) loads the firmware's `libdile_audio_pcm` /
  `libhal_audio_pcm` with `dlopen`, registers a PCM callback (48 kHz, stereo,
  16-bit on the tested TV) and plays it on the USB device through ALSA. The callback
  only copies into a preallocated ring buffer; playback runs non-blocking on the
  main thread with underrun/suspend recovery and a bounded queue (120 ms).
- The capture point is **before** the TV's volume and mute, so the bridge applies
  the volume itself from the webOS volume subscription (whichever volume scenario
  is active: TV speaker, or headphone in *USB audio* mode).
- `bin/tv-audio.sh` (POSIX sh) is the controller: output modes, a supervisor that
  restarts the bridge on device reconnect and switches outputs in *USB audio* mode,
  status JSON for the popup, the boot hook.
- The popup (`app/`, plain ES5 for webOS 4's Chromium 53) is an overlay window
  that runs fixed controller commands through Homebrew Channel's root `exec` service.

## Troubleshooting

| Symptom | Check |
|---|---|
| Popup says it cannot reach the root service | Homebrew Channel root status; reboot after rooting |
| *USB audio* greyed out | No USB audio playback device: `sh $C devices`, `dmesg` |
| Popup says the TV is not supported | `/tmp/lg-pcm-usb-runtime/probe.log` |
| No sound on USB | `sh $C status`, `sh $C log`, `/proc/asound/card*/stream0` (`Status: Running`) |
| TV speaker still audible in *USB audio* | `luna-send -n 1 luna://com.webos.service.apiadapter/audio/getSoundOutput '{}'` should say `headphone` |

## Building

Requirements: [Zig 0.13.0](https://ziglang.org/download/#release-0.13.0) (as the
ARM cross compiler), Python 3, a POSIX shell for tests.

```sh
sh scripts/build.sh --tests      # dist/lg-pcm-usb (+ build/ test helpers)
sh scripts/test.sh               # offline controller tests (dash/BusyBox)
python3 scripts/package_ipk.py   # dist/com.hiskyzen.usbaudio_<ver>_all.ipk + .manifest.json
```

Windows (PowerShell): `scripts/setup-tools.ps1`, `scripts/build.ps1`, `scripts/test.ps1`.
The ipk is built with the Python standard library only (no ares-cli). A CMake file is
included for other ARM cross toolchains.

### Releasing

`.github/workflows/github-actions-build.yml` tests, builds and
packages every push. Pushing a `v*` tag also creates the GitHub release (ipk and
manifest) and publishes `dist/repo` — the self-hosted Homebrew Channel repository
(`repo`/`apps.json` in the repo.webosbrew.org format, the ipk, manifest, icon) — to GitHub
Pages. One-time setup: Settings → Pages → Source: **GitHub Actions**, and
Settings → Environments → `github-pages` → add the tag rule `v*` (by default only
`main` may deploy). An existing release gets its assets replaced; *Run workflow* on a
tag redeploys it. Bump `version` in
`app/appinfo.json` and `CHANGELOG.md` first. Locally, `python3 scripts/package_ipk.py
--repo-base <URL>` produces the same files.


### Developer install over SSH

```sh
python3 scripts/deploy.py --host 192.168.11.121
sh scripts/test.sh --tv          # + ARM bridge tests on the TV (synthetic capture)
```

SSH uses your system OpenSSH client with **public-key authentication only**
(agent, `~/.ssh` keys, `~/.ssh/config`, `known_hosts`; password prompts are
disabled). Set `LG_TV_HOST`, `LG_TV_USER`, `LG_TV_PORT` or `LG_TV_IDENTITY` to
override. `deploy.py` keeps the saved output mode and migrates pre-1.2 installs.

## Limitations

- One USB device at a time (the first connected, or the one set with `dac`).
- No adaptive resampling between the TV and DAC clocks: the queue is trimmed when it
  grows past 120 ms, so a rare dropout can occur over long sessions.
- Simultaneous use with the TV's own Bluetooth audio output or other capture users
  is untested. The firmware's capture interface is undocumented and may change.

## License

[MIT](LICENSE) © 2026 HiSkyZen. Development used AI assistance (Claude); see the
[changelog](CHANGELOG.md).
