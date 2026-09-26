param([Parameter(Mandatory=$true)][string]$DllPath)
$ErrorActionPreference='Stop'
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class TsfLoadProbe {
  [DllImport("kernel32", CharSet=CharSet.Unicode, SetLastError=true)]
  public static extern IntPtr LoadLibraryW(string path);
  [DllImport("kernel32", CharSet=CharSet.Ansi, ExactSpelling=true)]
  public static extern IntPtr GetProcAddress(IntPtr module, string name);
  [DllImport("kernel32")]
  public static extern bool FreeLibrary(IntPtr module);
}
'@
$module=[TsfLoadProbe]::LoadLibraryW((Resolve-Path -LiteralPath $DllPath).Path)
if ($module -eq [IntPtr]::Zero) { throw "LoadLibrary failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())" }
try {
  foreach($name in 'DllGetClassObject','DllCanUnloadNow','DllRegisterServer','DllUnregisterServer') {
    if ([TsfLoadProbe]::GetProcAddress($module,$name) -eq [IntPtr]::Zero) { throw "Missing export $name" }
    Write-Output "PASS $name ($([IntPtr]::Size * 8)-bit)"
  }
} finally { [TsfLoadProbe]::FreeLibrary($module) | Out-Null }
