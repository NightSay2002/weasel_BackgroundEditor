param(
  [ValidateSet('x64','x86')][string]$Arch='x64',
  [string]$Target='',
  [string]$BoostRoot='',
  [string]$XmakePath='',
  [string]$DeveloperCommand='',
  [switch]$Rebuild
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$boost=$BoostRoot
if(!$boost){$boost=$env:BOOST_ROOT}
if(!$boost){$boost=Join-Path (Split-Path $root -Parent) "vcpkg\installed\$Arch-windows-static"}
$dev=$DeveloperCommand
if(!$dev){
  $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
  $vs=& $vswhere -latest -version '[17.0,18.0)' -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  if(!$vs){throw 'Visual Studio C++ tools not found. Install VS 2022 with ATL/MFC.'}
  $dev=Join-Path $vs 'Common7\Tools\VsDevCmd.bat'
}
$xmake=$XmakePath
if(!$xmake){$xmake=(Get-Command xmake -ErrorAction SilentlyContinue).Source}
if(!$xmake){$xmake=Join-Path $env:LOCALAPPDATA 'Programs\xmake-2.9.9\xmake\xmake.exe'}
if (!(Test-Path $xmake)) { throw "xmake not found: $xmake" }
Push-Location $root
try {
  $rebuildFlag=if($Rebuild){'-r'}else{''}
  $command = '"{0}" -arch={1} -host_arch=x64 && set "BOOST_ROOT={2}" && set "WEASEL_ROOT={3}" && set "VERSION_MAJOR=0" && set "VERSION_MINOR=18" && set "VERSION_PATCH=0" && set "WEASEL_VERSION=0.18.0" && set "WEASEL_BUILD=1" && set "FILE_VERSION=0.18.0.1" && set "PRODUCT_VERSION=0.18.0.1-custom" && "{4}" f --vs=2022 -a {1} -m release && "{4}" build {5} {6}' -f $dev,$Arch,$boost,$root,$xmake,$rebuildFlag,$Target
  & cmd.exe /d /c $command
  if ($LASTEXITCODE -ne 0) { throw "Build failed: $LASTEXITCODE" }
} finally { Pop-Location }
