$ErrorActionPreference = 'Stop'
if (!(Get-Command cl.exe -ErrorAction SilentlyContinue)) {
  throw 'MSVC cl.exe is required; run in a Visual Studio developer shell.'
}
$temporary = Join-Path ([IO.Path]::GetTempPath()) ('sakaime-eye-test-' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $temporary | Out-Null
$source = Join-Path $PSScriptRoot 'TestTipsyEyeAnimation.cpp'
$executable = Join-Path $temporary 'eye-test.exe'
$object = Join-Path $temporary 'eye-test.obj'
& cl.exe /nologo /EHsc /std:c++17 /W4 $source "/Fe:$executable" "/Fo:$object"
if ($LASTEXITCODE -ne 0) { throw 'Eye animation test compilation failed' }
& $executable
if ($LASTEXITCODE -ne 0) { throw 'Eye animation controller test failed' }
