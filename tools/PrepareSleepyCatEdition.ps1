$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
  # Modify only the generated distribution, never user YAML or the Full Edition source.
  $yaml = Join-Path $root 'output/data/weasel.yaml'
  $text = [IO.File]::ReadAllText($yaml)
  $text = $text -replace '(?m)^  horizontal: false\s*$', '  horizontal: true'
  if ($text -match '(?m)^  animated_skin:') {
    $text = $text -replace '(?m)^  animated_skin:.*$', '  animated_skin: sleepy_cat'
  } else {
    $text = $text -replace '(?m)^style:\s*$', "style:`n  animated_skin: sleepy_cat"
  }
  [IO.File]::WriteAllText($yaml, $text, [Text.UTF8Encoding]::new($false))
  foreach ($required in @('default.yaml', 'essay.txt', 'luna_pinyin.schema.yaml', 'luna_pinyin.dict.yaml', 'opencc/TSCharacters.ocd2')) {
    if (!(Test-Path "output/data/$required")) { throw "Incomplete offline data: $required" }
  }

  # Keep complete upstream notice texts with their source paths. Sources include
  # the actual downloaded librime archives and Plum's downloaded dictionary repos.
  $notices = Join-Path $root 'output/notices'
  New-Item -ItemType Directory -Force $notices | Out-Null
  $sparkleSource = if (Test-Path 'winsparkle/.git') { 'winsparkle' } else { '.cache/winsparkle-notices' }
  $sources = @('librime', 'plum', $sparkleSource) + @(
    Get-ChildItem $root -Directory -Filter 'rime-*' | ForEach-Object { $_.Name }
  )
  foreach ($source in $sources) {
    $files = @(Get-ChildItem (Join-Path $root $source) -Recurse -File |
      Where-Object { $_.Name -match '^(LICENSE|COPYING|COPYRIGHT|NOTICE|AUTHORS)([.\-_].*)?$' })
    if (!$files.Count) { throw "Missing upstream notices: $source" }
    foreach ($file in $files) {
      $relative = $file.FullName.Substring($root.Length + 1)
      $destination = Join-Path $notices $relative
      New-Item -ItemType Directory -Force (Split-Path $destination) | Out-Null
      Copy-Item -LiteralPath $file.FullName -Destination $destination
    }
  }
  Copy-Item -LiteralPath "$env:BOOST_ROOT/LICENSE_1_0.txt" -Destination "$notices/BOOST-LICENSE_1_0.txt"
  Copy-Item -LiteralPath 'LICENSE.txt' -Destination "$notices/SakaIME-LICENSE.txt"
} finally {
  Pop-Location
}
