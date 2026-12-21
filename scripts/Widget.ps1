param([string]$Zig,[string]$Output,[switch]$Preview,[switch]$DebugBuild)
$ErrorActionPreference='Stop'
$base=Split-Path $PSScriptRoot
if (!$Zig) {
    $Zig=Join-Path $base 'tools\ziglang\zig.exe'
    if (!(Test-Path $Zig)) { $Zig=(Get-Command zig -ErrorAction Stop).Source }
}
$flags=@('-target','x86_64-windows-gnu','-lgdi32','-lcrypt32','-lpdh','-lshell32','-luser32','-municode','-Wl,--subsystem,windows')
if ($Preview) { $flags+=@('-DPREVIEW',"-I$base\tests\Widget") }
if ($DebugBuild) { $flags+='-O0' } else { $flags+=@('-Os','-s') }
& $Zig cc "$base\src\Dusk.Widget\Widget.c" "$base\src\Dusk.Widget\Monitoring\Metrics.c" -o $Output @flags
if ($LASTEXITCODE) { throw 'Native build failed' }
