"""Build the release ipk, its manifest and the self-hosted repository (stdlib only).

Output:
  dist/<id>_<version>_all.ipk       webOS package format 2 (same ar layout as
                                     ares-package: debian-binary, control.tar.gz,
                                     data.tar.gz)
  dist/<id>.manifest.json            Homebrew manifest for a GitHub release
                                     (ipkUrl relative to the manifest)
  dist/repo/                         self-hosted Homebrew Channel repository for
                                     GitHub Pages: repo (= apps.json, same format
                                     as repo.webosbrew.org/api/apps.json), the ipk,
                                     an absolute-URL manifest, icon, description

The package is self-contained: the web app from app/ plus bin/lg-pcm-usb
(build it first: scripts/build.sh or scripts/build.ps1) and bin/tv-audio.sh.
"""
import argparse
import gzip
import html
import shutil
import hashlib
import io
import json
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / 'app'
MTIME = 1764460800  # fixed timestamp: reproducible package bytes
DEFAULT_SOURCE = 'https://github.com/HiSkyZen/webOS4-Audio-Bridge'
DEFAULT_REPO = 'https://hiskyzen.github.io/webOS4-Audio-Bridge'
CATEGORY = 'multimedia'
SHORT_DESCRIPTION = 'Play TV sound on USB audio devices, volume follows the remote'
DESCRIPTION = """Play TV sound through a USB audio device (USB DAC, USB speaker or headset)
instead of, or together with, the TV speaker. The USB volume follows the TV remote,
and an overlay popup switches between TV speaker, USB audio and both without leaving
what you are watching. If the USB device is unplugged, sound moves to the TV speaker
and back when it is reconnected.

Requires root (Homebrew Channel root service). Uses the firmware's PCM capture
interface; tested on webOS 4.4.3 (LG M16PP). The popup reports when a TV is not
supported. Supports USB Audio Class 1/2 playback devices."""


def tar_gz(files):
    """files: list of (archive path, bytes or None for a directory, mode)."""
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode='w', format=tarfile.GNU_FORMAT) as tar:
        for name, data, mode in files:
            info = tarfile.TarInfo(name)
            info.mtime, info.mode, info.uid, info.gid = MTIME, mode, 0, 0
            info.uname = info.gname = 'root'
            if data is None:
                info.type = tarfile.DIRTYPE
                tar.addfile(info)
            else:
                info.size = len(data)
                tar.addfile(info, io.BytesIO(data))
    out = io.BytesIO()
    with gzip.GzipFile(fileobj=out, mode='wb', mtime=MTIME) as gz:
        gz.write(raw.getvalue())
    return out.getvalue()


