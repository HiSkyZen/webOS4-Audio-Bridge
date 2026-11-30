# Changelog — webOS4 Audio Bridge

## 1.2.1 — 2026-12-01

- Fixed: after choosing an output in the popup, the popup could hang on
  "Checking status…" / "Applying…" until reboot. The supervisor started through
  Homebrew Channel's root service inherited that service's luna hub sockets, so
  the hub kept a dead service registered. The supervisor is now started with all
  inherited descriptors closed (`lg-pcm-usb --exec-clean`).
- The popup gives up on an unanswered root-service call (15 s, 40 s for a mode
  change) and shows "No response" instead of waiting forever.

## 1.2.0 — 2026-12-01

- Self-contained Homebrew Channel package `com.hiskyzen.usbaudio`: the bridge and
  controller ship in the app (`bin/`); settings in `/var/lib/lg-pcm-usb`; the boot
  hook is written on first use and removes itself after uninstall.
- USB device disconnect handling: *USB audio* can only be chosen with a device
  connected; in *USB audio* mode an unplugged device switches sound to the TV
  speaker and a reconnected one switches it back (choice remembered); *TV + USB*
  is kept regardless of connection. Fixes the popup's "unexpected controller
  reply" error without a device.
- The TV-speaker output variant in use (e.g. TV speaker + optical) is kept and
  restored instead of being replaced with plain TV speaker.
- Wider USB Audio Class support: devices that reject S16_LE / 48 kHz / stereo are
  reopened through ALSA `plughw` with format, rate and channel conversion;
  `dac` and `devices` commands for several connected devices.
- Popup: "USB audio" naming, shorter key hint, disabled choices for unavailable
  modes, "not supported" state for TVs without the capture interface.
- Launcher icon blends into its tile (`iconColor`).
- Fixed: `luna-send` returned nothing when stdin was a closed pipe.
- Distribution: self-hosted Homebrew Channel repository on GitHub Pages
  (`apps.json`), GitHub releases with manifest, CI workflow template; optional
  webosbrew apps-repo package file.
- Developer tooling: public-key-only SSH through the system OpenSSH client,
  `scripts/build.sh`/`test.sh`, offline controller tests. MIT license. English
  documentation with Korean translations. Project renamed webOS4-Audio-Bridge.

## 1.1.0 — 2026-11-30

- USB volume follows the webOS volume and mute (luna subscription).
- Output modes TV / USB / both, supervisor with reconnect, boot hook.
- Overlay popup app with 8 languages.

## 1.0.0 — 2026-11-30

- DILE PCM capture → ALSA USB bridge for LG M16PP (webOS 4.4.3).

Development of this project used AI assistance (Anthropic Claude) under the
author's direction, with testing on a real TV.
