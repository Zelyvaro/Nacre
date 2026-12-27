# Ce que les essais ont en commun. Réservé à une machine jetable.
if (-not $env:GITHUB_ACTIONS) { throw "À lancer seulement sur la machine de GitHub" }
$ErrorActionPreference = 'Continue'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class U {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Ri, B; }
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct NID { public int cb; public IntPtr h; public int id, fl, cbm; public IntPtr ic; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string tip; public int st, stm; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string info; public int ver; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 64)] public string titre; public int ifl; public Guid g; public IntPtr bal; }
  [DllImport("shell32.dll", CharSet = CharSet.Unicode)] public static extern bool Shell_NotifyIconW(int m, ref NID n);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll")] public static extern uint MapVirtualKeyW(uint c, uint t);
  [DllImport("user32.dll")] public static extern void keybd_event(byte v, byte s, uint f, UIntPtr e);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern IntPtr GetShellWindow();
  [DllImport("user32.dll")] public static extern IntPtr LoadIconW(IntPtr i, IntPtr n);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int x, int y, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder b, int n);
}
'@
$dos = Join-Path $PWD 'essai'; New-Item -ItemType Directory -Force $dos | Out-Null
$exe = Join-Path $PWD 'dist\Nacre-Setup.exe'; $pose = "$env:LOCALAPPDATA\Programs\Nacre\Nacre.exe"; $logon = 'HKCU:\Software\Microsoft\Windows NT\CurrentVersion\Winlogon'
$rien = [NullString]::Value; $script:rate = 0; $lignes = [Collections.Generic.List[string]]::new()
function Dire($t) { $lignes.Add($t); Write-Host $t; Add-Content "$dos\resultat.txt" $t -Encoding utf8 }
function Voir($nom, $ok, $detail = '') { if ($ok) { Dire "OK    $nom $detail" } else { $script:rate++; Dire "RATE  $nom $detail"; Write-Host "::error::$nom | $detail" } }
function Image($nom) { try { $s = [Windows.Forms.SystemInformation]::VirtualScreen; $b = [Drawing.Bitmap]::new($s.Width, $s.Height); $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen($s.X, $s.Y, 0, 0, $b.Size); $b.Save("$dos\$nom.png"); $g.Dispose(); $b.Dispose() } catch { Dire "image $nom : $_" } }
function Attendre([scriptblock]$c, $s = 10) { $f = (Get-Date).AddSeconds($s); while ((Get-Date) -lt $f) { if (& $c) { return $true }; Start-Sleep -Milliseconds 150 }; return [bool](& $c) }
# comme un vrai clavier : code matériel, et marque « étendue » pour Windows et les flèches
function Touche($k, $f) { $e = if ($k -in 0x5B, 0x5C -or ($k -ge 0x21 -and $k -le 0x2E)) { 1 } else { 0 }; [U]::keybd_event($k, [byte][U]::MapVirtualKeyW($k, 0), $f -bor $e, [UIntPtr]::Zero); Start-Sleep -Milliseconds 40 }
function Touches([byte[]]$v) { foreach ($k in $v) { Touche $k 0 }; [array]::Reverse($v); foreach ($k in $v) { Touche $k 2 } }
function Visible($t) { $h = [U]::FindWindowW('Nacre.Surface', $t); $h -ne [IntPtr]::Zero -and [U]::IsWindowVisible($h) }
function Prive($noms) { [math]::Round((Get-Process $noms -ErrorAction SilentlyContinue | Measure-Object PrivateMemorySize64 -Sum).Sum / 1MB, 1) }
$shell = 'explorer', 'StartMenuExperienceHost', 'SearchHost', 'ShellExperienceHost', 'ShellHost'
Add-Type 'using System; using System.Runtime.InteropServices; public static class Y { [DllImport("user32.dll")] public static extern bool SystemParametersInfoW(uint a, uint b, IntPtr c, uint d); [DllImport("user32.dll")] public static extern bool IsZoomed(IntPtr h); [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int z, uint f); [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c); [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowExW(IntPtr a, IntPtr b, string c, string t); }'
function Aller($x, $y) { $c = [Windows.Forms.Cursor]::Position; foreach ($i in 1..12) { [void][U]::SetCursorPos($c.X + ($x - $c.X) * $i / 12, $c.Y + ($y - $c.Y) * $i / 12); Start-Sleep -Milliseconds 25 }; Start-Sleep -Milliseconds 450 }
function Presser { [U]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120 }
function Relacher($ms = 900) { [U]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds $ms }
function Clic($x, $y) { Aller $x $y; Presser; Relacher 350 }
function Droit($x, $y) { Aller $x $y; [U]::mouse_event(8, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 80; [U]::mouse_event(16, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 500 }
