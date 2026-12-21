param([string]$Zig,[ValidateSet('Release','Debug')]$Configuration='Release')
$ErrorActionPreference='Stop'
$out=Join-Path $PSScriptRoot $(if ($Configuration -eq 'Release') {'release'} else {'artifacts\debug'})
$project=Join-Path $PSScriptRoot 'src\Dusk.Calendar'
New-Item -ItemType Directory -Force $out | Out-Null
dotnet restore $project --locked-mode
if ($LASTEXITCODE) { throw 'Restore failed' }
dotnet publish $project -c $Configuration --no-restore -o "$out\Calendar" -p:DebugType=None
if ($LASTEXITCODE) { throw 'Calendar build failed' }
& "$PSScriptRoot\scripts\Widget.ps1" -Zig $Zig -Output "$out\Dusk.exe" -DebugBuild:($Configuration -eq 'Debug')
Write-Output "$out\Dusk.exe"
