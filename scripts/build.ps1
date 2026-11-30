param([string]$Zig = "$PSScriptRoot/../.tools/zig-windows-x86_64-0.13.0/zig.exe")
$ErrorActionPreference = 'Stop'
if (!$env:VSCMD_VER) {
    Import-Module 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\Microsoft.VisualStudio.DevShell.dll'
    Enter-VsDevShell 02896fe2 -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
}
$root = Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    New-Item -ItemType Directory -Force dist,build | Out-Null
    if (!(Test-Path -LiteralPath $Zig)) { throw 'Install Zig 0.13.0 or supply -Zig PATH. See README.md.' }
    # PIC avoids copy relocations for glibc data symbols in Zig's glibc stubs.
    & $Zig cc -target arm-linux-gnueabi.2.24 -mcpu=cortex_a9 -fPIC -pie -O2 -g `
        -std=c11 -Wall -Wextra -Werror -I include src/bridge.c src/pcm_ring.c src/audio_output.c src/tv_volume.c `
        -o dist/lg-pcm-usb -ldl -lpthread -lm
    if ($LASTEXITCODE -ne 0) { throw 'ARM build failed' }
    Get-FileHash dist/lg-pcm-usb -Algorithm SHA256
} finally { Pop-Location }
