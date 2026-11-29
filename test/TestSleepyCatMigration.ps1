param([Parameter(Mandatory = $true)][string]$FullInstaller,
      [Parameter(Mandatory = $true)][string]$SleepyInstaller)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'Run installation tests only on disposable CI runners.' }
function Install([string]$Path) {
  $process = [Diagnostics.Process]::Start((Resolve-Path $Path).Path, '/S')
  if (!$process.WaitForExit(120000)) { $process.Kill(); throw 'Installation timed out' }
  if ($process.ExitCode -notin @(0, 3010)) { throw "Installation failed: $($process.ExitCode)" }
}
Install $FullInstaller
$user = Join-Path $env:APPDATA 'Rime'
New-Item -ItemType Directory -Force "$user/skins/migration-test" | Out-Null
$sentinels = @{
  "$user/default.custom.yaml" = "patch:`n  menu/page_size: 7"
  "$user/migration-test.userdb.txt" = 'user dictionary sentinel'
  "$user/skins/migration-test/keep.txt" = 'user skin sentinel'
}
foreach ($path in $sentinels.Keys) { [IO.File]::WriteAllText($path, $sentinels[$path]) }
$key = 'HKCU:\Software\Rime\SakaIME'
New-Item $key -Force | Out-Null
Set-ItemProperty $key AnimatedSkin 'tipsy_couple'
Install $SleepyInstaller
foreach ($path in $sentinels.Keys) {
  if ([IO.File]::ReadAllText($path) -ne $sentinels[$path]) { throw "User data changed: $path" }
}
if ((Get-ItemPropertyValue $key AnimatedSkin) -ne 'tipsy_couple') { throw 'Installer rewrote user preference' }
$installed = (Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\Rime\Weasel').WeaselRoot
if (!(Test-Path "$installed/skins/sleepy_cat/animations/registered/stretch_03.png")) { throw 'Cat animation missing after migration' }
if (Test-Path "$installed/skins/tipsy_couple/characters/couple_idle.png") { throw 'Bundled Tipsy assets survived migration' }
if (!(Test-Path "$user/build/luna_pinyin.table.bin")) { throw 'Bundled dictionary was not deployed offline' }
Write-Output 'Full-to-Sleepy migration preserved user configuration, dictionaries, skins and preference.'
