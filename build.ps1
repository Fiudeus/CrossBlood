[CmdletBinding()]
param([switch]$Setup, [switch]$Test, [switch]$Fast, [switch]$Speed)
$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath $PSScriptRoot
$priorCpu = $env:BLOOD_CPU
$priorPath = $env:PATH
try {
    $env:BLOOD_CPU = 'x86-64'
    $tools = Join-Path $PSScriptRoot 'out\tools'
    if ($Setup) {
        New-Item $tools -ItemType Directory -Force | Out-Null
        function Install-LocalArchive([string]$Name,[string]$Url,[string]$Expected) {
            $file = Join-Path $tools "$Name.zip"
            if (!(Test-Path -LiteralPath $file)) {
                & curl.exe -fLsS --retry 2 -o "$file.part" $Url
                if ($LASTEXITCODE) { throw "Download failed for $Name" }
                Move-Item -LiteralPath "$file.part" -Destination $file
            }
            if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $Expected) {
                throw "Checksum mismatch for $file"
            }
            & tar.exe -xf $file -C $tools
            if ($LASTEXITCODE) { throw "Extraction failed for $Name" }
        }
        Install-LocalArchive blood 'https://github.com/anomalyco/blood/releases/download/v0.0.26/blood-0.0.26-windows-x86_64.zip' '99ce754484151e748bb0a02d67c5e2889c25ba56f1b1a805a28bc4d96d3f3cbb'
        Install-LocalArchive llvm 'https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-x86_64.zip' '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797'
    }
    if (Test-Path -LiteralPath "$tools\bin\blood.exe") {
        $env:PATH = "$tools\bin;$tools\llvm-mingw-20261215-ucrt-x86_64\bin;$priorPath"
    }
    if ((blood --version) -notmatch '0\.0\.26\b') { throw 'Expected Blood 0.0.26' }
    if ((clang.exe -dumpmachine) -notmatch '^x86_64-.*(mingw|windows-gnu)') { throw 'Put LLVM-MinGW x64 on PATH' }
    function Invoke-Checked {
        param([string]$Tool, [string[]]$Arguments)
        & $Tool @Arguments
        if ($LASTEXITCODE) { throw "$Tool failed ($LASTEXITCODE)" }
    }
    function Build-Program([string]$Entry, [string]$Name, [string[]]$Extras) {
        $ir = "out/ir-$Name"
        Invoke-Checked blood @('build', $Entry, '--release','--offline','--target','x86_64-pc-windows-msvc','--emit','ir','-o',$ir)
        # Only compile files from this generation, even if prior builds emitted more shards.
        $shards = @(Get-Content "$ir/MANIFEST.txt" | ForEach-Object {
            if ($_ -match '^([0-9]+-[A-Za-z0-9_.-]+\.ll) ') { "$ir/$($Matches[1])" }
        })
        if (!$shards.Count) { throw 'No Blood IR shards' }
        $opt = if ($Fast) { '-O0' } elseif ($Speed) { '-O2' } else { '-Oz' }
        $flags = @('-march=x86-64',$opt,'-Wno-override-module','-static','-ffunction-sections','-fdata-sections','-Wl,--stack,8388608','-Wl,--gc-sections','-Wl,--no-insert-timestamp','-s')
        Invoke-Checked clang.exe ($flags + $shards + $Extras + @('-lbcrypt','-lws2_32','-lsynchronization','-o',"out/$Name.exe"))
    }
    New-Item out -ItemType Directory -Force | Out-Null
    Invoke-Checked blood @('load','.')
    Invoke-Checked blood @('check','--offline')
    if ($Test) {
        Invoke-Checked blood @('test','--offline','--engine','vm')
        Build-Program verify.main Verify @()
        'self' | & '.\out\Verify.exe'
        if ($LASTEXITCODE) { throw 'Native tests failed' }
    }
    Invoke-Checked windres.exe @('-I','desktop','desktop/CrossBlood.rc','-O','coff','-o','out/version.o')
    Invoke-Checked clang.exe @('-c','-std=c++17','-fno-rtti','-fno-exceptions','-Oz','-march=x86-64','desktop/media.cpp','-o','out/media.o')
    Build-Program crossblood.main CrossBlood @('-mwindows','desktop/host.c','out/media.o','out/version.o','-luser32','-lgdi32','-lshell32','-lcomctl32','-ldwmapi','-lshcore','-luxtheme','-lcomdlg32','-lole32','-lshlwapi','-lgdiplus','-ld3d11','-ld2d1','-luuid')
    Get-Item out/CrossBlood.exe | Select-Object FullName,Length
} finally {
    $env:BLOOD_CPU = $priorCpu
    $env:PATH = $priorPath
    Pop-Location
}
