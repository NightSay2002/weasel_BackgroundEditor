param(
  [switch]$Watch,
  [switch]$SkipBuild,
  [switch]$RefreshSnapshot,
  [ValidateRange(0,1000)][int]$MaxRuns=0,
  [string]$SourceUserDir=(Join-Path $env:APPDATA 'Rime'),
  [string]$InstalledDir=''
)
$ErrorActionPreference='Stop'
if(!$InstalledDir){
  $key='HKLM:\SOFTWARE\WOW6432Node\Rime\Weasel'
  $InstalledDir=(Get-ItemProperty -LiteralPath $key -ErrorAction Stop).WeaselRoot
  if(!$InstalledDir){throw 'Specify -InstalledDir for the installed Weasel runtime.'}
}
$root=Split-Path $PSScriptRoot -Parent
$sandbox=Join-Path $root 'build\dev-mode'
$runtime=Join-Path $sandbox 'runtime'
$user=Join-Path $sandbox 'user'
$results=Join-Path $sandbox 'results'
$marker=Join-Path $sandbox '.weasel-dev-sandbox'
$utf8=New-Object System.Text.UTF8Encoding($false)

function Write-Utf8([string]$Path,[string]$Value) {
  [IO.File]::WriteAllText($Path,$Value,$utf8)
}
function Copy-Tree([string]$Source,[string]$Destination) {
  if (!(Test-Path -LiteralPath $Source)) { return }
  $sourceFull=(Resolve-Path -LiteralPath $Source).Path.TrimEnd('\')
  $items=@(Get-Item -LiteralPath $sourceFull)+@(Get-ChildItem -LiteralPath $sourceFull -Recurse -Force)
  if ($items | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }) {
    throw "Snapshot refuses reparse points: $sourceFull"
  }
  New-Item -ItemType Directory -Path $Destination -Force | Out-Null
  foreach($file in $items | Where-Object { !$_.PSIsContainer }) {
    $relative=$file.FullName.Substring($sourceFull.Length).TrimStart('\')
    $target=Join-Path $Destination $relative
    New-Item -ItemType Directory -Path (Split-Path $target -Parent) -Force | Out-Null
    Copy-Item -LiteralPath $file.FullName -Destination $target -Force
  }
}
function Source-Stamp {
  $folders=@('WeaselUI','RimeWithWeasel','WeaselIPC','include','test\WeaselDev','test\TestSkin','test\TestSkinConfig','test\TestBackgroundIPC')
  $files=@(Get-Item -LiteralPath (Join-Path $root 'xmake.lua'))
  foreach($folder in $folders) {
    $files+=@(Get-ChildItem -LiteralPath (Join-Path $root $folder) -Recurse -File |
      Where-Object { $_.Extension -in '.cpp','.h','.hpp','.lua','.manifest' })
  }
  ($files | Sort-Object FullName | ForEach-Object { "$($_.FullName):$($_.Length):$($_.LastWriteTimeUtc.Ticks)" }) -join "`n"
}
function Input-Stamp {
  $files=@(Get-Item -LiteralPath (Join-Path $sandbox 'preview.yaml'),(Join-Path $sandbox 'scenarios.yaml'))
  foreach($folder in @('backgrounds','fonts','build')) {
    $path=Join-Path $user $folder
    if(Test-Path -LiteralPath $path) {
      $files+=@(Get-ChildItem -LiteralPath $path -Recurse -File | Where-Object { $_.Name -ne 'weasel.yaml' })
    }
  }
  ($files | Sort-Object FullName | ForEach-Object { "$($_.FullName):$($_.Length):$($_.LastWriteTimeUtc.Ticks)" }) -join "`n"
}
function Live-State {
  $config=Join-Path $SourceUserDir 'weasel.custom.yaml'
  [ordered]@{
    configHash=$(if(Test-Path -LiteralPath $config){(Get-FileHash -LiteralPath $config).Hash}else{''})
    servers=@(Get-Process -Name WeaselServer -ErrorAction SilentlyContinue | ForEach-Object {
      "$($_.Id):$($_.StartTime.ToUniversalTime().Ticks)"
    } | Sort-Object)
    serverHash=(Get-FileHash -LiteralPath (Join-Path $InstalledDir 'WeaselServer.exe')).Hash
    deployerHash=(Get-FileHash -LiteralPath (Join-Path $InstalledDir 'WeaselDeployer.exe')).Hash
  }
}
function Html([string]$value) { [Net.WebUtility]::HtmlEncode($value) }
function Write-Report($report,$checks,[string]$failure) {
  $ok=(!$failure -and $report -and $report.passed -and !($checks | Where-Object { !$_.passed }))
  $cards=''
  if($report) {
    foreach($case in $report.cases) {
      $label=if($case.passed){'PASS'}else{'FAIL'}
      $img=if($case.image){'<div class="frame"><img src="'+(Html $case.image)+'?v='+[DateTime]::UtcNow.Ticks+'" alt="'+(Html $case.name)+'"></div>'}else{'<p>No composition window expected.</p>'}
      $cards+='<article><h2>'+ $label+' '+(Html $case.name)+'</h2><p>'+(Html $case.source)+' | '+$case.width+' x '+$case.height+' px</p>'+$img+'<pre>'+(Html ($case.errors -join "`n"))+'</pre></article>'
    }
  }
  $summary=($checks | ForEach-Object { $(if($_.passed){'PASS '}else{'FAIL '})+$_.name }) -join "`n"
  $state=if($ok){'PASS'}else{'FAIL'}
  $html=@"
<!doctype html><html lang="en"><meta charset="utf-8"><meta http-equiv="refresh" content="4">
<title>Weasel Dev - $state</title><style>
body{margin:28px;background:#f5f4ef;color:#203638;font:16px Georgia,serif}h1{font-size:30px}h2{font-size:20px}
article{margin:20px 0;padding:20px;background:#fff;border:1px solid #cdd5ce;border-radius:12px}
.frame{overflow:auto;padding:16px;background:conic-gradient(#e0e5df 25%,#fafbf8 0 50%,#e0e5df 0 75%,#fafbf8 0) 0 0/20px 20px}
img{display:block;max-width:none}pre{white-space:pre-wrap}p{line-height:1.5}
</style><h1>Weasel Dev / $state</h1><p>$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') | No installation, no desktop automation, no live input service connection.</p>
<p>PNG files come from the production candidate renderer. The checkerboard is only the report background. Images are not fitted to the page.</p>
<pre>$(Html $summary)</pre><pre>$(Html $failure)</pre>$cards
<p>Not covered: Windows TSF registration, other applications' focus/caret behaviour, native dialog mouse interaction, mixed-monitor DPI.</p></html>
"@
  Write-Utf8 (Join-Path $results 'index.html') $html
  return $ok
}

if(Test-Path -LiteralPath $sandbox) {
  if(!(Test-Path -LiteralPath $marker)){throw "Existing directory is not a dev sandbox: $sandbox"}
}
New-Item -ItemType Directory -Path $sandbox,$runtime,$user,$results -Force | Out-Null
if((Get-Item -LiteralPath $sandbox).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Sandbox cannot be a reparse point.'}
$sourceFull=(Resolve-Path -LiteralPath $SourceUserDir).Path
if($sourceFull.StartsWith($sandbox,[StringComparison]::OrdinalIgnoreCase)){throw 'Source must be outside the sandbox.'}
Write-Utf8 $marker 'WeaselDev isolated snapshot v1'
$lock=$null
try {
  $lock=[IO.File]::Open((Join-Path $sandbox 'run.lock'),[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
  $preview=Join-Path $sandbox 'preview.yaml'
  if(!(Test-Path -LiteralPath $preview) -or $RefreshSnapshot) {
    if(Test-Path -LiteralPath $preview) {
      Copy-Item -LiteralPath $preview -Destination (Join-Path $sandbox ('preview-before-refresh-'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'.yaml'))
    }
    Copy-Tree (Join-Path $SourceUserDir 'build') (Join-Path $user 'build')
    Copy-Tree (Join-Path $SourceUserDir 'build') (Join-Path $runtime 'data')
    Copy-Tree (Join-Path $InstalledDir 'data\opencc') (Join-Path $runtime 'data\opencc')
    Copy-Tree (Join-Path $SourceUserDir 'backgrounds') (Join-Path $user 'backgrounds')
    Copy-Tree (Join-Path $SourceUserDir 'fonts') (Join-Path $user 'fonts')
    $predict=Join-Path $SourceUserDir 'predict-hk.db'
    if(Test-Path -LiteralPath $predict){Copy-Item -LiteralPath $predict -Destination $user -Force}
    Copy-Item -LiteralPath (Join-Path $SourceUserDir 'build\weasel.yaml') -Destination $preview -Force
    Copy-Item -LiteralPath (Join-Path $InstalledDir 'rime.dll') -Destination $runtime -Force
    Write-Utf8 (Join-Path $sandbox 'snapshot.json') ([ordered]@{
      created=(Get-Date).ToString('o');source=$sourceFull;sourceStyleHash=(Get-FileHash -LiteralPath $preview).Hash
      runtimeHash=(Get-FileHash -LiteralPath (Join-Path $runtime 'rime.dll')).Hash
      personalUserDatabasesCopied=$false
    } | ConvertTo-Json)
  }
  $scenarios=Join-Path $sandbox 'scenarios.yaml'
  if(!(Test-Path -LiteralPath $scenarios)) {
    Copy-Item -LiteralPath (Join-Path $root 'test\WeaselDev\scenarios.yaml') -Destination $scenarios
  }
  $run=0
  $sourceStamp=''
  do {
    $startSource=Source-Stamp
    $startInput=Input-Stamp
    $before=Live-State
    $checks=@(); $report=$null; $failure=''
    try {
      if(!$SkipBuild -and ($run -eq 0 -or $startSource -ne $sourceStamp)) {
        foreach($target in @('WeaselDev','TestSkinConfig','TestSkin','TestBackgroundIPC')) {
          & (Join-Path $PSScriptRoot 'build-local.ps1') -Arch x64 -Target $target 2>&1 |
            Tee-Object -FilePath (Join-Path $results ('build-'+$target+'.log')) | Out-Host
        }
      }
      $bin=Join-Path $root 'build\windows\x64\release'
      foreach($target in @('WeaselDev','TestSkinConfig','TestSkin','TestBackgroundIPC')) {
        Copy-Item -LiteralPath (Join-Path $bin ($target+'.exe')) -Destination $runtime -Force
      }
      $symbols=Join-Path $bin 'WeaselDev.pdb'
      if(Test-Path -LiteralPath $symbols){Copy-Item -LiteralPath $symbols -Destination $runtime -Force}
      Copy-Item -LiteralPath $preview -Destination (Join-Path $user 'build\weasel.yaml') -Force
      Copy-Item -LiteralPath $preview -Destination (Join-Path $runtime 'data\weasel.yaml') -Force
      $oldUser=$env:WEASEL_TEST_USER_DIR
      $env:WEASEL_TEST_USER_DIR=$user
      try {
        foreach($target in @('TestSkinConfig','TestSkin','TestBackgroundIPC')) {
          & (Join-Path $runtime ($target+'.exe')) 2>&1 | Tee-Object -FilePath (Join-Path $results ($target+'.log')) | Out-Null
          $checks+=@{name=$target;passed=($LASTEXITCODE -eq 0)}
          Write-Host "$(if($LASTEXITCODE -eq 0){'PASS'}else{'FAIL'}) $target (details in results/$target.log)"
        }
        & (Join-Path $runtime 'WeaselDev.exe') $sandbox 2>&1 | Tee-Object -FilePath (Join-Path $results 'render.log') | Out-Host
        $renderExit=$LASTEXITCODE
        $checks+=@{name='isolated engine and renderer';passed=($renderExit -eq 0)}
        if($renderExit -ne 0){$failure="Native test exit code: $renderExit. See render.log and user/logs."}
        if(Test-Path -LiteralPath (Join-Path $results 'report.json')) {
          $report=Get-Content -LiteralPath (Join-Path $results 'report.json') -Raw | ConvertFrom-Json
        }
      } finally { $env:WEASEL_TEST_USER_DIR=$oldUser }
    } catch { $failure=$_.Exception.Message; Write-Warning $failure }
    $after=Live-State
    $unchanged=($before | ConvertTo-Json -Compress) -eq ($after | ConvertTo-Json -Compress)
    $checks+=@{name='live config, installed binaries and input service unchanged';passed=$unchanged}
    Write-Utf8 (Join-Path $results 'isolation.json') (@{before=$before;after=$after;unchanged=$unchanged}|ConvertTo-Json -Depth 5)
    $ok=Write-Report $report $checks $failure
    Write-Utf8 (Join-Path $results 'summary.json') (@{passed=$ok;checks=$checks;error=$failure;updated=(Get-Date).ToString('o')}|ConvertTo-Json -Depth 5)
    $run++
    Write-Host "Development run $run complete: $ok`nReport: $results\index.html`nEdit: $preview or $scenarios"
    $sourceStamp=$startSource
    if(!$Watch -or ($MaxRuns -gt 0 -and $run -ge $MaxRuns)){break}
    Write-Host 'Watching sandbox inputs and source files. Ctrl+C stops; nothing is installed.'
    do { Start-Sleep -Milliseconds 800 } while ((Source-Stamp) -eq $startSource -and (Input-Stamp) -eq $startInput)
    Start-Sleep -Milliseconds 250
  } while($true)
  if(!$ok){exit 1}
} finally { if($lock){$lock.Dispose()} }
