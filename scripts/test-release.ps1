param([string]$StatePath='')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(!$StatePath){$StatePath=Join-Path $root 'build\release-state.json'}
$state=Get-Content -LiteralPath $StatePath -Raw | ConvertFrom-Json
$nativePS=Join-Path $env:WINDIR 'System32\WindowsPowerShell\v1.0\powershell.exe'
$before=@(Get-Process WeaselServer -ErrorAction SilentlyContinue | ForEach-Object { "$($_.Id):$($_.StartTime.Ticks)" }) -join ','
$config=Join-Path $env:APPDATA 'Rime\weasel.custom.yaml'
$configHash=if(Test-Path -LiteralPath $config){(Get-FileHash -LiteralPath $config).Hash}else{''}
$scratch=Join-Path $root ('build\release-test-'+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $scratch | Out-Null
$checks=@()
function Check([bool]$ok,[string]$name){$script:checks+=@{name=$name;passed=$ok};if(!$ok){throw $name};Write-Host "PASS $name"}
try {
  foreach($script in Get-ChildItem -LiteralPath (Join-Path $root 'installer') -Filter '*.ps1'){
    $errors=$null;$tokens=$null
    [Management.Automation.Language.Parser]::ParseFile($script.FullName,[ref]$tokens,[ref]$errors)|Out-Null
    Check ($errors.Count -eq 0) "PowerShell syntax: $($script.Name)"
  }
  & $nativePS -NoProfile -ExecutionPolicy RemoteSigned -File (Join-Path $state.stage 'install.ps1') -Mode Validate
  Check ($LASTEXITCODE -eq 0) 'Installer validates its complete manifest without elevation'
  $verify=Start-Process -FilePath $state.installer -ArgumentList '/VERIFYONLY' -WindowStyle Hidden -PassThru
  Check ($verify.WaitForExit(120000)) 'Packed EXE verification finishes'
  if($verify.ExitCode -ne 0){Get-Content -LiteralPath (Join-Path $env:TEMP 'Weasel-BackgroundEditor-package-check.log') -ErrorAction SilentlyContinue | Write-Host}
  Check ($verify.ExitCode -eq 0) 'Packed EXE extracts and validates without installing'
  $profileScript=Join-Path $state.stage 'WeaselLanguageProfile.ps1'
  Check ((Get-FileHash $profileScript).Hash -eq (Get-FileHash (Join-Path $root 'WeaselSetup\WeaselLanguageProfile.ps1')).Hash) 'Setup language profile helper matches source'
  $files=@(Get-ChildItem -LiteralPath $state.stage -Recurse -File)
  Check (!($files | Where-Object { $_.FullName -ne (Join-Path $state.stage 'data\quick5.custom.yaml') } | Where-Object { $_.Name -match '\.custom\.yaml$|\.userdb|\.pdb$' -or $_.FullName -match '[\\/](backgrounds|appearance-presets)[\\/]' })) 'Package excludes personal config, private artwork and debug symbols'
  $runtime=Join-Path $scratch 'runtime';$user=Join-Path $scratch 'user'
  New-Item -ItemType Directory -Path $runtime,$user | Out-Null
  Get-ChildItem -LiteralPath $state.stage | Copy-Item -Destination $runtime -Recurse
  $oldUser=$env:WEASEL_TEST_USER_DIR
  try {
    $env:WEASEL_TEST_USER_DIR=$user
    $startup=Start-Process -FilePath (Join-Path $runtime 'WeaselServer.exe') -ArgumentList '/check-startup' -WindowStyle Hidden -PassThru
    Check ($startup.WaitForExit(30000)) 'Packaged input service startup check finishes'
    Check ($startup.ExitCode -eq 0) 'Packaged input service creates its window without using the live pipe'
    $deploy=Start-Process -FilePath (Join-Path $runtime 'WeaselDeployer.exe') -ArgumentList '/deploy' -WindowStyle Hidden -PassThru
    Check ($deploy.WaitForExit(300000)) 'Clean isolated initial deployment finishes'
    Check ($deploy.ExitCode -eq 0) 'Clean isolated deployer returns success'
  } finally {$env:WEASEL_TEST_USER_DIR=$oldUser}
  foreach($name in 'weasel.yaml','default.yaml','luna_pinyin.schema.yaml','luna_pinyin.table.bin','quick5.schema.yaml','quick5.table.bin','quick5.prism.bin'){
    $file=Join-Path $user "build\$name"
    Check ((Test-Path -LiteralPath $file) -and (Get-Item -LiteralPath $file).Length -gt 0) "Clean deployment creates $name"
  }
  $default=Get-Content -Raw -Encoding UTF8 (Join-Path $user 'build\default.yaml')
  $quick=Get-Content -Raw -Encoding UTF8 (Join-Path $user 'build\quick5.schema.yaml')
  $style=Get-Content -Raw -Encoding UTF8 (Join-Path $user 'build\weasel.yaml')
  Check ($default -match 'schema_list:\s*- schema: quick5\b') 'Quick5 is first on a clean profile'
  Check ($default -match 'Caps_Lock: noop' -and $default -match 'Shift_L: commit_code' -and $default -match 'Shift_R: commit_code') 'Caps Lock and Shift defaults'
  Check ($quick -notmatch 'Control\+v"' -and $quick -match 'accept: Return, send: space') 'Paste and Enter shortcuts'
  Check ($quick -match 'page_size: 9' -and $quick -match 'max_candidates: 0' -and $quick -match 'quick_keys' -and $quick -match 'quick_more') 'Nine-item pages and prediction extensions'
  Check ($style -match 'color_scheme: custom_appearance' -and $style -match 'background_image: .*quick5-night[.]png') 'Default appearance loaded'
  foreach($asset in 'predict-hk.db','quick_hk.tsv','quick5-night.png','lua\quick_more.lua','lua\quick_keys.lua'){
    Check (Test-Path -LiteralPath (Join-Path $runtime "data\$asset")) "Packaged Quick5 resource $asset"
  }
  $after=@(Get-Process WeaselServer -ErrorAction SilentlyContinue | ForEach-Object { "$($_.Id):$($_.StartTime.Ticks)" }) -join ','
  Check ($after -eq $before) 'Live input service unchanged'
  if($configHash){Check ((Get-FileHash -LiteralPath $config).Hash -eq $configHash) 'Live user configuration unchanged'}
  Check ((Get-FileHash -LiteralPath $state.installer).Hash -eq $state.sha256) 'Final installer SHA-256 matches'
} finally {
  @{checks=$checks;time=(Get-Date).ToString('o');scratch=$scratch;sourceCommit=$state.sourceCommit} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $root 'build\release-test-results.json') -Encoding UTF8
}
