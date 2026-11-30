#!/bin/sh
# webOS4 Audio Bridge controller (root). Shipped in the app's bin/ directory and
# run by the overlay app through the Homebrew Channel root service.
#
# Output modes (saved in $STATE_DIR/mode; re-applied at boot by the init.d hook):
#   tv    TV speaker only. Bridge stopped, webOS sound output = tv_speaker.
#   usb   USB audio only. Sound output = headphone (silences the TV speaker; the
#         remote's volume keys drive the headphone volume scenario). While no
#         USB audio device is connected the TV speaker is used instead, and the
#         device is used again as soon as it is reconnected.
#   both  TV speaker + USB audio. Sound output = tv_speaker; kept whether or not
#         a USB device is connected (USB playback resumes on reconnect).
# USB level = webOS volume (0 when muted) x usb-max / 100.
set -eu
# LG_PCM_USB_TEST_PATH / LG_PCM_USB_ASOUND exist for tests/test_controller.sh only.
PATH=${LG_PCM_USB_TEST_PATH:+$LG_PCM_USB_TEST_PATH:}/usr/sbin:/usr/bin:/sbin:/bin
ASOUND=${LG_PCM_USB_ASOUND:-/proc/asound}
SELF=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)/$(basename -- "$0")
BIN_DIR=${SELF%/*}
BRIDGE="$BIN_DIR/lg-pcm-usb"
STATE_DIR=${LG_PCM_USB_STATE:-/var/lib/lg-pcm-usb}
RUN=${LG_PCM_USB_RUN:-/tmp/lg-pcm-usb-runtime}
HOOK=${LG_PCM_USB_HOOK:-/var/lib/webosbrew/init.d/S90lg-pcm-usb}
MODE_FILE="$STATE_DIR/mode"
MAX_FILE="$STATE_DIR/usb-max"
DAC_FILE="$STATE_DIR/dac"
SPEAKER_FILE="$STATE_DIR/speaker-output"   # TV-speaker output to return to
PIDFILE="$RUN/supervisor.pid"
STATE="$RUN/state"
LOG="$RUN/bridge.log"
API=luna://com.webos.service.apiadapter/audio
# luna-send reads stdin and silently returns nothing when stdin is a closed
# pipe (e.g. under ssh or a service's exec), so always give it /dev/null.
luna() { luna-send -n 1 "$@" < /dev/null 2>/dev/null; }
mkdir -p "$RUN" "$STATE_DIR"

saved_mode() {
    m=$(cat "$MODE_FILE" 2>/dev/null || true)
    case "$m" in tv|usb|both) echo "$m";; *) echo tv;; esac
}
save() { printf '%s\n' "$2" > "$1.tmp.$$" && mv "$1.tmp.$$" "$1"; }
running() {
    [ -r "$PIDFILE" ] || return 1
    pid=$(cat "$PIDFILE")
    case "$pid" in ''|*[!0-9]*) return 1;; esac
    [ -r "/proc/$pid/cmdline" ] || return 1
    # Prevent a recycled PID from targeting another program.
    case " $(tr '\000' ' ' < "/proc/$pid/cmdline")" in
        *" $SELF supervise "*) kill -0 "$pid" 2>/dev/null;;
        *) return 1;;
    esac
}
# Prints "<card index> <card id>" of the USB audio playback device to use:
# the saved one ($DAC_FILE, an ALSA card id) when present, otherwise the first.
# Every snd-usb-audio card has stream0; capture-only devices are skipped.
usb_card() {
    want=$(cat "$DAC_FILE" 2>/dev/null || true); first=
    for stream in "$ASOUND"/card[0-9]*/stream0; do
        [ -r "$stream" ] && grep -q '^Playback:' "$stream" || continue
        dir=${stream%/stream0}; n=${dir##*/card}; id=$(cat "$dir/id" 2>/dev/null || echo "$n")
        [ -n "$first" ] || first="$n $id"
        if [ -n "$want" ] && [ "$want" = "$id" ]; then echo "$n $id"; return 0; fi
    done
    [ -z "$first" ] || echo "$first"
}
sound_output() {
    luna "$API/getSoundOutput" '{}' |
        sed -n 's/.*"soundOutput":"\([^"]*\)".*/\1/p'
}
# Change the webOS sound output only when needed; retry while services start at boot.
set_output() {
    n=0
    while [ "$(sound_output)" != "$1" ]; do
        if [ "$n" -ge 30 ]; then echo "Could not switch sound output to $1" >&2; return 1; fi
        [ "$n" -gt 0 ] && sleep 2
        luna "$API/changeSoundOutput" "{\"output\":\"$1\"}" >/dev/null || true
        n=$((n + 1))
    done
}
# Outputs that keep the TV speaker on are left as the user set them
# (e.g. "TV speaker + optical") and remembered, so leaving headphone (usb mode)
# returns to that variant; anything else becomes plain tv_speaker.
is_speaker() { case "$1" in tv_speaker|tv_external_speaker|tv_speaker_headphone) return 0;; esac; return 1; }
remember_speaker() { cur=$(sound_output); ! is_speaker "$cur" || [ "$(cat "$SPEAKER_FILE" 2>/dev/null)" = "$cur" ] || save "$SPEAKER_FILE" "$cur"; }
speaker_output() {
    cur=$(sound_output)
    if is_speaker "$cur"; then echo "$cur"; return; fi
    cur=$(cat "$SPEAKER_FILE" 2>/dev/null || true)
    if is_speaker "$cur"; then echo "$cur"; else echo tv_speaker; fi
}
# usb mode: headphone output while a device is connected, TV speaker otherwise.
usb_output() { if [ -n "$(usb_card)" ]; then echo headphone; else speaker_output; fi; }
install_hook() {
    [ -d "${HOOK%/*}" ] || return 0   # Homebrew Channel boot hooks unavailable
    hook="#!/bin/sh
# webOS4 Audio Bridge boot hook: re-applies the saved output mode. Written by
# $SELF; removes itself (and leaves the TV speaker on) once the app is gone.
S='$SELF'
if [ ! -f \"\$S\" ]; then
    [ \"\$(cat '$MODE_FILE' 2>/dev/null)\" != usb ] ||
        luna-send -n 1 $API/changeSoundOutput '{\"output\":\"tv_speaker\"}' </dev/null >/dev/null 2>&1
    rm -f \"\$0\"; exit 0
fi
( sleep 10; /bin/sh \"\$S\" apply ) < /dev/null >> /tmp/lg-pcm-usb-boot.log 2>&1 &
exit 0"
    [ "$(cat "$HOOK" 2>/dev/null || true)" = "$hook" ] && return 0
    printf '%s\n' "$hook" > "$HOOK.tmp.$$" && chmod 755 "$HOOK.tmp.$$" && mv "$HOOK.tmp.$$" "$HOOK"
}
start_supervisor() {
    if running; then return 0; fi
    [ -r "$MAX_FILE" ] || save "$MAX_FILE" 100
    [ -x "$BRIDGE" ] || chmod 755 "$BRIDGE"
    rm -f "$RUN/status.json"
    echo starting > "$STATE"
    # Not plain setsid: see --exec-clean in the bridge (luna socket inheritance).
    "$BRIDGE" --exec-clean /bin/sh "$SELF" supervise < /dev/null > /dev/null 2>&1 &
    printf '%s\n' "$!" > "$PIDFILE"
    sleep 1
    running || { echo 'Supervisor failed to start' >&2; return 1; }
}
stop_supervisor() {
    if running; then
        kill -TERM "$pid"
        count=0
        while running && [ "$count" -lt 8 ]; do sleep 1; count=$((count + 1)); done
        if running; then echo 'Still stopping; check log' >&2; return 1; fi
    fi
    rm -f "$PIDFILE"
    echo stopped > "$STATE"
}
apply_mode() { # the bridge is (re)started even if the output switch fails
    rc=0
    case "$1" in
    tv)   stop_supervisor; set_output "$(speaker_output)" || rc=$?;;
    usb)  remember_speaker; set_output "$(usb_output)" || rc=$?; start_supervisor;;
    both) set_output "$(speaker_output)" || rc=$?; start_supervisor;;
    esac
    return "$rc"
}
json_escape() { printf '%s' "$1" | tr -d '[:cntrl:]' | sed 's/\\/\\\\/g; s/"/\\"/g'; }
raw_json() { # $1: file or "-" for stdin; prints a one-line JSON object or null
    if [ "$1" = - ]; then v=$(cat 2>/dev/null || true); else v=$(cat "$1" 2>/dev/null || true); fi
    v=$(printf '%s' "$v" | tr -d '\n')
    case "$v" in '{'*'}') printf '%s' "$v";; *) printf 'null';; esac
}
# Cached result of the bridge's HAL probe: ok | unsupported (this webOS build
# lacks the DILE/HAL PCM capture ABI). A running bridge implies ok.
supported() {
    if running; then echo ok; return; fi
    if [ ! -r "$RUN/probe" ]; then
        [ -x "$BRIDGE" ] || chmod 755 "$BRIDGE" 2>/dev/null || true
        rc=0; "$BRIDGE" --probe > "$RUN/probe.log" 2>&1 < /dev/null || rc=$?
        case "$rc" in 0) echo ok > "$RUN/probe";; 3) echo ok;; *) echo unsupported > "$RUN/probe";; esac
    fi
    cat "$RUN/probe" 2>/dev/null || true
}
supervise() {
    stopping= child=
    trap 'stopping=1; [ -z "$child" ] || kill -TERM "$child" 2>/dev/null || true' TERM INT
    fails=0 last=
    while [ -z "$stopping" ]; do
        card=$(usb_card); m=$(saved_mode)
        # usb mode follows the device: act on connect/disconnect and mode changes
        # only, so a manual change in the TV's own settings is left alone.
        now="$m:${card:+present}"
        if [ "$now" != "$last" ] && [ "$m" = usb ]; then
            want=$(usb_output)
            if [ "$(sound_output)" != "$want" ]; then
                luna "$API/changeSoundOutput" "{\"output\":\"$want\"}" >/dev/null || true
                what="no device"; [ -z "$card" ] || what="${card#* } connected"
                echo "$(date '+%F %T') usb mode: $what -> $want" >> "$LOG"
            fi
        fi
        last=$now
        if [ -z "$card" ]; then
            echo waiting_dac > "$STATE"; rm -f "$RUN/status.json"
            sleep 1 & wait $! || true; continue
        fi
        # Keep the tmpfs log bounded across restarts.
        if [ -f "$LOG" ] && [ "$(wc -c < "$LOG")" -gt 262144 ]; then tail -200 "$LOG" > "$LOG.tmp"; mv "$LOG.tmp" "$LOG"; fi
        dev="hw:${card%% *},0"
        echo "$(date '+%F %T') start $dev (${card#* })" >> "$LOG"
        echo running > "$STATE"
        began=$(cut -d. -f1 /proc/uptime)
        "$BRIDGE" --output alsa --device "$dev" --volume 100 --volume-file "$MAX_FILE" \
            --tv-volume --status "$RUN/status.json" >> "$LOG" 2>&1 < /dev/null &
        child=$!
        rc=0; wait "$child" || rc=$?
        # A trapped signal interrupts wait; wait again for the bridge's own cleanup.
        while kill -0 "$child" 2>/dev/null; do wait "$child" || rc=$?; done
        child=
        [ -z "$stopping" ] || break
        echo "$(date '+%F %T') bridge exited rc=$rc" >> "$LOG"
        # Unplugged device: go straight back to the loop to switch outputs.
        [ -n "$(usb_card)" ] || continue
        echo restarting > "$STATE"
        # Back off when the bridge keeps failing quickly (e.g. capture unavailable).
        if [ $(( $(cut -d. -f1 /proc/uptime) - began )) -lt 10 ]; then fails=$((fails + 1)); else fails=0; fi
        delay=2; [ "$fails" -lt 2 ] || delay=$((fails * 5)); [ "$delay" -le 30 ] || delay=30
        sleep "$delay" & wait $! || true
    done
    echo stopped > "$STATE"
}
case "${1:-status}" in
mode)
    case "${2:-}" in
    tv|usb|both)
        if [ "$2" = usb ] && [ -z "$(usb_card)" ]; then
            echo 'No USB audio device is connected; choose tv or both.' >&2; exit 3
        fi
        save "$MODE_FILE" "$2"; install_hook; apply_mode "$2"; echo "Mode $2";;
    '') saved_mode;;
    *) echo 'Usage: tv-audio.sh mode tv|usb|both' >&2; exit 2;;
    esac;;
