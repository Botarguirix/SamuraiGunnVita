# Prueba del VPK en Vita3K (emulador, NO la consola) con perfil aislado en work/vita3k (fuera de git; no toca el Vita3K habitual):
#   work/vita3k/emu      copia del emulador (0.2.1.4170)      work/vita3k/storage  firmware, libshacccg y ux0
#   ./tools/vita3k.ps1 -Tag menu -Segundos 40 -Cada 10 -Pruebas 'pruebagl=1;warp.txt=rm_title 5 for_canyon'
# -Pruebas crea archivos en ux0:data/samuraigunn/save y los quita al acabar. Sus fps no valen como medida de la Vita.
param([string]$Tag = 'prueba', [int]$Segundos = 40, [int]$Cada = 10, [string]$Pruebas = '', [string]$Perfil = '')
$lista = @($Pruebas -split ';' | Where-Object { $_ })   # separadas por punto y coma
$root = Split-Path $PSScriptRoot; $emu = "$root\work\vita3k\emu\Vita3K.exe"; $out = "$root\work\v3k\$Tag"
$save = "$root\work\vita3k\storage$Perfil\ux0\data\samuraigunn\save"
New-Item -ItemType Directory -Force $out, $save | Out-Null
Remove-Item "$save\boot.txt", "$save\vsrunner.log", "$save\red\vsrunner.log" -ErrorAction SilentlyContinue
foreach ($p in $lista) { $n, $v = $p -split '=', 2; [IO.File]::WriteAllText("$save\$n", "$v`n") }
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Ventana {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
}
'@
$a = @('--frontend', 'sdl', '--load-config', '--keep-config', '--config-location', "`"$root\work\vita3k\config$Perfil.yml`"", '--log-level', '2', "`"$root\build\vita\samuraigunn.vpk`"")
$proc = Start-Process $emu -WorkingDirectory (Split-Path $emu) -ArgumentList $a -PassThru -RedirectStandardOutput "$out\vita3k.log"
$t0 = Get-Date; $k = 0
while (((Get-Date) - $t0).TotalSeconds -lt $Segundos -and -not $proc.HasExited) {
    Start-Sleep $Cada; $k++; $proc.Refresh(); $h = $proc.MainWindowHandle
    if ($h -eq [IntPtr]::Zero) { continue }
    $r = New-Object Ventana+RECT; [Ventana]::GetClientRect($h, [ref]$r) | Out-Null
    if ($r.R -le 0 -or $r.B -le 0) { continue }
    $bmp = New-Object System.Drawing.Bitmap $r.R, $r.B; $g = [System.Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc()
    [Ventana]::PrintWindow($h, $dc, 3) | Out-Null; $g.ReleaseHdc($dc); $g.Dispose(); $bmp.Save("$out\f$('{0:D2}' -f $k).png"); $bmp.Dispose()
}
if ($proc.HasExited) { "el emulador termino solo (codigo $($proc.ExitCode))" } else { Stop-Process -Id $proc.Id -Force; "tiempo cumplido" }
Start-Sleep 1
Copy-Item "$save\boot.txt", "$save\vsrunner.log" $out -ErrorAction SilentlyContinue
if (Test-Path "$save\red\vsrunner.log") { Copy-Item "$save\red\vsrunner.log" "$out\red.log" }
foreach ($p in $lista) { Remove-Item "$save\$(($p -split '=', 2)[0])" -ErrorAction SilentlyContinue }
Get-Content "$out\boot.txt"
