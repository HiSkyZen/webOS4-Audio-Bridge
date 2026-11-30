$ErrorActionPreference = 'Stop'
if (!$env:VSCMD_VER) {
    Import-Module 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\Microsoft.VisualStudio.DevShell.dll'
    Enter-VsDevShell 02896fe2 -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
}
$root = Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    New-Item -ItemType Directory -Force .tools,.local | Out-Null
    $zip = '.tools/zig.zip'
    $sha = 'd859994725ef9402381e557c60bb57497215682e355204d754ee3df75ee3c158'
    if (!(Test-Path '.tools/zig-windows-x86_64-0.13.0/zig.exe')) {
        if (!(Test-Path $zip)) {
            Invoke-WebRequest 'https://ziglang.org/download/0.13.0/zig-windows-x86_64-0.13.0.zip' -OutFile $zip
        }
        if ((Get-FileHash $zip -Algorithm SHA256).Hash.ToLowerInvariant() -ne $sha) { throw 'Zig SHA256 mismatch' }
        Expand-Archive $zip -DestinationPath .tools -Force
    }
    if (!(Test-Path '.tools/py/Scripts/python.exe')) {
        py -3.13 -m venv .tools/py
        if ($LASTEXITCODE -ne 0) { throw 'Python 3.13 required for packaging and deploy scripts' }
    }
    # SSH uses the system OpenSSH client (public-key only); no Python packages needed.
    if (!(Get-Command ssh -ErrorAction SilentlyContinue)) { Write-Warning 'OpenSSH client (ssh.exe) not found: install the Windows OpenSSH Client feature for deploy/tests.' }
} finally { Pop-Location }
