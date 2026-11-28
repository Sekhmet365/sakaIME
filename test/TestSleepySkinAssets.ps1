param(
  [string]$PackagePath = (Join-Path $PSScriptRoot '..\skins\sleepy_cat'),
  [switch]$Decode,
  [switch]$Animation
)
$ErrorActionPreference = 'Stop'
if ($Decode) { Add-Type -AssemblyName PresentationCore }
$expected = @{
  'characters/cat_idle.png' = @(720, 240)
  'panel/panel_left.png' = @(171, 164)
  'panel/panel_center.png' = @(897, 164)
  'panel/panel_right.png' = @(160, 164)
  'panel/candidate_highlight.png' = @(303, 124)
}
$entries = @(Get-Content -LiteralPath (Join-Path $PackagePath 'SHA256SUMS.static.txt'))
if ($Animation) {
  foreach ($name in @('stretch_01.png', 'stretch_02.png', 'stretch_03.png')) {
    $expected["animations/registered/$name"] = @(720, 240)
  }
  foreach ($entry in (Get-Content -LiteralPath (Join-Path $PackagePath 'animations/registered/SHA256SUMS.txt'))) {
    if ($entry -notmatch '^([a-f0-9]{64})  (stretch_0[123]\.png)$') { throw 'Invalid registered frame manifest' }
    $entries += $Matches[1] + '  animations/registered/' + $Matches[2]
  }
}
if ($entries.Count -ne $expected.Count) { throw 'Unexpected hash manifest size' }
$seen = @{}
foreach ($entry in $entries) {
  if ($entry -notmatch '^([a-f0-9]{64})  (.+)$') { throw 'Invalid hash manifest entry' }
  $hash = $Matches[1]
  $relative = $Matches[2]
  if ($seen.ContainsKey($relative)) { throw "Duplicate asset hash: $relative" }
  $seen[$relative] = $true
  if (!$expected.ContainsKey($relative)) { throw "Unexpected asset: $relative" }
  $path = Join-Path $PackagePath $relative
  if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $hash) {
    throw "Artwork hash mismatch: $relative"
  }
  $bytes = [IO.File]::ReadAllBytes($path)
  if ($bytes.Length -lt 33 -or
      ([BitConverter]::ToString($bytes, 0, 8)) -ne '89-50-4E-47-0D-0A-1A-0A') {
    throw "Invalid PNG signature: $relative"
  }
  $width = [uint32]$bytes[16] * 16777216 + [uint32]$bytes[17] * 65536 +
           [uint32]$bytes[18] * 256 + [uint32]$bytes[19]
  $height = [uint32]$bytes[20] * 16777216 + [uint32]$bytes[21] * 65536 +
            [uint32]$bytes[22] * 256 + [uint32]$bytes[23]
  $dimensions = $expected[$relative]
  if ($width -ne $dimensions[0] -or $height -ne $dimensions[1] -or
      $bytes[24] -ne 8 -or $bytes[25] -ne 6 -or $bytes[28] -ne 0) {
    throw "PNG canvas or format mismatch: $relative"
  }
  if ($Decode) {
    $stream = [IO.File]::OpenRead($path)
    try {
      $decoder = [Windows.Media.Imaging.BitmapDecoder]::Create(
        $stream, [Windows.Media.Imaging.BitmapCreateOptions]::PreservePixelFormat,
        [Windows.Media.Imaging.BitmapCacheOption]::OnLoad)
      $converted = New-Object Windows.Media.Imaging.FormatConvertedBitmap(
        $decoder.Frames[0], [Windows.Media.PixelFormats]::Pbgra32, $null, 0)
      $pixels = New-Object byte[] ($width * $height * 4)
      $converted.CopyPixels($pixels, [int]($width * 4), 0)
      $hasTransparent = $false
      $hasVisible = $false
      for ($i = 0; $i -lt $pixels.Length; $i += 4) {
        $alpha = $pixels[$i + 3]
        if ($alpha -eq 0) { $hasTransparent = $true }
        if ($alpha -gt 0) { $hasVisible = $true }
        if ($pixels[$i] -gt $alpha -or $pixels[$i + 1] -gt $alpha -or
            $pixels[$i + 2] -gt $alpha) { throw "Invalid premultiplication: $relative" }
      }
      if (!$hasVisible -or (!$hasTransparent -and !$relative.StartsWith('animations/'))) {
        throw "Missing transparency/content: $relative"
      }
    } finally {
      $stream.Dispose()
    }
  }
  Write-Output "PASS: $relative - SHA-256 and RGBA8 canvas"
}
