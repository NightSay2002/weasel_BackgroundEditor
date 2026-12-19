# Stage only reviewed, repository-owned resources. Never read a live profile.
param([Parameter(Mandatory=$true)][string]$DataDir)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$data=(Resolve-Path -LiteralPath $DataDir).Path
if($data.StartsWith($env:APPDATA,[StringComparison]::OrdinalIgnoreCase)){throw 'Refusing to stage over a user profile'}
foreach($required in 'default.yaml','weasel.yaml','key_bindings.yaml','luna_quanpin.schema.yaml'){
  if(!(Test-Path -LiteralPath (Join-Path $data $required))){throw "Missing shared file $required"}
}
$defaults=Join-Path $root 'custom\defaults'
$utf8=New-Object Text.UTF8Encoding($false)
foreach($name in 'quick5.schema.yaml','quick5.dict.yaml','quick5.supplement.dict.yaml',
                 'cangjie5.base.dict.yaml','quick_default.yaml','quick_bindings.yaml',
                 'quick_style.yaml','quick5-night.png','quick_hk.tsv','lua\quick_more.lua','lua\quick_keys.lua'){
  $target=Join-Path $data $name
  New-Item -ItemType Directory -Force -Path (Split-Path $target -Parent) | Out-Null
  Copy-Item -LiteralPath (Join-Path $defaults $name) -Destination $target -Force
}
Copy-Item -LiteralPath (Join-Path $root 'custom\predict-hk.db') -Destination $data -Force
Copy-Item -LiteralPath (Join-Path $root 'custom\quick5.custom.yaml') -Destination (Join-Path $data 'quick5.custom.yaml') -Force
# Explicit user patches come last, including the empty files created by Configurator.
foreach($pair in @(@('default','quick_default'),@('weasel','quick_style'),@('key_bindings','quick_bindings'))){
  $file=Join-Path $data ($pair[0]+'.yaml')
  $source=[IO.File]::ReadAllText($file)
  $patch="`n__patch:`n  - "+$pair[1]+":/patch`n  - "+$pair[0]+".custom:/patch?`n"
  if($source.Replace("`r","").EndsWith($patch)){continue}
  if($source -match '(?m)^__patch:'){throw "Unexpected root patch in $file"}
  [IO.File]::WriteAllText($file,$source.TrimEnd()+$patch,$utf8)
}