apply)   # Boot hook. Saved tv mode leaves the user's own output choice untouched.
    m=$(saved_mode); install_hook; [ "$m" = tv ] || apply_mode "$m"; echo "Mode $m";;
stop)    /bin/sh "$SELF" mode tv;;  # Stopping USB returns sound to the TV speaker.
halt)    stop_supervisor; echo Halted;;  # updates: keep mode and sound output
supervise) supervise;;
dac)
    case "${2:-}" in
    '') cat "$DAC_FILE" 2>/dev/null || echo auto;;
    auto) rm -f "$DAC_FILE"; echo 'USB device: first connected';;
    *[!A-Za-z0-9_-]*) echo 'Usage: tv-audio.sh dac auto|<ALSA card id>' >&2; exit 2;;
    *) save "$DAC_FILE" "$2"; echo "USB device: $2 (restart the mode to switch now)";;
    esac;;
devices) # USB audio playback devices: index, ALSA id, name
    for stream in "$ASOUND"/card[0-9]*/stream0; do
        [ -r "$stream" ] && grep -q '^Playback:' "$stream" || continue
        dir=${stream%/stream0}; n=${dir##*/card}
        echo "$n $(cat "$dir/id") $(sed -n "s/^ *$n \[.*\]: [^ ]* - //p" "$ASOUND/cards")"
    done;;
status)
    echo "Mode $(saved_mode), output $(sound_output), supervisor $(running && echo "running (PID $pid)" || echo stopped), state $(cat "$STATE" 2>/dev/null || echo stopped), usb-max $(cat "$MAX_FILE" 2>/dev/null || echo 100)%"
    [ ! -r "$RUN/status.json" ] || cat "$RUN/status.json";;
