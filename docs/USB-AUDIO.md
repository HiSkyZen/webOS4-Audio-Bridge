# USB audio device compatibility

[한국어](USB-AUDIO.ko.md)

The bridge plays through the Linux `snd-usb-audio` driver of the TV, so in principle
any **USB Audio Class (UAC) playback device** works: USB DACs and dongles, USB
speakers and sound bars with a USB audio input, USB headsets, audio interfaces.

## What the tested TV provides

| | Tested TV (M16PP, webOS 4.4.3) |
|---|---|
| Kernel / driver | Linux 4.4.84, `snd-usb-audio` loaded |
| USB host controllers | xHCI (USB 3.0 and 2.0 root hubs), 3 × EHCI (high speed), 3 × OHCI (full speed) |
| UAC versions | UAC1 and UAC2 (Linux 4.4). UAC3 support arrived in Linux 4.17; UAC3 devices normally also offer a UAC1/2 configuration, which is used instead |
| ALSA user space | alsa-lib with the `plug` layer (`plughw:`) |
| Bus power | standard USB 2.0 port budget; power-hungry DAC/amps need a powered hub or their own supply |

## How a device is opened

1. The controller picks the first sound card whose `/proc/asound/cardN/stream0`
   has a `Playback:` section (or the card set with `tv-audio.sh dac <id>`), and
   uses PCM device 0 of it: `hw:N,0`.
2. The bridge first opens `hw:N,0` with the capture format unchanged: S16_LE,
   48 kHz, stereo (the HAL format on the tested TV). This is bit-exact apart from
   the volume scaling.
3. If the device rejects that format (24/32-bit-only DACs, 44.1 kHz-only devices,
   mono or multichannel-only devices), the bridge reopens it as `plughw:N,0` and
   alsa-lib converts it:
   - **Sample format:** 16 → 24/32 bit is lossless (zero padding).
   - **Channels:** stereo is mapped to mono or to the first two channels of a
     multichannel device by alsa-lib's default routing.
   - **Rate:** 48 → 44.1 kHz uses alsa-lib's built-in linear resampler. This
     works but is lower quality than a dedicated resampler; prefer devices that
     accept 48 kHz (nearly all UAC devices do).

The log (`tv-audio.sh log`) says `ALSA output via plughw:N,0 (converted)` when
conversion is in use. To see what a device supports: `cat /proc/asound/cardN/stream0`
(formats, channels and rates for each altsetting).

## Expected to work

- UAC1 full-speed devices (most USB-C/3.5 mm dongles, USB speakers, headsets).
- UAC2 high-speed DACs, including 24/32-bit and high-rate capable ones (played at
  48 kHz).
- Devices with both playback and capture (headsets): only playback is used.
- Several devices connected at once: one is used (first found, or `dac <id>`).

## Not supported

- Devices that are not USB Audio Class (vendor-specific drivers or firmware
  upload, some older Creative/ASUS cards in proprietary mode).
- Bluetooth adapters/transmitters that are not UAC (use the TV's own Bluetooth
  output instead).
- Phones or computers acting as USB audio "accessories".
- HID buttons on headsets (volume/mute keys on the device) are not mapped; use
  the TV remote.
- Hardware volume of the device is not touched; set it once at a comfortable
  maximum and control the level with the TV remote.

## Clocking

The TV's audio clock and the DAC's clock are independent and there is no
adaptive resampling. The bridge keeps at most 120 ms queued: if the DAC runs slower
the oldest audio is trimmed, if it runs faster an underrun is recovered. Either
can cause a short glitch after long playback; the counters `dropped_bytes` and
`xruns` in `tv-audio.sh status` show it.

## Verified devices

| Device | USB | Result |
|---|---|---|
| Apple USB-C to 3.5 mm Headphone Jack Adapter | UAC, full speed (OHCI) | Works, `hw:` direct (S16_LE 48 kHz) |

Reports for other devices are welcome: include `cat /proc/asound/cards`,
`cat /proc/asound/cardN/stream0` and `tv-audio.sh log`.
