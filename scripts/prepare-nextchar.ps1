$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$plugin=Join-Path $root 'librime\plugins\predict'
$revision='920bd41ebf6f9bf6855d14fbe80212e54e749791'
$patch=Join-Path $root 'custom\librime-predict.patch'
if (!(Test-Path -LiteralPath $plugin)) {
  & git clone https://github.com/rime/librime-predict.git $plugin
  if ($LASTEXITCODE) { throw 'Plugin clone failed' }
  & git -C $plugin checkout --detach $revision
  if ($LASTEXITCODE) { throw 'Plugin revision unavailable' }
}
if ((& git -C $plugin rev-parse HEAD) -ne $revision) {
  throw 'Unexpected plugin revision; refusing to overwrite existing work.'
}
& git -C $plugin apply --reverse --check $patch 2>$null
if ($LASTEXITCODE -ne 0) {
  & git -C $plugin apply --check $patch
  if ($LASTEXITCODE) { throw 'Plugin patch conflicts; existing work preserved.' }
  & git -C $plugin apply $patch
  if ($LASTEXITCODE) { throw 'Plugin patch failed' }
}
$data=Join-Path $root 'build\data'
New-Item -ItemType Directory -Force $data | Out-Null
$source=Join-Path $data 'essay-cantonese.txt'
if (!(Test-Path -LiteralPath $source)) {
  Invoke-WebRequest 'https://raw.githubusercontent.com/rime/rime-cantonese/259f0e48bba840c3a2e0d117539e96937f3d89bc/essay-cantonese.txt' -OutFile $source
}
if ((Get-FileHash -LiteralPath $source).Hash -ne 'D08836175F598219F43C2F2F9E12E12711212DBEFE08D57B2EDDB7A9D9F22A5D') {
  throw 'Vocabulary hash mismatch; refusing an unpinned data source.'
}
Write-Host 'Pinned plugin and vocabulary are ready. See docs/BUILD.md for build commands.'
