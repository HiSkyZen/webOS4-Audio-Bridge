param([string]$Zig = "$PSScriptRoot/../.tools/zig-windows-x86_64-0.13.0/zig.exe")
$ErrorActionPreference = 'Stop'
if (!$env:VSCMD_VER) {
    Import-Module 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\Microsoft.VisualStudio.DevShell.dll'
    Enter-VsDevShell 02896fe2 -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
}
$root = Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    & "$PSScriptRoot/build.ps1" -Zig $Zig
    & $Zig cc -target arm-linux-gnueabi.2.24 -mcpu=cortex_a9 -fPIC -pie -O2 -g `
        -std=c11 -Wall -Wextra -Werror -I include tests/test_ring.c src/pcm_ring.c -o build/test-ring -lpthread
    if ($LASTEXITCODE -ne 0) { throw 'Ring test build failed' }
    & $Zig cc -target arm-linux-gnueabi.2.24 -mcpu=cortex_a9 -fPIC -shared -O2 -g `
        -std=c11 -Wall -Wextra -Werror tests/mock_capture.c -o build/libhal_audio_pcm.so.2 -lpthread
    if ($LASTEXITCODE -ne 0) { throw 'Mock library build failed' }
    # Controller tests need a POSIX sh with setsid (WSL or Linux): sh tests/test_controller.sh
    .tools/py/Scripts/python.exe -u tests/test_tv_mock.py
    if ($LASTEXITCODE -ne 0) { throw 'TV mock tests failed' }
} finally { Pop-Location }
