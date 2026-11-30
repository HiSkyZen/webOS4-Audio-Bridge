"""Run commands and copy files on the TV with the system OpenSSH client.

Public-key authentication only: your ssh-agent / ~/.ssh keys / ~/.ssh/config
are used as-is and password prompts are disabled. Host keys are checked
against your normal known_hosts (OpenSSH asks on first contact).

Environment: LG_TV_HOST (default 192.168.11.121), LG_TV_USER (root),
LG_TV_PORT (22), LG_TV_IDENTITY (optional private key file for ssh -i).

Usage: python scripts/tv.py exec 'uname -a'
       python scripts/tv.py put dist/lg-pcm-usb /tmp/lg-pcm-usb
       python scripts/tv.py get /tmp/bridge.log .local/bridge.log
"""
import os
import shlex
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HOST = os.environ.get('LG_TV_HOST', '192.168.11.121')
USER = os.environ.get('LG_TV_USER', 'root')
PORT = os.environ.get('LG_TV_PORT', '22')


def ssh_command(remote_cmd, host=HOST):
    cmd = ['ssh', '-p', str(PORT), '-o', 'PasswordAuthentication=no',
           '-o', 'KbdInteractiveAuthentication=no', '-o', 'ConnectTimeout=10']
    if os.environ.get('LG_TV_IDENTITY'):
        cmd += ['-i', os.environ['LG_TV_IDENTITY'], '-o', 'IdentitiesOnly=yes']
    return cmd + [f'{USER}@{host}', remote_cmd]


def run(remote_cmd, check=True, timeout=90, stdin=None, host=HOST):
    """Run a shell command on the TV. Returns (exit code, stdout+stderr text)."""
    # Never forward our stdin: luna-send on the TV reads stdin and silently
    # returns nothing when it is a closed pipe.
    p = subprocess.run(ssh_command(remote_cmd, host), input=stdin,
                       stdin=None if stdin is not None else subprocess.DEVNULL,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
    out = p.stdout.decode(errors='replace')
    if p.returncode == 255:
        raise SystemExit(f'SSH to {USER}@{host} failed (public key authentication only):\n{out}')
    if check and p.returncode:
        raise RuntimeError(f'TV command failed (rc={p.returncode}): {remote_cmd}\n{out}')
    return p.returncode, out


def put(local, remote, mode='0644', host=HOST):
    """Upload through the SSH channel (no scp/sftp server needed), atomically."""
    q = shlex.quote(remote)
    run(f'cat > {q}.tmp.$$ && chmod {mode} {q}.tmp.$$ && mv {q}.tmp.$$ {q}',
        stdin=Path(local).read_bytes(), host=host)


def read(remote, host=HOST):
    """Return a remote file's bytes."""
    p = subprocess.run(ssh_command(f'cat {shlex.quote(remote)}', host), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, timeout=90)
    if p.returncode:
        raise RuntimeError(p.stderr.decode(errors='replace'))
    return p.stdout


def get(remote, local, host=HOST):
    Path(local).write_bytes(read(remote, host))


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ('exec', 'put', 'get'):
        print(__doc__)
        return 2
    action, args = sys.argv[1], sys.argv[2:]
    if action == 'exec':
        rc, out = run(args[0], check=False)
        sys.stdout.write(out)
        return rc
    (put if action == 'put' else get)(args[0], args[1])
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