status-json) # one line, for the overlay app
    card=$(usb_card); n=${card%% *}; name=
    [ -z "$card" ] || name=$(sed -n "s/^ *$n \[.*\]: [^ ]* - //p" "$ASOUND/cards")
    sup=false; ! running || sup=true
    printf '{"mode":"%s","supervisor":%s,"state":"%s","supported":"%s","dac":"%s","dacName":"%s","usbMax":"%s","audio":%s,"sound":%s,"bridge":%s}\n' \
        "$(saved_mode)" "$sup" "$(json_escape "$(cat "$STATE" 2>/dev/null || echo stopped)")" \
        "$(supported)" "${card:+hw:$n,0}" "$(json_escape "$name")" \
        "$(json_escape "$(cat "$MAX_FILE" 2>/dev/null || echo 100)")" \
        "$(luna luna://com.webos.audio/getVolume '{}' | raw_json -)" \
        "$(luna "$API/getSoundOutput" '{}' | raw_json -)" \
        "$(raw_json "$RUN/status.json")";;
max|volume)
    value=${2:-}
    case "$value" in ''|*[!0-9]*) echo 'Usage: tv-audio.sh max 0..100' >&2; exit 2;; esac
    [ "${#value}" -le 3 ] && [ "$value" -le 100 ] || { echo 'Value must be 0..100' >&2; exit 2; }
    value=$(printf '%s' "$value" | sed 's/^0*//'); value=${value:-0}
    save "$MAX_FILE" "$value"
    echo "USB max $value% (USB level = TV volume x $value%)";;
log) tail -30 "$LOG";;
*) echo 'Usage: tv-audio.sh mode [tv|usb|both] | status | status-json | max 0..100 | dac [auto|ID] | devices | stop | log' >&2; exit 2;;
esac
