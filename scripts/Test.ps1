param([string]$Zig)
$ErrorActionPreference='Stop'
$base=Split-Path $PSScriptRoot
$out=Join-Path $base 'artifacts\tests'
dotnet publish "$base\src\Dusk.Calendar" -c Debug -p:DuskTests=true -o "$out\Calendar" -p:RestoreLockedMode=true
if ($LASTEXITCODE) { throw 'Test build failed' }
$proc=Start-Process "$out\Calendar\Dusk.Calendar.exe" -ArgumentList '--test' -WindowStyle Hidden -WorkingDirectory $out -Wait -PassThru
if ($proc.ExitCode) {throw "Calendar tests failed. Check $out\report.txt"}
Get-Content "$out\report.txt"
$fixture=(Get-Content "$out\fixture-path.txt" -Raw).Trim()
if (!(Split-Path $fixture -Leaf).StartsWith('DuskTest') -or (Split-Path $fixture) -ne $env:TEMP) {throw 'Unexpected fixture directory'}
& "$PSScriptRoot\Widget.ps1" -Zig $Zig -Output "$fixture\WidgetTests.exe" -Preview
$proc=Start-Process "$fixture\WidgetTests.exe" -WindowStyle Hidden -WorkingDirectory $fixture -Wait -PassThru
if ($proc.ExitCode) { throw "Widget test failed ($($proc.ExitCode))" }
Copy-Item "$fixture\*.bmp" $out
Write-Output 'PASS preview / paging / docking / scaling / visibility / settings'
