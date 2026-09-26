$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$dev='C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat'
foreach ($arch in @('x64','x86')) {
  $scratch=Join-Path $root "build\toolchain-test\$arch"
  New-Item -ItemType Directory -Force $scratch | Out-Null
  Push-Location $scratch
  try {
    $command='"{0}" -arch={1} -host_arch=x64 && cl /nologo /EHsc /MT /DUNICODE /D_UNICODE "{2}\test\toolchain\atl-mfc.cpp" /Fe:atl-mfc.exe /link /SUBSYSTEM:CONSOLE && atl-mfc.exe' -f $dev,$arch,$root
    & cmd.exe /d /c $command
    if ($LASTEXITCODE -ne 0) { throw "$arch ATL/MFC smoke test failed: $LASTEXITCODE" }
  } finally { Pop-Location }
}
