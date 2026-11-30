#!/bin/sh
# Offline tests for scripts/tv-audio.sh: USB device connect/disconnect handling
# per output mode, status JSON, boot hook. Fakes luna-send, /proc/asound and
# the bridge; runs on any Linux/WSL with a POSIX sh, setsid and python3.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
T=$(mktemp -d); trap 'sh "$T/app/bin/tv-audio.sh" halt >/dev/null 2>&1 || true; rm -rf "$T"' EXIT
mkdir -p "$T/fake" "$T/app/bin" "$T/asound" "$T/hooks"
cp "$ROOT/scripts/tv-audio.sh" "$T/app/bin/"
echo tv_speaker > "$T/output"
cat > "$T/fake/luna-send" <<F
#!/bin/sh
uri=\$3; payload=\$4
echo "\$uri \$payload" >> "$T/luna.log"
case "\$uri" in
*/getSoundOutput) printf '{"returnValue":true,"soundOutput":"%s"}\n' "\$(cat "$T/output")";;
*/changeSoundOutput) echo "\$payload" | sed 's/.*"output":"\([^"]*\)".*/\1/' > "$T/output"; echo '{"returnValue":true}';;
*/getVolume) echo '{"returnValue":true,"scenario":"mastervolume_tv_speaker","volume":7,"muted":false}';;
esac
F
# Fake bridge: plays until its card disappears (like an ALSA "No such device").
cat > "$T/app/bin/lg-pcm-usb" <<F
#!/bin/sh
[ "\$1" = --probe ] && exit 0
if [ "\$1" = --exec-clean ]; then shift; exec python3 -c 'import os, sys; os.closerange(3, 65536); os.setsid(); os.execvp(sys.argv[1], sys.argv[1:])' "\$@"; fi
trap 'exit 0' TERM
while [ -d "$T/asound/card1" ]; do echo '{"state":"running"}' > "$T/run/status.json"; sleep 0.2; done
echo 'ALSA write: No such device' >&2; exit 5
F
chmod 755 "$T/fake/luna-send" "$T/app/bin/lg-pcm-usb"
export LG_PCM_USB_TEST_PATH="$T/fake" LG_PCM_USB_ASOUND="$T/asound" LG_PCM_USB_STATE="$T/state" \
       LG_PCM_USB_RUN="$T/run" LG_PCM_USB_HOOK="$T/hooks/S90lg-pcm-usb"
C() { sh "$T/app/bin/tv-audio.sh" "$@"; }
plug() {
    printf ' 0 [lg115x         ]: lg115x - lg115x\n 1 [Dongle         ]: USB-Audio - Test USB DAC\n' > "$T/asound/cards"
    mkdir -p "$T/asound/card1"; echo Dongle > "$T/asound/card1/id"
    printf 'Test USB DAC at usb-1, full speed : USB Audio\n\nPlayback:\n  Status: Stop\n' > "$T/asound/card1/stream0"
}
unplug() { rm -rf "$T/asound/card1"; printf ' 0 [lg115x         ]: lg115x - lg115x\n' > "$T/asound/cards"; }
pass=0
check() { if eval "$2"; then pass=$((pass + 1)); echo "PASS $1"; else echo "FAIL $1 ($2)"; C log || true; exit 1; fi; }
# Poll up to 5 s for a condition (supervisor reacts within ~1 s).
until_() { n=0; while ! eval "$1"; do n=$((n + 1)); [ "$n" -lt 25 ] || return 1; sleep 0.2; done; }
out() { cat "$T/output"; }
state() { cat "$T/run/state"; }
json() { C status-json | python3 -c "import json,sys; d=json.load(sys.stdin); print(d$1)"; }

echo tv_external_speaker > "$T/output"; unplug
rc=0; C mode usb 2>/dev/null || rc=$?
check 'usb mode refused without a device' '[ "$rc" = 3 ] && [ "$(C mode)" = tv ]'
check 'status JSON valid without device/bridge' '[ "$(json "[\"dac\"]")" = "" ] && [ "$(json "[\"bridge\"]")" = None ]'
check 'unsupported probe reported as ok on a supported build' '[ "$(json "[\"supported\"]")" = ok ]'
plug
# Run like Homebrew Channel's exec: with an extra inherited descriptor (fd 7).
( exec 7> "$T/leaked-fd"; C mode usb >/dev/null )
check 'supervisor does not inherit the caller'"'"'s descriptors (luna sockets)' '! ls -l /proc/$(cat "$T/run/supervisor.pid")/fd | grep -q leaked-fd'
check 'usb mode: headphone output, bridge running' 'until_ "[ \"\$(out)\" = headphone ] && [ \"\$(state)\" = running ]"'
check 'status JSON lists device' '[ "$(json "[\"dac\"]")" = hw:1,0 ] && [ "$(json "[\"dacName\"]")" = "Test USB DAC" ]'
check 'boot hook installed and points at controller' 'grep -q "$T/app/bin/tv-audio.sh" "$T/hooks/S90lg-pcm-usb"'
unplug
check 'usb mode, unplugged: back to the remembered TV speaker output' 'until_ "[ \"\$(out)\" = tv_external_speaker ] && [ \"\$(state)\" = waiting_dac ]"'
check 'usb mode remembered while unplugged' '[ "$(C mode)" = usb ] && [ "$(json "[\"mode\"]")" = usb ]'
plug
check 'usb mode, replugged: back to USB' 'until_ "[ \"\$(out)\" = headphone ] && [ \"\$(state)\" = running ]"'
C mode both >/dev/null
check 'both mode: remembered TV speaker output + bridge' '[ "$(out)" = tv_external_speaker ] && until_ "[ \"\$(state)\" = running ]"'
unplug
check 'both mode, unplugged: waits, output unchanged' 'until_ "[ \"\$(state)\" = waiting_dac ]" && [ "$(out)" = tv_external_speaker ] && [ "$(C mode)" = both ]'
rc=0; C mode both >/dev/null || rc=$?
check 'both mode can be chosen without a device' '[ "$rc" = 0 ]'
plug
check 'both mode, replugged: USB resumes, output unchanged' 'until_ "[ \"\$(state)\" = running ]" && [ "$(out)" = tv_external_speaker ]'
echo headphone > "$T/output"; sleep 1.5
check 'manual output change is not fought while connected' '[ "$(out)" = headphone ]'
echo bt_soundbar > "$T/output"; C mode tv >/dev/null
check 'tv mode from another output: remembered TV speaker output, supervisor stopped' '[ "$(out)" = tv_external_speaker ] && [ "$(state)" = stopped ] && [ "$(json "[\"supervisor\"]")" = False ]'
C mode usb >/dev/null; C halt >/dev/null
check 'halt keeps mode and output' '[ "$(C mode)" = usb ] && [ "$(out)" = headphone ]'
unplug; C apply >/dev/null
check 'boot apply in usb mode without device: TV speaker' '[ "$(out)" = tv_external_speaker ] && until_ "[ \"\$(state)\" = waiting_dac ]"'
plug
check 'boot apply, device appears later: USB' 'until_ "[ \"\$(out)\" = headphone ] && [ \"\$(state)\" = running ]"'
C mode tv >/dev/null
echo "$pass checks passed"
