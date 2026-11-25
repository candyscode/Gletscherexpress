# Holt das laufende Simulatorfenster in den Vordergrund (für Tests/Bedienung per Fernsteuerung).
Add-Type @"
using System; using System.Runtime.InteropServices;
public class GexFocus {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern void keybd_event(byte k, byte s, uint f, UIntPtr e);
}
"@
$p = Get-Process UnrealEditor -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowTitle -like "Gletscherexpress*" } | Select-Object -First 1
if (-not $p) { "Simulator läuft nicht"; exit 1 }
[GexFocus]::keybd_event(0x12, 0, 0, [UIntPtr]::Zero)
[GexFocus]::keybd_event(0x12, 0, 2, [UIntPtr]::Zero)
[GexFocus]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
"fokussiert"
