param([ValidateSet('full', 'sleepy-cat')][string]$Edition = 'sleepy-cat')
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'Use a disposable CI runner for registry tests.' }
$temporary = Join-Path ([IO.Path]::GetTempPath()) ('sakaime-edition-' + [guid]::NewGuid())
New-Item -ItemType Directory $temporary | Out-Null
$arguments = @('/nologo', '/EHsc', '/std:c++17', '/W4', '/Iinclude', "/I$env:BOOST_ROOT",
  'test/TestSleepyCatEdition.cpp', "/Fe:$temporary/policy.exe", "/Fo:$temporary/policy.obj", 'user32.lib', 'advapi32.lib')
if ($Edition -eq 'sleepy-cat') { $arguments += '/DSAKAIME_SLEEPY_CAT_EDITION' }
& cl.exe @arguments
if ($LASTEXITCODE -ne 0) { throw 'Edition policy test compilation failed' }
$key = 'HKCU:\Software\Rime\SakaIME'
$saved = Get-ItemPropertyValue $key AnimatedSkin -ErrorAction SilentlyContinue
try {
  & "$temporary/policy.exe"
  if ($LASTEXITCODE -ne 0) { throw 'Edition defaults/preferences/menus failed' }
} finally {
  if ($null -ne $saved) { Set-ItemProperty $key AnimatedSkin $saved }
  else { Remove-ItemProperty $key AnimatedSkin -ErrorAction SilentlyContinue }
}
if ($Edition -eq 'full') { return }
$installer = (Get-Item 'output/archives/SakaIME-SleepyCat-Setup.exe').FullName
& output/7z.exe x $installer "-o$temporary/payload" -y | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'Installer extraction failed' }
$files = @(Get-ChildItem "$temporary/payload" -Recurse -File)
foreach ($name in @('WeaselServer.exe', 'WeaselSetup.exe', 'WeaselDeployer.exe', 'weasel.dll',
  'weaselx64.dll', 'rime.dll', 'WinSparkle.dll', 'default.yaml', 'essay.txt',
  'luna_pinyin.schema.yaml', 'luna_pinyin.dict.yaml', 'TSCharacters.ocd2',
  'LICENSE.txt', 'COPYING-curl.txt', '7-zip-license.txt', 'BOOST-LICENSE_1_0.txt')) {
  if (!($files | Where-Object Name -eq $name)) { throw "Missing standalone payload: $name" }
}
if ($files.FullName -match 'tipsy_couple|sakaban|effects') { throw 'Unexpected skin assets' }
$pngs = @($files | Where-Object Extension -eq '.png')
if ($pngs.Count -ne 8) { throw "Expected eight production cat PNGs, got $($pngs.Count)" }
foreach ($png in $pngs) {
  $relative = $png.FullName.Substring($png.FullName.IndexOf('skins\'))
  if ((Get-FileHash $png.FullName).Hash -ne (Get-FileHash $relative).Hash) {
    throw "Packaged artwork differs: $relative"
  }
}
$yaml = ($files | Where-Object Name -eq 'weasel.yaml' | Select-Object -First 1).FullName
$text = [IO.File]::ReadAllText($yaml)
if ($text -notmatch '(?m)^  animated_skin: sleepy_cat\s*$' -or
    $text -notmatch '(?m)^  horizontal: true\s*$') { throw 'Fresh-install defaults are not active' }
Write-Output 'Standalone payload, artwork, defaults, preferences and menus passed.'
