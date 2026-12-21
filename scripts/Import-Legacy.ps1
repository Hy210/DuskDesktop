param([Parameter(Mandatory)][string]$LegacyRoot)
$ErrorActionPreference='Stop'
$source=(Resolve-Path -LiteralPath $LegacyRoot).Path
$root=Join-Path $env:LOCALAPPDATA 'Dusk'
if (!(Test-Path -LiteralPath "$source\DuskPanel.exe")) { throw 'Select the Dusk 0.5 application folder.' }
function Copy-DuskState([string]$File,[string]$Folder) {
    if (!(Test-Path -LiteralPath $File -PathType Leaf)) {return}
    $target=Join-Path $root $Folder
    New-Item -ItemType Directory -Force $target | Out-Null
    $dest=Join-Path $target (Split-Path -Leaf $File)
    if (Test-Path -LiteralPath $dest) {
        Write-Output "Preserved existing $Folder file"
        return
    }
    [IO.File]::Copy($File,$dest,$false)
    if ((Get-FileHash -LiteralPath $File).Hash -ne (Get-FileHash -LiteralPath $dest).Hash) {throw "Verification failed for $Folder"}
    Write-Output "Verified $Folder file"
}
Copy-DuskState "$source\settings.ini" Settings
Copy-DuskState "$source\local04.json" Calendar
foreach ($file in Get-ChildItem -LiteralPath $source -File) {
    if ($file.Name -match '^\d{8}\.txt$') {Copy-DuskState $file.FullName Calendar}
    if ($file.Name -match '^\d{6}\.dusk(cloud|dots|pc|local)$') {Copy-DuskState $file.FullName Cache}
}
if (!(Test-Path "$root\Auth\token.bin") -and !(Test-Path "$root\Auth\client.bin")) {
    foreach ($name in 'client.bin','token.bin') {Copy-DuskState "$root\Calendar04\$name" Auth}
}
if (Test-Path "$root\Auth\token.bin") { Copy-DuskState "$source\cloud.enabled" Cache }
