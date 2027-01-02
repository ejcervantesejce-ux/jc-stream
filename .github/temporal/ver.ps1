Set-DisplayResolution -Width 1920 -Height 1080 -Force -ErrorAction Continue
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public struct P { public int X, Y; }
public static class W {
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref P p);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int x, int y, uint d, UIntPtr e);
}
'@
$env:JC_VOLCADO = 1
$app = Start-Process .\app\bin\64bit\JCStream.exe -ArgumentList '--multi' -WorkingDirectory .\app\bin\64bit -PassThru
Start-Sleep 35
$app.Refresh(); $h = $app.MainWindowHandle
[W]::ShowWindow($h, 3) | Out-Null; [W]::SetForegroundWindow($h) | Out-Null; Start-Sleep 4
$p = New-Object P; [W]::ClientToScreen($h, [ref]$p) | Out-Null
"origen $($p.X),$($p.Y)"
function Clic($x, $y, $s = 3) { [W]::SetCursorPos($p.X + $x, $p.Y + $y); Start-Sleep -Milliseconds 300; [W]::mouse_event(2,0,0,0,[UIntPtr]::Zero); [W]::mouse_event(4,0,0,0,[UIntPtr]::Zero); Start-Sleep $s }
$jpg = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | ? MimeType -eq 'image/jpeg'
$cal = New-Object Drawing.Imaging.EncoderParameters 1
$cal.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), ([long]70)
function Foto($n) {
  $a = [Windows.Forms.Screen]::PrimaryScreen.Bounds
  $b = New-Object Drawing.Bitmap $a.Width, $a.Height
  [Drawing.Graphics]::FromImage($b).CopyFromScreen($a.Location, [Drawing.Point]::Empty, $a.Size)
  $m = New-Object IO.MemoryStream; $b.Save($m, $jpg, $cal)
  $t = [Convert]::ToBase64String($m.ToArray()); $i = 0
  while ($i -lt $t.Length) { "FOTO:${n}:" + $t.Substring($i, [Math]::Min(3000, $t.Length - $i)); $i += 3000 }
}
Foto inicio
Clic 70 266; Foto camaras
Clic 70 305; Foto lyrics
Clic 70 116; Foto overlays
Clic 70 77 1
Clic 431 27 4; Foto completo
Clic 300 585 3; Foto completo2
Clic 1310 513 3; Foto acomodar
Clic 346 27 3; Foto sencillo
Clic 1612 27 6; Foto ensayo
Clic 1800 77 8; [Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 2
Clic 431 27 4; Foto completo3
Clic 346 27 2
Clic 558 27 3; Foto revisar
[Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
if ($app.HasExited) { "SE CERRO: $($app.ExitCode)" } else { $app.CloseMainWindow() | Out-Null; $app.WaitForExit(15000) | Out-Null; "cerro=$($app.HasExited) codigo=$($app.ExitCode)" }
Select-String 'VOLCADO' "$env:APPDATA\jc-stream\logs\*.txt" | Select-Object -Last 12 | % { $_.Line }