def ar(members):
    out = bytearray(b'!<arch>\n')
    for name, data in members:
        header = (f'{name:<16}{MTIME:<12}{0:<6}{0:<6}{0o100644:<8o}{len(data):<10}`\n').encode()
        assert len(header) == 60
        out += header + data + (b'\n' if len(data) % 2 else b'')
    return bytes(out)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--source-url', default=DEFAULT_SOURCE, help='project page for the manifest')
    p.add_argument('--repo-base', default=DEFAULT_REPO,
                   help='public URL of dist/repo (GitHub Pages) for the self-hosted repository')
    p.add_argument('--icon-uri', help='icon URL (default: <repo-base>/icon160.png)')
    args = p.parse_args()

    info = json.loads((APP / 'appinfo.json').read_text(encoding='utf-8'))
    app_id, version = info['id'], info['version']
    bridge = ROOT / 'dist' / 'lg-pcm-usb'
    if not bridge.exists():
        raise SystemExit(f'{bridge} missing: build it first (scripts/build.sh or scripts/build.ps1)')
    if bridge.read_bytes()[:4] != b'\x7fELF':
        raise SystemExit(f'{bridge} is not an ELF executable')

    app_dir = f'./usr/palm/applications/{app_id}/'
    pkg_dir = f'./usr/palm/packages/{app_id}/'
    dirs = {'./', './usr/', './usr/palm/', './usr/palm/applications/', app_dir,
            app_dir + 'bin/', './usr/palm/packages/', pkg_dir}
    files, size = [], 0
    for path in sorted(p for p in APP.rglob('*') if p.is_file()):
        rel = path.relative_to(APP).as_posix()
        parts = rel.split('/')[:-1]
        for i in range(len(parts)):
            dirs.add(app_dir + '/'.join(parts[:i + 1]) + '/')
        files.append((app_dir + rel, path.read_bytes(), 0o644))
    # Native bridge and controller; tv-audio.sh also restores the bit at run time.
    files.append((app_dir + 'bin/lg-pcm-usb', bridge.read_bytes(), 0o755))
    files.append((app_dir + 'bin/tv-audio.sh', (ROOT / 'scripts' / 'tv-audio.sh').read_bytes(), 0o755))
    files.append((app_dir + 'LICENSE', (ROOT / 'LICENSE').read_bytes(), 0o644))
    size = sum(len(d) for _, d, _ in files)
    package_info = json.dumps({'app': app_id, 'id': app_id, 'loc_name': info['title'],
                               'package_format_version': 2, 'vendor': info['vendor'],
                               'version': version}, ensure_ascii=False, indent=2).encode()
    files.append((pkg_dir + 'packageinfo.json', package_info, 0o644))
    entries = [(d, None, 0o755) for d in sorted(dirs)] + files
    control = (f'Package: {app_id}\nVersion: {version}\nSection: misc\nPriority: optional\n'
               f'Architecture: all\nInstalled-Size: {(size + 1023) // 1024}\n'
               f'Maintainer: {info["vendor"]}\nDescription: {info["title"]}\n'
               f'webOS-Package-Format-Version: 2\nwebOS-Packager-Version: x.y.x\n').encode()
    ipk = ar([('debian-binary', b'2.0\n'),
              ('control.tar.gz', tar_gz([('./', None, 0o755), ('./control', control, 0o644)])),
              ('data.tar.gz', tar_gz(entries))])
    out = ROOT / 'dist' / f'{app_id}_{version}_all.ipk'
    out.parent.mkdir(exist_ok=True)
    out.write_bytes(ipk)

    source, repo = args.source_url.rstrip('/'), args.repo_base.rstrip('/')
    icon = args.icon_uri or f'{repo}/icon160.png'
    manifest = {
        'id': app_id, 'version': version, 'type': info['type'], 'title': info['title'],
        'appDescription': info.get('appDescription', ''),
        'iconUri': icon, 'sourceUrl': source, 'rootRequired': True,
        # Relative to the manifest URL (both are release assets).
        'ipkUrl': out.name, 'ipkSize': len(ipk),
        'ipkHash': {'sha256': hashlib.sha256(ipk).hexdigest()},
    }
    man = ROOT / 'dist' / f'{app_id}.manifest.json'
    man.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')

    # Self-hosted repository: users add <repo-base>/repo in Homebrew Channel.
    rdir = ROOT / 'dist' / 'repo'
    rdir.mkdir(parents=True, exist_ok=True)   # files are overwritten, nothing is deleted
    shutil.copyfile(out, rdir / out.name)
    shutil.copyfile(ROOT / 'docs' / 'icon160.png', rdir / 'icon160.png')
    repo_manifest = dict(manifest, ipkUrl=f'{repo}/{out.name}')
    (rdir / f'{app_id}.manifest.json').write_text(
        json.dumps(repo_manifest, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    paragraphs = ''.join(f'<p>{html.escape(p.replace(chr(10), " "))}</p>' for p in DESCRIPTION.split('\n\n'))
    (rdir / 'full_description.html').write_text(paragraphs + '\n', encoding='utf-8')
    package = {
        'id': app_id, 'title': info['title'], 'shortDescription': SHORT_DESCRIPTION,
        'iconUri': icon, 'manifestUrl': f'{repo}/{app_id}.manifest.json', 'manifest': repo_manifest,
        'pool': 'main', 'category': CATEGORY, 'fullDescriptionUrl': f'{repo}/full_description.html',
    }
    page = {'paging': {'page': 1, 'count': 1, 'maxPage': 1, 'itemsTotal': 1,
                       'prevUrl': None, 'nextUrl': None},
            'packages': [package]}
    text = json.dumps(page, ensure_ascii=False, indent=2) + '\n'
    # "<repo-base>/repo" is the short URL users type in Homebrew Channel (an
    # extensionless copy, served as-is like other self-hosted repositories).
    for name in ('repo', 'apps.json'):
        (rdir / name).write_text(text, encoding='utf-8')
    print(out)
    print(man)
    print(rdir / 'repo')


if __name__ == '__main__':
    main()
