$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$dev='C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat'
$scratch=Join-Path $root 'build\nextchar-test'
New-Item -ItemType Directory -Force $scratch | Out-Null
Copy-Item "$root\test\nextchar\*.yaml" $scratch
Copy-Item "$env:APPDATA\Rime\quick5.schema.yaml","$env:APPDATA\Rime\quick5.dict.yaml","$env:APPDATA\Rime\default.custom.yaml" $scratch
Copy-Item "$root\custom\quick5.custom.yaml" $scratch
Copy-Item "$root\custom\predict-hk.db" $scratch
Copy-Item "$root\librime\dist_x64\lib\rime.dll" $scratch
Push-Location $scratch
try {
  $command='"{0}" -arch=x64 -host_arch=x64 && cl /nologo /utf-8 /EHsc /std:c++17 /MT /I"{1}\librime\src" "{1}\test\nextchar\test.cpp" /Fe:test.exe /link /LIBPATH:"{1}\librime\dist_x64\lib" rime.lib' -f $dev,$root
  & cmd.exe /d /c $command
  if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed' }
  & .\test.exe 'C:\Program Files\Rime\weasel-0.17.4\data' $scratch
  if ($LASTEXITCODE -ne 0) { throw 'Prediction test failed' }
} finally { Pop-Location }
