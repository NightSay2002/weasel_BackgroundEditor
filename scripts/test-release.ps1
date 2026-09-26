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
  $files=@(Get-ChildItem -LiteralPath $state.stage -Recurse -File)
  Check (!($files | Where-Object { $_.Name -match '\.custom\.yaml$|\.userdb|\.pdb$' -or $_.FullName -match '[\\/](backgrounds|appearance-presets)[\\/]' })) 'Package excludes personal config, artwork and debug symbols'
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
  foreach($name in 'weasel.yaml','default.yaml','luna_pinyin.schema.yaml','luna_pinyin.table.bin'){
    $file=Join-Path $user "build\$name"
    Check ((Test-Path -LiteralPath $file) -and (Get-Item -LiteralPath $file).Length -gt 0) "Clean deployment creates $name"
  }
  $after=@(Get-Process WeaselServer -ErrorAction SilentlyContinue | ForEach-Object { "$($_.Id):$($_.StartTime.Ticks)" }) -join ','
  Check ($after -eq $before) 'Live input service unchanged'
  if($configHash){Check ((Get-FileHash -LiteralPath $config).Hash -eq $configHash) 'Live user configuration unchanged'}
  Check ((Get-FileHash -LiteralPath $state.installer).Hash -eq $state.sha256) 'Final installer SHA-256 matches'
} finally {
  @{checks=$checks;time=(Get-Date).ToString('o');scratch=$scratch;sourceCommit=$state.sourceCommit} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $root 'build\release-test-results.json') -Encoding UTF8
}
