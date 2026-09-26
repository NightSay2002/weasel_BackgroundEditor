$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$directory=Join-Path (Split-Path $PSScriptRoot -Parent) 'build\ui-test'
$bitmap=[Drawing.Bitmap]::new(4096,2048)
$graphics=[Drawing.Graphics]::FromImage($bitmap)
$rectangle=[Drawing.Rectangle]::new(0,0,4096,2048)
$brush=[Drawing.Drawing2D.LinearGradientBrush]::new($rectangle,[Drawing.Color]::LightSkyBlue,[Drawing.Color]::LightGoldenrodYellow,45)
try {
  $graphics.FillRectangle($brush,$rectangle)
  $graphics.DrawRectangle([Drawing.Pens]::DarkBlue,512,256,3072,1536)
  $bitmap.Save((Join-Path $directory '測試背景.png'),[Drawing.Imaging.ImageFormat]::Png)
} finally { $brush.Dispose(); $graphics.Dispose(); $bitmap.Dispose() }
