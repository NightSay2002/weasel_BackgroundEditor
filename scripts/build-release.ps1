param(
  [ValidatePattern('^\d+\.\d+\.\d+(-[a-z0-9.]+)?$')][string]$Version='0.2.0',
  [string]$SharedDataDir='',
  [string]$NsisPath=''
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(!$SharedDataDir){$SharedDataDir=Join-Path $root 'output\data'}
if(!$NsisPath){$NsisPath=Join-Path $root 'deps\nsis-3.12\makensis.exe'}
$source=(Resolve-Path -LiteralPath $SharedDataDir).Path
if($source.StartsWith($env:APPDATA,[StringComparison]::OrdinalIgnoreCase)){throw 'Never package live AppData'}
foreach($name in 'default.yaml','weasel.yaml','luna_pinyin.schema.yaml','luna_pinyin.dict.yaml','luna_quanpin.schema.yaml','key_bindings.yaml','essay.txt'){
  if(!(Test-Path -LiteralPath (Join-Path $source $name))){throw "Shared data missing $name. Prepare upstream data first."}
}
# The minimal upstream build lacks Lua and the predictor. Match the tested x64 engine.
$engine=Join-Path $root 'output\rime.dll'
if((Get-FileHash -LiteralPath $engine).Hash -ne '2D8F1BC3737635A11D9FB1BFCA4DC9E70533633930A8A0142A81CA879C39C45B'){
  throw 'Expected librime 1.13.1 Windows MSVC x64 with Lua and predict. See docs/BUILD.md.'
}
$stage=Join-Path $root ("build\release-stage-"+$Version+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
$dist=Join-Path $root 'dist'
New-Item -ItemType Directory -Path $stage,$dist -Force | Out-Null
foreach($name in 'WeaselServer.exe','WeaselDeployer.exe','WeaselSetup.exe','weasel.dll','weaselx64.dll','rime.dll','WinSparkle.dll'){
  Copy-Item -LiteralPath (Join-Path $root "output\$name") -Destination $stage
}
Copy-Item -LiteralPath (Join-Path $root 'LICENSE.txt'),(Join-Path $root 'README.md') -Destination $stage
Copy-Item -LiteralPath (Join-Path $root 'custom\ATTRIBUTION.md') -Destination $stage
Copy-Item -LiteralPath (Join-Path $root 'custom\licenses') -Destination $stage -Recurse
Copy-Item -LiteralPath (Join-Path $root 'installer\install.ps1') -Destination $stage
Copy-Item -LiteralPath (Join-Path $root 'WeaselSetup\WeaselLanguageProfile.ps1') -Destination $stage
New-Item -ItemType Directory -Path (Join-Path $stage 'redist') | Out-Null
foreach($arch in 'x64','x86'){
  $redist=Join-Path $root "deps\vcredist\vc_redist.$arch.exe"
  $signature=Get-AuthenticodeSignature -FilePath $redist
  if($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notlike '*Microsoft Corporation*'){throw "Microsoft runtime signature invalid: $arch"}
  Copy-Item -LiteralPath $redist -Destination (Join-Path $stage 'redist')
}
Copy-Item -LiteralPath (Join-Path $root 'installer\REDISTRIBUTABLES.md') -Destination (Join-Path $stage 'licenses')
$data=Join-Path $stage 'data'
New-Item -ItemType Directory -Path $data | Out-Null
foreach($file in Get-ChildItem -LiteralPath $source -File){
  if($file.Name -match '^[a-z0-9_]+(\.schema|\.dict)?\.yaml$|^essay\.txt$'){
    Copy-Item -LiteralPath $file.FullName -Destination $data
  }
}
foreach($name in 'opencc','preview'){
  $folder=Join-Path $source $name
  if(Test-Path -LiteralPath $folder){Copy-Item -LiteralPath $folder -Destination $data -Recurse}
}
# Always use this release's base style, not a previous package's copy.
Copy-Item -LiteralPath (Join-Path $root 'output\data\weasel.yaml') -Destination $data -Force
& (Join-Path $root 'scripts\stage-quick5.ps1') -DataDir $data
$sha=(& git -C $root rev-parse HEAD).Trim()
$utf8=New-Object Text.UTF8Encoding($false)
$metadata=[ordered]@{version=$Version;sourceCommit=$sha;sourceUrl="https://github.com/NightSay2002/weasel_BackgroundEditor/tree/$sha";architecture='x64';license='GPL-3.0';personalDataIncluded=$false}
[IO.File]::WriteAllText((Join-Path $stage 'release.json'),($metadata|ConvertTo-Json),$utf8)
$manifest=@(Get-ChildItem -LiteralPath $stage -Recurse -File | Sort-Object FullName | ForEach-Object {
  [ordered]@{Path=$_.FullName.Substring($stage.Length+1);SHA256=(Get-FileHash -LiteralPath $_.FullName).Hash}
})
[IO.File]::WriteAllText((Join-Path $stage 'SHA256SUMS.json'),($manifest|ConvertTo-Json),$utf8)
$exe=Join-Path $dist "Weasel-BackgroundEditor-$Version-Setup.exe"
& $NsisPath /V2 "/DPACKAGE_DIR=$stage" "/DRELEASE_VERSION=$Version" "/DOUTPUT_EXE=$exe" (Join-Path $root 'installer\setup.nsi')
if($LASTEXITCODE){throw 'Installer compilation failed'}
$hash=(Get-FileHash -LiteralPath $exe).Hash.ToLowerInvariant()
[IO.File]::WriteAllText((Join-Path $dist 'SHA256SUMS.txt'),"$hash  $([IO.Path]::GetFileName($exe))`n",$utf8)
$record=[ordered]@{version=$Version;stage=$stage;installer=$exe;sha256=$hash;sourceCommit=$sha}
[IO.File]::WriteAllText((Join-Path $root 'build\release-state.json'),($record|ConvertTo-Json),$utf8)
$record|ConvertTo-Json
