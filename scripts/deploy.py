"""Developer install: copy the release ipk to the TV over SSH and install it.

End users install the ipk from Homebrew Channel instead; this script is for
development and for migrating installs made by pre-1.2 deploy scripts
(/home/root/lg-pcm-usb and the com.lgpcmusb.output app). The saved output
mode and USB max level are kept and re-applied after the update.
SSH uses your OpenSSH setup with public-key authentication (see tv.py).
Build first: scripts/build.(sh|ps1), then scripts/package_ipk.py.
"""
import argparse
import json
import tv

APPS = '/media/developer/apps/usr/palm/applications'
LEGACY_DIR = '/home/root/lg-pcm-usb'
LEGACY_APP = 'com.lgpcmusb.output'
STATE = '/var/lib/lg-pcm-usb'


def install_ipk(app_id, remote_ipk):
    """appInstallService answers asynchronously; wait for a final state."""
    _, out = tv.run(
        "luna-send -i luna://com.webos.appInstallService/dev/install "
        f"'{{\"id\":\"{app_id}\",\"ipkUrl\":\"{remote_ipk}\",\"subscribe\":true}}' "
        "</dev/null >/tmp/lg-pcm-usb-install.log 2>&1 & p=$!; n=0; "
        "while [ $n -lt 60 ] && ! grep -q -E '\"state\":\"(installed|install failed)\"|errorCode' /tmp/lg-pcm-usb-install.log; "
        "do sleep 1; n=$((n+1)); done; kill $p 2>/dev/null; rm -f " + remote_ipk + "; "
        "grep -o -E '\"state\":\"(installed|install failed)\"|\"errorCode\":[^,]*,\"errorText\":\"[^\"]*\"' "
        "/tmp/lg-pcm-usb-install.log | tail -1", timeout=120)
    if '"installed"' not in out:
        raise SystemExit('Install did not finish; see /tmp/lg-pcm-usb-install.log on the TV:\n' + out)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--host', default=tv.HOST)
    args = p.parse_args()
    tv.HOST = args.host
    app = json.loads((tv.ROOT / 'app' / 'appinfo.json').read_text(encoding='utf-8'))
    app_id = app['id']
    ipk = tv.ROOT / 'dist' / f"{app_id}_{app['version']}_all.ipk"
    if not ipk.exists():
        raise SystemExit(f'{ipk} missing: run scripts/package_ipk.py')
    ctl = f'{APPS}/{app_id}/bin/tv-audio.sh'

    # Stop the bridge but keep the mode/output; carry 1.0/1.1 settings over.
    tv.run(f'for s in {ctl} {LEGACY_DIR}/tv-audio.sh; do [ ! -f "$s" ] || /bin/sh "$s" halt; done; '
           f'mkdir -p {STATE}; for f in mode usb-max; do '
           f'[ -e {STATE}/$f ] || [ ! -r {LEGACY_DIR}/$f ] || cp {LEGACY_DIR}/$f {STATE}/$f; done')
    remote_ipk = f'/tmp/{ipk.name}'
    tv.put(ipk, remote_ipk)
    install_ipk(app_id, remote_ipk)
    # Remove the pre-1.2 layout (separate app id and /home/root install).
    tv.run(f'[ ! -d {APPS}/{LEGACY_APP} ] || luna-send -n 1 luna://com.webos.appInstallService/dev/remove '
           f'\'{{"id":"{LEGACY_APP}"}}\' </dev/null >/dev/null; rm -rf {LEGACY_DIR}')
    _, out = tv.run(f'/bin/sh {ctl} apply; /bin/sh {ctl} status')
    print(out.strip())
    print(f"Installed {app_id} {app['version']}. Open '{app['title']}' from the launcher.")


if __name__ == '__main__':
    main()
