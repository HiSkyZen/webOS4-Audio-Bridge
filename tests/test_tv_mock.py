"""ARM integration tests on the TV with a synthetic capture library (the LG DSP
capture is not called). Needs build/test-ring, build/libhal_audio_pcm.so.2 and
dist/lg-pcm-usb. A running bridge holds the single capture lock, so the
installed app's bridge is halted for the run and re-applied afterwards.
SSH: system OpenSSH with public-key authentication (scripts/tv.py).
"""
import json
from pathlib import Path
import shlex
import sys
import time
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import tv  # noqa: E402

CTL = '/media/developer/apps/usr/palm/applications/com.hiskyzen.usbaudio/bin/tv-audio.sh'
EXPECTED_HALF = b''.join(int((i % 257 - 128) / 2).to_bytes(2, 'little', signed=True) for i in range(2048))


def main():
    results = []
    remote = '/tmp/lg-pcm-usb-tests/run-' + str(int(time.time()))

    def run(cmd):
        return tv.run(cmd, check=False, timeout=60)

    def check(name, passed, detail=''):
        results.append({'name': name, 'passed': bool(passed), 'detail': detail})
        print(('PASS ' if passed else 'FAIL ') + name)
        if not passed:
            raise AssertionError(detail)

    run(f'[ ! -f {CTL} ] || /bin/sh {CTL} halt')
    try:
        code, log = run('mkdir -p ' + remote)
        assert code == 0, log
        for local, dest, mode in [('dist/lg-pcm-usb', 'bridge', '0755'), ('build/test-ring', 'test-ring', '0755'),
                                  ('build/libhal_audio_pcm.so.2', 'libhal_audio_pcm.so.2', '0644')]:
            tv.put(tv.ROOT / local, f'{remote}/{dest}', mode)
        code, log = run(f'ln -s libhal_audio_pcm.so.2 {remote}/libdile_audio_pcm.so.1; {remote}/test-ring')
        check('ARM ring: 1 million concurrent frames + wraparound', code == 0, log)
        base = f'LD_LIBRARY_PATH={remote} {remote}/bridge'

        def case(mode, expected, extra='', needs_stop=True):
            status, path = f'{remote}/{mode}.json', f'{remote}/{mode}.raw'
            rc, output = run(f'MOCK_MODE={mode} {base} --output file --device {path} '
                             f'--duration 1 --status {status} {extra}')
            valid = rc == expected
            if needs_stop:
                valid &= 'mock: stop' in output
            check(mode, valid, f'rc={rc}\n' + output)
            if expected == 0:
                data, report = tv.read(path), json.loads(tv.read(status))
                assert report['submitted_bytes'] == len(data)
                assert len(data) > 100000 and len(data) % 4 == 0
                return data, report
            return None, None

        data, _ = case('normal', 0, '--volume 50')
        check('PCM byte fidelity / 50% attenuation', data[:4096] == EXPECTED_HALF)
        data, _ = case('mute', 0, '--volume 0')
        check('software mute is all-zero PCM', not any(data))
        data, _ = case('default-quiet', 0)
        peak = max(abs(int.from_bytes(data[i:i + 2], 'little', signed=True)) for i in range(0, len(data), 2))
        check('default volume is 1%', peak == 1, str(peak))
        _, report = case('overflow', 0)
        check('bounded queue drops under overload', report['dropped_bytes'] > 0, str(report))
        case('no-data', 4, '--duration 3 --timeout 1')
        case('malformed', 4)
        case('fail-gain', 1, needs_stop=False)
        case('fail-start', 1)
        case('fail-reg', 1)
        case('fail-stop', 6)
        case('bad-format', 1, needs_stop=False)
        # Starts a mock producer, rejects a second instance, and shuts down by SIGTERM.
        rc, log = run(f'{base} --output file --device {remote}/signal.raw --duration 30 '
                      f'> {remote}/signal.log 2>&1 & p=$!; sleep 1; '
                      f'{base} --probe > {remote}/second.log 2>&1; second=$?; '
                      f'kill -TERM "$p"; wait "$p"; first=$?; '
                      f'echo first=$first second=$second; cat {remote}/signal.log')
        check('singleton lock + SIGTERM cleanup',
              'first=0 second=3' in log and 'mock: unregister' in log and 'mock: stop' in log, log)
        # A live volume file change must affect subsequent frames without restarting.
        rc, log = run(f'echo 100 > {remote}/volume; {base} --output file --device {remote}/live.raw '
                      f'--volume-file {remote}/volume --duration 3 > {remote}/live.log 2>&1 & p=$!; '
                      f'sleep 1; echo 0 > {remote}/volume; wait "$p"; cat {remote}/live.log')
        data = tv.read(remote + '/live.raw')
        check('live volume change to mute', rc == 0 and any(data[:4096]) and not any(data[-8192:]), log)
        # --tv-volume: mock luna subscription reports 50%, exits (respawn path),
        # then reports mute. Real luna-send is replaced through LG_TV_VOLUME_CMD.
        flag = remote + '/tv-volume.flag'
        luna = ('if [ -e ' + flag + ' ]; then printf \'{"changed":["muted"],"muted":true,"volume":50}\\n\'; sleep 10; '
                'else touch ' + flag + '; printf \'{"returnValue":true,"volumeMax":100,"muted":false,"volume":50}\\n\'; sleep 1; fi')
        rc, log = run(f'LG_TV_VOLUME_CMD={shlex.quote(luna)} {base} --output file --device {remote}/tv.raw '
                      f'--volume 100 --tv-volume --duration 4 2>&1')
        data = tv.read(remote + '/tv.raw')
        half = any(data[i:i + 4096] == EXPECTED_HALF for i in range(0, len(data) - 4096, 4096))
        check('TV volume 50% -> subscription respawn -> TV mute', rc == 0 and half and not any(data[-8192:])
              and 'TV level 50%' in log and 'retry in 1000ms' in log and 'muted=1 -> TV level 0%' in log, log)
    finally:
        run(f'[ ! -f {CTL} ] || /bin/sh {CTL} apply >/dev/null')
    out = tv.ROOT / '.local' / 'mock-test-results.json'
    out.parent.mkdir(exist_ok=True)
    out.write_text(json.dumps(results, indent=2), encoding='utf-8')
    print(f'{len(results)} checks passed; TV test files: {remote}')


if __name__ == '__main__':
    main()
