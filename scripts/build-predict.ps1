$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
  & "$PSScriptRoot\prepare-nextchar.ps1"
  $env:BOOST_ROOT=Join-Path (Split-Path $root -Parent) 'boost-root-x64'
  & cmake -S librime -B librime/build -DBUILD_MERGED_PLUGINS=ON -DBUILD_TOOLS=ON
  if ($LASTEXITCODE) { throw 'CMake configuration failed' }
  & cmake --build librime/build --config Release --target install --parallel 6
  if ($LASTEXITCODE) { throw 'librime build failed' }
  $env:PATH="$root\librime\dist_x64\lib;$env:PATH"
  $env:PYTHONIOENCODING='utf-8'
  & python scripts/build-nextchar.py --source build/data/essay-cantonese.txt --output custom/predict-hk.db --builder librime/build/plugins/predict/bin/Release/build_predict.exe --opencc librime/bin/opencc.exe --config librime/share/opencc/s2hk.json --boosts custom/hk-ranking-boosts.tsv
  if ($LASTEXITCODE) { throw 'Prediction database generation failed' }
} finally { Pop-Location }
