param([string]$Archive)
$ErrorActionPreference='Stop'
if (!$Archive) {
    $Archive=Join-Path $PSScriptRoot 'ziglang.whl'
    $pkg=Invoke-RestMethod 'https://pypi.org/pypi/ziglang/0.14.1/json'
    $wheel=$pkg.urls | Where-Object filename -like '*win_amd64.whl'
    Invoke-WebRequest -Uri $wheel.url -OutFile $Archive
}
if ((Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash -ne 'E4F7E089A44D5CE34181853A90CDB8456E63C6640F5D44B844A117055326C375') {
    throw 'Unexpected Zig package checksum.'
}
tar.exe -xf $Archive -C $PSScriptRoot ziglang
if ($LASTEXITCODE) { throw 'Zig extraction failed' }
& "$PSScriptRoot\ziglang\zig.exe" version
