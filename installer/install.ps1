param(
  [ValidateSet('Validate','Install','Admin','Uninstall','Remove')][string]$Mode='Install',
  [string]$ExpectedSid='',
  [ValidateSet('hant','hans','hongkong','macau','singapore')][string]$Profile='hant'
)
$ErrorActionPreference='Stop'
# Do not inherit PowerShell 7/user modules into the Windows PowerShell installer.
$env:PSModulePath="$env:WINDIR\System32\WindowsPowerShell\v1.0\Modules"
Import-Module "$env:PSModulePath\Microsoft.PowerShell.Utility\Microsoft.PowerShell.Utility.psd1" -Force
$package=$PSScriptRoot
$reg='HKLM:\SOFTWARE\WOW6432Node\Rime\Weasel'
$runKey='HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run'
$uninstallKey='HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Weasel'
$id=[Security.Principal.WindowsIdentity]::GetCurrent()
$admin=(New-Object Security.Principal.WindowsPrincipal($id)).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
$logDir=Join-Path $env:LOCALAPPDATA 'WeaselBackgroundEditor'
$oldRoot=''
$stopped=$false
$installed=$false

function FullPath([string]$value) { [IO.Path]::GetFullPath($value).TrimEnd('\') }
function Assert-NoLinks([string]$path) {
  $path=FullPath $path
  while($path){
    $item=Get-Item -LiteralPath $path -ErrorAction SilentlyContinue
    if($item.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Refusing reparse point: $($item.FullName)"}
    $path=Split-Path $path -Parent
  }
}
function Invoke-Native([string]$exe,[string]$arguments,[int]$timeout=120000,[int[]]$successCodes=@(0)) {
  # Registration can prompt on a clean machine. Never hide its dialogs.
  $window=if((Split-Path $exe -Leaf) -in 'WeaselSetup.exe','WeaselDeployer.exe'){'Normal'}else{'Hidden'}
  $p=Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory (Split-Path $exe -Parent) -WindowStyle $window -PassThru
  if(!$p.WaitForExit($timeout)){throw "Timed out; process was not forcibly terminated: $exe (PID $($p.Id))"}
  if($p.ExitCode -notin $successCodes){throw "Process returned $($p.ExitCode): $exe"}
  if($p.ExitCode -eq 3010){Write-Output 'Windows restart required by the Visual C++ runtime; no automatic restart will occur.'}
}
function Verify-Package {
  $script:metadata=Get-Content -LiteralPath (Join-Path $package 'release.json') -Raw | ConvertFrom-Json
  if($metadata.version -notmatch '^\d+\.\d+\.\d+(-[a-z0-9.]+)?$'){throw 'Invalid release version'}
  $script:destination=Join-Path $env:ProgramFiles "Rime\weasel-background-editor-$($metadata.version)"
  $script:manifest=Get-Content -LiteralPath (Join-Path $package 'SHA256SUMS.json') -Raw | ConvertFrom-Json
  if($manifest.Count -lt 10){throw 'Incomplete package manifest'}
  $seen=@{}
  foreach($entry in $manifest){
    if([IO.Path]::IsPathRooted($entry.Path) -or $entry.Path -match '(^|[\\/])\.\.([\\/]|$)|:' -or $seen.ContainsKey($entry.Path)) {throw 'Unsafe or duplicate package path'}
    $file=FullPath (Join-Path $package $entry.Path)
    if(!$file.StartsWith((FullPath $package)+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Package path escaped its root'}
    Assert-NoLinks $file
    if((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $entry.SHA256){throw "Package checksum failed: $($entry.Path)"}
    $seen[$entry.Path]=$true
  }
  foreach($name in 'WeaselServer.exe','WeaselDeployer.exe','WeaselSetup.exe','weasel.dll','weaselx64.dll','rime.dll','install.ps1','WeaselLanguageProfile.ps1','release.json','data\default.yaml','data\weasel.yaml','redist\vc_redist.x64.exe','redist\vc_redist.x86.exe'){
    if(!$seen.ContainsKey($name)){throw "Missing required package file: $name"}
  }
  foreach($file in Get-ChildItem -LiteralPath $package -Recurse -File){
    $relative=$file.FullName.Substring($package.Length+1)
    if($relative -ne 'SHA256SUMS.json' -and !$seen.ContainsKey($relative)){throw "Unlisted package file: $relative"}
  }
}
function Replace-Dll([string]$source,[string]$target) {
  if($target -notin @("$env:WINDIR\System32\weasel.dll","$env:WINDIR\SysWOW64\weasel.dll")){throw 'Invalid system DLL target'}
  $held=$target+'.background-editor-held-'+[guid]::NewGuid().ToString('N')
  if(Test-Path -LiteralPath $target){Move-Item -LiteralPath $target -Destination $held}
  try {Copy-Item -LiteralPath $source -Destination $target -Force}
  catch {if(Test-Path -LiteralPath $held){Move-Item -LiteralPath $held -Destination $target -Force};throw}
  # A loaded previous module stays in place until its host application exits.
}
function Elevate([string]$nextMode) {
  $args='-NoProfile -ExecutionPolicy RemoteSigned -File "{0}" -Mode {1} -ExpectedSid "{2}" -Profile {3}' -f $PSCommandPath,$nextMode,$id.User.Value,$Profile
  $p=Start-Process -FilePath "$env:WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe" -ArgumentList $args -Verb RunAs -WindowStyle Hidden -PassThru
  $p.WaitForExit()
  if($p.ExitCode -ne 0){throw "Administrator step failed ($($p.ExitCode)). See $logDir\install.log"}
}
try {
  if(![Environment]::Is64BitProcess){throw 'Use 64-bit Windows PowerShell'}
  if($env:PROCESSOR_ARCHITECTURE -ne 'AMD64'){throw 'This release supports x64 Windows only'}
  if($Mode -in 'Install','Admin','Validate') {Verify-Package}
  if($Mode -eq 'Validate'){
    [pscustomobject]@{version=$metadata.version;files=$manifest.Count;valid=$true;destination=$destination} | ConvertTo-Json -Compress
    exit 0
  }
  New-Item -ItemType Directory -Path $logDir -Force | Out-Null
  if($Mode -notin 'Admin','Remove'){Start-Transcript -Path (Join-Path $logDir 'install.log') -Force | Out-Null}
  else {Start-Transcript -Path (Join-Path $logDir 'admin.log') -Force | Out-Null}
  if(Get-Process WeaselDeployer -ErrorAction SilentlyContinue){throw 'Save and close the appearance/settings dialog before installation'}
  $oldRoot=(Get-ItemProperty -LiteralPath $reg -ErrorAction SilentlyContinue).WeaselRoot
  if($Mode -in 'Install','Uninstall'){
    if($admin -and $Mode -eq 'Install'){throw 'Launch the installer normally, not with Run as administrator; user deployment must stay unelevated'}
    if($oldRoot -and (Test-Path -LiteralPath (Join-Path $oldRoot 'WeaselServer.exe'))){
      Invoke-Native (Join-Path $oldRoot 'WeaselServer.exe') '/q' 15000
      $stopped=$true
      for($i=0;$i -lt 50 -and (Get-Process WeaselServer -ErrorAction SilentlyContinue);$i++){Start-Sleep -Milliseconds 100}
    }
    if(Get-Process WeaselServer -ErrorAction SilentlyContinue){throw 'Input service is still running; close it and retry'}
    if($Mode -eq 'Uninstall'){
      if($admin){$Mode='Remove';$ExpectedSid=$id.User.Value}
      else {Elevate 'Remove';$stopped=$false;Write-Output 'Uninstalled. Personal Rime data was not removed.';exit 0}
    }
  }
  if($Mode -eq 'Install'){
    if($env:WEASEL_TEST_USER_DIR){throw 'Unset WEASEL_TEST_USER_DIR before installing'}
    $settings=Get-ItemProperty 'HKCU:\Software\Rime\Weasel' -ErrorAction SilentlyContinue
    if($settings.Profile -in 'hant','hans','hongkong','macau','singapore'){$Profile=$settings.Profile}
    elseif($null -ne $settings.Hant -and !$settings.Hant){$Profile='hans'}
    Elevate 'Admin'
    $installed=$true
    $userDir=$settings.RimeUserDir
    if(!$userDir){$userDir=Join-Path $env:APPDATA 'Rime'}
    # The server is deliberately stopped here. Deploy offline so the deployer
    # does not wait for a tray notification from a service that is not running.
    # Limit the override to this process and its unelevated deployer child.
    $notice=Join-Path $userDir 'operation-result.txt'
    try {
      if(!(Test-Path -LiteralPath $notice)){$env:WEASEL_TEST_USER_DIR=$userDir}
      Invoke-Native (Join-Path $destination 'WeaselDeployer.exe') '/deploy' 300000
    } finally {
      $env:WEASEL_TEST_USER_DIR=$null
    }
    if(!(Test-Path -LiteralPath (Join-Path $userDir 'build\weasel.yaml'))){throw 'Initial configuration deployment failed'}
    Start-Process -FilePath (Join-Path $destination 'WeaselServer.exe') -WindowStyle Hidden | Out-Null
    $stopped=$false
    Write-Output 'Installed. Open Appearance Settings from the Start menu. Reopen running apps to load the new input module.'
    exit 0
  }
  if(!$admin -or $ExpectedSid -ne $id.User.Value){throw 'Elevation must use the same Windows account'}
  if(Get-Process WeaselServer -ErrorAction SilentlyContinue){throw 'Input service must be stopped before replacing binaries'}
  if($Mode -eq 'Remove'){
    $metadata=Get-Content -LiteralPath (Join-Path $package 'release.json') -Raw | ConvertFrom-Json
    if($metadata.version -notmatch '^\d+\.\d+\.\d+(-[a-z0-9.]+)?$'){throw 'Invalid installed version'}
    $destination=Join-Path $env:ProgramFiles "Rime\weasel-background-editor-$($metadata.version)"
    if((FullPath $package) -ne (FullPath $destination) -or (FullPath $oldRoot) -ne (FullPath $destination)){throw 'Only the active Background Editor installation can be uninstalled'}
    Assert-NoLinks $destination
    Invoke-Native (Join-Path $destination 'WeaselSetup.exe') '/u'
    Remove-ItemProperty -LiteralPath $runKey -Name WeaselServer -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $uninstallKey -Recurse -ErrorAction SilentlyContinue
    $manifest=Get-Content -LiteralPath (Join-Path $destination 'SHA256SUMS.json') -Raw | ConvertFrom-Json
    $remove=@($manifest.Path)+@('SHA256SUMS.json','installation-success.json','rollback\x64.dll','rollback\x86.dll','rollback\previous.json')
    foreach($name in $remove){
      if([IO.Path]::IsPathRooted($name) -or $name -match '(^|[\\/])\.\.([\\/]|$)|:'){throw 'Unsafe uninstall entry'}
      $file=FullPath (Join-Path $destination $name)
      if(!$file.StartsWith((FullPath $destination)+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Uninstall path escaped installation directory'}
      Assert-NoLinks $file
      if(Test-Path -LiteralPath $file){try {Remove-Item -LiteralPath $file -Force}catch {Write-Output "In-use program file retained: $file"}}
    }
    foreach($dir in Get-ChildItem -LiteralPath $destination -Directory -Recurse | Sort-Object { $_.FullName.Length } -Descending){
      Assert-NoLinks $dir.FullName
      if(!(Get-ChildItem -LiteralPath $dir.FullName -Force)){[IO.Directory]::Delete($dir.FullName,$false)}
    }
    if(!(Get-ChildItem -LiteralPath $destination -Force)){[IO.Directory]::Delete($destination,$false)}
    $menu=Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'Weasel Background Editor'
    foreach($name in 'Appearance Settings','Input Settings','Start Input Service'){
      $link=Join-Path $menu ($name+'.lnk');if(Test-Path -LiteralPath $link){Remove-Item -LiteralPath $link}
    }
    if((Test-Path -LiteralPath $menu) -and !(Get-ChildItem -LiteralPath $menu -Force)){[IO.Directory]::Delete($menu,$false)}
    $stopped=$false
    Write-Output 'Input method unregistered. Personal Rime data was not removed. Reopen applications to release old modules.'
    exit 0
  }
  foreach($arch in 'x64','x86'){
    $runtime=$null
    foreach($key in @("HKLM:\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\$arch","HKLM:\SOFTWARE\WOW6432Node\Microsoft\VisualStudio\14.0\VC\Runtimes\$arch")){
      $candidate=Get-ItemProperty -LiteralPath $key -ErrorAction SilentlyContinue
      if($candidate.Installed -eq 1 -and $candidate.Version -and [version]$candidate.Version.TrimStart('v') -ge [version]'14.44.35207.0'){$runtime=$candidate;break}
    }
    if(!$runtime){Invoke-Native (Join-Path $package "redist\vc_redist.$arch.exe") '/install /quiet /norestart' 600000 @(0,3010,1638)}
  }
  Assert-NoLinks (Split-Path $destination -Parent)
  if(Test-Path -LiteralPath $destination){
    Assert-NoLinks $destination
    $same=$oldRoot -eq $destination -and (Test-Path -LiteralPath (Join-Path $destination 'installation-success.json'))
    foreach($file in $manifest){$path=Join-Path $destination $file.Path;if(!(Test-Path -LiteralPath $path) -or (Get-FileHash -LiteralPath $path).Hash -ne $file.SHA256){$same=$false;break}}
    if($same){Write-Output 'This exact release is already installed.';exit 0}
    throw 'A different or incomplete copy of this release exists. Remove that version directory before retrying.'
  }
  New-Item -ItemType Directory -Path $destination -Force | Out-Null
  Get-ChildItem -LiteralPath $package | Copy-Item -Destination $destination -Recurse
  foreach($file in $manifest){if((Get-FileHash -LiteralPath (Join-Path $destination $file.Path)).Hash -ne $file.SHA256){throw 'Installed file checksum mismatch'}}
  $rollback=Join-Path $destination 'rollback'
  New-Item -ItemType Directory -Path $rollback | Out-Null
  $system=@(@{Target="$env:WINDIR\System32\weasel.dll";Source='weaselx64.dll';Backup='x64.dll'},@{Target="$env:WINDIR\SysWOW64\weasel.dll";Source='weasel.dll';Backup='x86.dll'})
  foreach($item in $system){if(Test-Path -LiteralPath $item.Target){Copy-Item -LiteralPath $item.Target -Destination (Join-Path $rollback $item.Backup)}}
  @{previousRoot=$oldRoot;profile=$Profile;version=$metadata.version} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $rollback 'previous.json') -Encoding UTF8
  try {
    if($oldRoot -and (Test-Path -LiteralPath "$env:WINDIR\System32\weasel.dll") -and (Test-Path -LiteralPath "$env:WINDIR\SysWOW64\weasel.dll")){
      foreach($item in $system){Replace-Dll (Join-Path $destination $item.Source) $item.Target}
      Set-ItemProperty -LiteralPath $reg -Name WeaselRoot -Value $destination
      Set-ItemProperty -LiteralPath $reg -Name ServerExecutable -Value 'WeaselServer.exe'
    } else {
      $flag=@{hant='/t';hans='/s';hongkong='/hk';macau='/mc';singapore='/sg'}[$Profile]
      Invoke-Native (Join-Path $destination 'WeaselSetup.exe') $flag
    }
    foreach($item in $system){if((Get-FileHash -LiteralPath $item.Target).Hash -ne (Get-FileHash -LiteralPath (Join-Path $destination $item.Source)).Hash){throw 'Installed system DLL hash mismatch'}}
    if((Get-ItemProperty -LiteralPath $reg).WeaselRoot -ne $destination){throw 'Input service registration mismatch'}
  } catch {
    if(!$oldRoot){try {Invoke-Native (Join-Path $destination 'WeaselSetup.exe') '/u'}catch {Write-Output 'Registration rollback needs manual inspection.'}}
    foreach($item in $system){$saved=Join-Path $rollback $item.Backup;if(Test-Path -LiteralPath $saved){Replace-Dll $saved $item.Target}}
    if($oldRoot){Set-ItemProperty -LiteralPath $reg -Name WeaselRoot -Value $oldRoot}
    throw
  }
  New-Item -Path $runKey -Force | Out-Null
  Set-ItemProperty -LiteralPath $runKey -Name WeaselServer -Value ('"'+$destination+'\WeaselServer.exe"')
  New-Item -Path $uninstallKey -Force | Out-Null
  $values=@{DisplayName='Weasel Background Editor';DisplayVersion=$metadata.version;Publisher='Weasel Background Editor contributors';InstallLocation=$destination;DisplayIcon="$destination\WeaselServer.exe";URLInfoAbout='https://github.com/NightSay2002/weasel_BackgroundEditor';UninstallString=('"'+$env:WINDIR+'\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy RemoteSigned -File "'+$destination+'\install.ps1" -Mode Uninstall')}
  foreach($key in $values.Keys){Set-ItemProperty -LiteralPath $uninstallKey -Name $key -Value $values[$key]}
  $menu=Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'Weasel Background Editor'
  New-Item -ItemType Directory -Path $menu -Force | Out-Null
  $shell=New-Object -ComObject WScript.Shell
  foreach($link in @(@{Name='Appearance Settings';Exe='WeaselDeployer.exe';Args='/background'},@{Name='Input Settings';Exe='WeaselDeployer.exe';Args=''},@{Name='Start Input Service';Exe='WeaselServer.exe';Args=''})){
    $shortcut=$shell.CreateShortcut((Join-Path $menu ($link.Name+'.lnk')))
    $shortcut.TargetPath=Join-Path $destination $link.Exe;$shortcut.Arguments=$link.Args;$shortcut.WorkingDirectory=$destination;$shortcut.Save()
  }
  @{version=$metadata.version;sourceCommit=$metadata.sourceCommit;installed=(Get-Date).ToString('o')} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $destination 'installation-success.json') -Encoding UTF8
  Write-Output 'Administrator installation complete.'
} catch {
  Write-Output "ERROR: $($_.Exception.Message)"
  if($Mode -in 'Install','Uninstall','Remove' -and $stopped){
    $restart=if($installed){$destination}else{$oldRoot}
    if($restart -and (Test-Path -LiteralPath (Join-Path $restart 'WeaselServer.exe'))){Start-Process -FilePath (Join-Path $restart 'WeaselServer.exe') -WindowStyle Hidden | Out-Null}
  }
  exit 1
} finally {if($Mode -ne 'Validate'){try {Stop-Transcript | Out-Null}catch {}}}
