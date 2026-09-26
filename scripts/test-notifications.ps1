param([switch]$SkipBuild, [string]$InstalledDir='')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(!$InstalledDir){
  $InstalledDir=(Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\Rime\Weasel').WeaselRoot
}
if(Get-Process WeaselDeployer -ErrorAction SilentlyContinue){
  throw 'Close appearance/input settings before running the isolated deployment test.'
}
$sandbox=Join-Path $root 'build\dev-mode\notification-tests'
$runtime=Join-Path $sandbox 'runtime'
$marker=Join-Path $sandbox '.notification-test-sandbox'
if((Test-Path -LiteralPath $sandbox) -and !(Test-Path -LiteralPath $marker)){
  throw "Refusing an unmarked directory: $sandbox"
}
function Check([bool]$ok,[string]$name){
  $script:checks+=@{name=$name;passed=$ok}
  if(!$ok){throw $name}
  Write-Host "PASS $name"
}
function Live-State {
  $config=Join-Path $env:APPDATA 'Rime\weasel.custom.yaml'
  [ordered]@{
    config=$(if(Test-Path -LiteralPath $config){(Get-FileHash -LiteralPath $config).Hash}else{''})
    server=(Get-FileHash -LiteralPath (Join-Path $InstalledDir 'WeaselServer.exe')).Hash
    deployer=(Get-FileHash -LiteralPath (Join-Path $InstalledDir 'WeaselDeployer.exe')).Hash
    processes=@(Get-Process WeaselServer -ErrorAction SilentlyContinue |
      ForEach-Object { "$($_.Id):$($_.StartTime.Ticks)" } | Sort-Object)
  } | ConvertTo-Json -Compress
}
$before=Live-State
$checks=@()
$oldUser=$env:WEASEL_TEST_USER_DIR
New-Item -ItemType Directory -Path $runtime -Force | Out-Null
Set-Content -LiteralPath $marker -Value 'Isolated notification regression tests' -Encoding UTF8
try {
  if(!$SkipBuild){
    foreach($target in 'WeaselServer','WeaselDeployer','TestNotifications'){
      & (Join-Path $PSScriptRoot 'build-local.ps1') -Arch x64 -Target $target -Rebuild
    }
  }
  & (Join-Path $root 'build\windows\x64\release\TestNotifications.exe')
  Check ($LASTEXITCODE -eq 0) 'Production tray queue and operation-result messages'
  Copy-Item -LiteralPath (Join-Path $root 'output\WeaselDeployer.exe') -Destination $runtime -Force
  Copy-Item -LiteralPath (Join-Path $root 'output\WeaselServer.exe') -Destination $runtime -Force
  Copy-Item -LiteralPath (Join-Path $InstalledDir 'rime.dll') -Destination $runtime -Force
  Copy-Item -LiteralPath (Join-Path $InstalledDir 'WinSparkle.dll') -Destination $runtime -Force
  $startup=Start-Process -FilePath (Join-Path $runtime 'WeaselServer.exe') -ArgumentList '/check-startup' -WindowStyle Hidden -PassThru
  Check ($startup.WaitForExit(30000) -and $startup.ExitCode -eq 0) 'Actual service executable creates its window without using the live pipe'
  $data=Join-Path $InstalledDir 'data'
  $items=@(Get-Item -LiteralPath $data)+@(Get-ChildItem -LiteralPath $data -Recurse -Force)
  if($items | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }){
    throw 'Refusing linked shared data.'
  }
  New-Item -ItemType Directory -Path (Join-Path $runtime 'data') -Force | Out-Null
  Get-ChildItem -LiteralPath $data | Copy-Item -Destination (Join-Path $runtime 'data') -Recurse -Force
  foreach($case in 'success','unchanged','failure'){
    $user=Join-Path $sandbox $(if($case -eq 'unchanged'){'success'}else{$case})
    New-Item -ItemType Directory -Path $user -Force | Out-Null
    if($case -eq 'failure'){
      Set-Content -LiteralPath (Join-Path $user 'default.custom.yaml') -Encoding UTF8 -Value @'
patch:
  schema_list:
    - schema: notification_test_missing_schema
'@
    }
    $env:WEASEL_TEST_USER_DIR=$user
    $process=Start-Process -FilePath (Join-Path $runtime 'WeaselDeployer.exe') -ArgumentList '/deploy' -WindowStyle Hidden -PassThru
    Check ($process.WaitForExit(180000)) "$case isolated deployment finishes"
    $notice=(Get-Content -LiteralPath (Join-Path $user 'operation-result.txt') -Raw).Trim()
    if($case -eq 'failure'){
      Check ($process.ExitCode -ne 0 -and $notice -eq '41006') 'Missing schema reports deployment failure, never applied'
    } else {
      Check ($process.ExitCode -eq 0 -and $notice -eq '41005') "$case deployment reports completion"
    }
  }
} finally {
  $env:WEASEL_TEST_USER_DIR=$oldUser
  $after=Live-State
  $checks+=@{name='Live configuration, binaries and service unchanged';passed=($before -eq $after)}
  @{checks=$checks;before=$before;after=$after;time=(Get-Date).ToString('o')} |
    ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $sandbox 'results.json') -Encoding UTF8
}
Check ($before -eq $after) 'Live configuration, binaries and service unchanged'
Write-Host "Report: $sandbox\results.json"
