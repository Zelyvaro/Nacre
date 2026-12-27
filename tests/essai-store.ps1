# Apps du Store sous Windows 11, réservé à une machine jetable : la vraie Calculatrice, le vrai Store et le Bloc-notes doivent s'ouvrir sous Nacre.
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
function Voir($nom, $ok, $detail = '') { if ($ok) { Dire "OK    $nom $detail" } else { $script:rate++; Dire "RATE  $nom $detail" } }
function Image($nom) { try { $s = [Windows.Forms.SystemInformation]::VirtualScreen; $b = [Drawing.Bitmap]::new($s.Width, $s.Height); $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen($s.X, $s.Y, 0, 0, $b.Size); $b.Save("$dos\$nom.png"); $g.Dispose(); $b.Dispose() } catch { Dire "image $nom : $_" } }
function Attendre([scriptblock]$c, $s = 10) { $f = (Get-Date).AddSeconds($s); while ((Get-Date) -lt $f) { if (& $c) { return $true }; Start-Sleep -Milliseconds 150 }; return [bool](& $c) }
# comme un vrai clavier : code matériel, et marque « étendue » pour Windows et les flèches
function Touche($k, $f) { $e = if ($k -in 0x5B, 0x5C -or ($k -ge 0x21 -and $k -le 0x2E)) { 1 } else { 0 }; [U]::keybd_event($k, [byte][U]::MapVirtualKeyW($k, 0), $f -bor $e, [UIntPtr]::Zero); Start-Sleep -Milliseconds 40 }
function Touches([byte[]]$v) { foreach ($k in $v) { Touche $k 0 }; [array]::Reverse($v); foreach ($k in $v) { Touche $k 2 } }
function Visible($t) { $h = [U]::FindWindowW('Nacre.Surface', $t); $h -ne [IntPtr]::Zero -and [U]::IsWindowVisible($h) }
function Prive($noms) { [math]::Round((Get-Process $noms -ErrorAction SilentlyContinue | Measure-Object PrivateMemorySize64 -Sum).Sum / 1MB, 1) }
$shell = 'explorer', 'StartMenuExperienceHost', 'SearchHost', 'ShellExperienceHost', 'ShellHost'


Add-Type @'
using System; using System.Text; using System.Threading; using System.Collections.Generic; using System.Runtime.InteropServices;
[ComImport, Guid("2e941141-7f97-4756-ba1d-9decde894a3d"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] public interface IAAM { [PreserveSig] int ActivateApplication([MarshalAs(UnmanagedType.LPWStr)] string id, [MarshalAs(UnmanagedType.LPWStr)] string a, int o, out uint pid); }
public static class V {
  [DllImport("ole32.dll")] static extern int CoCreateInstance(ref Guid c, IntPtr o, uint x, ref Guid i, [MarshalAs(UnmanagedType.IUnknown)] out object r);
  [DllImport("ole32.dll")] static extern int CoGetClassObject(ref Guid c, uint x, IntPtr s, ref Guid i, out IntPtr r);
  [DllImport("dwmapi.dll")] static extern int DwmGetWindowAttribute(IntPtr h, int a, out int v, int t);
  delegate bool F(IntPtr h, IntPtr l); [DllImport("user32.dll")] static extern bool EnumWindows(F f, IntPtr l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder b, int n); [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, StringBuilder b, int n); [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  public static string Service() { var c = new Guid("C2F03A33-21F5-47FA-B4BB-156362A2F239"); var i = new Guid("00000001-0000-0000-C000-000000000046"); IntPtr r; return CoGetClassObject(ref c, 4, IntPtr.Zero, ref i, out r).ToString("x8"); }
  public static string Ouvrir(string id, int ms) { string res = "bloqué"; var t = new Thread(() => { object o; var c = new Guid("45BA127D-10A8-46EA-8AB7-56EA9078943C"); var i = new Guid("2e941141-7f97-4756-ba1d-9decde894a3d"); int h = CoCreateInstance(ref c, IntPtr.Zero, 1, ref i, out o); if (h < 0) { res = "création " + h.ToString("x8"); return; } uint p; h = ((IAAM)o).ActivateApplication(id, null, 2, out p); res = h.ToString("x8") + " pid " + p; }); t.IsBackground = true; t.SetApartmentState(ApartmentState.STA); t.Start(); t.Join(ms); return res; }
  public static string Fen() { var l = new List<string>(); EnumWindows((h, x) => { var c = new StringBuilder(200); GetClassNameW(h, c, 200); string k = c.ToString(); if (k == "ApplicationFrameWindow" || k == "Windows.UI.Core.CoreWindow" || k == "WinUIDesktopWin32WindowClass") { var t = new StringBuilder(200); GetWindowTextW(h, t, 200); int v; DwmGetWindowAttribute(h, 14, out v, 4); l.Add(k.Split('.')[k.Split('.').Length - 1] + "[" + t + "] " + (IsWindowVisible(h) ? "visible" : "cachée") + (v != 0 ? " voilée " + v : " À L'ÉCRAN")); } return true; }, IntPtr.Zero); return string.Join(" ; ", l); }
}
'@

if (-not (Get-Process explorer -ErrorAction SilentlyContinue)) { Start-Process explorer.exe; Start-Sleep 8 }
Dire "Windows $([Environment]::OSVersion.Version)"
# l'assistant de première ouverture de cette machine couvrirait tout l'écran
New-Item 'HKLM:\SOFTWARE\Policies\Microsoft\Windows\OOBE' -Force | Out-Null; Set-ItemProperty 'HKLM:\SOFTWARE\Policies\Microsoft\Windows\OOBE' DisablePrivacyExperience 1 -Type DWord
Get-Process WWAHost, wsl -ErrorAction SilentlyContinue | Stop-Process -Force
# fausse ouverture de session : l'explorateur croirait devoir lancer les démarrages
$se = (Get-Process -Id $PID).SessionId; Remove-Item "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\SessionInfo\$se\StartupHasBeenRun" -Recurse -Force -ErrorAction SilentlyContinue
Set-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' Temoin "cmd.exe /c echo x>>$dos\demarrages.txt"
function Demarrages { @(Get-Content "$dos\demarrages.txt" -ErrorAction SilentlyContinue).Count }
function Zone { [Windows.Forms.SystemInformation]::WorkingArea.Height }
function Barre { $n = 0; $h = [IntPtr]::Zero; while (($h = [X]::FindWindowExW([IntPtr]::Zero, $h, 'Shell_TrayWnd', $rien)) -ne [IntPtr]::Zero) { $q = [uint32]0; [void][U]::GetWindowThreadProcessId($h, [ref]$q); if ((Get-Process -Id $q).Name -eq 'explorer' -and [U]::IsWindowVisible($h)) { $n++ } }; $n }
function Ouvrir($id) { $p = Start-Process $pose '--ouvrir', "`"shell:AppsFolder\$id`"" -PassThru; [void]$p.WaitForExit(40000) }
Add-Type 'using System; using System.Runtime.InteropServices; public static class X { [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowExW(IntPtr a, IntPtr b, string c, string t); }'

$p = Start-Process $exe '--poser' -PassThru; [void]$p.WaitForExit(30000); $p = Start-Process $pose '--nacre' -PassThru; [void]$p.WaitForExit(40000)
Voir "Nacre remplace l'explorateur" ((Attendre { Visible 'Barre Nacre' } 15) -and -not (Get-Process explorer -ErrorAction SilentlyContinue))
Start-Sleep 4; $dem = Demarrages; $zone = Zone

$bn = (Get-AppxPackage *WindowsNotepad*).PackageFamilyName
Ouvrir "$bn!App"; Voir "le Bloc-notes s'ouvre" (Attendre { [U]::FindWindowW('Notepad', $rien) -ne [IntPtr]::Zero } 15); Voir "sans l'explorateur" (-not (Get-Process explorer -ErrorAction SilentlyContinue)); Start-Sleep 1; Image 'bloc-notes'
Get-Process Notepad -ErrorAction SilentlyContinue | Stop-Process -Force

Ouvrir 'Microsoft.WindowsCalculator_8wekyb3d8bbwe!App'
Voir "la Calculatrice s'affiche" (Attendre { [V]::Fen() -match 'ApplicationFrameWindow\[Calc[^]]*\] visible À' } 20) ([V]::Fen()); Start-Sleep 3; Image 'calculatrice'
Voir "la barre de Windows reste cachée" ((Barre) -eq 0)
Voir "la zone de travail reste celle de Nacre" ((Attendre { (Zone) -eq $zone } 8)) "$(Zone) pour $zone"
Voir "les démarrages ne sont pas relancés" ((Demarrages) -eq $dem)
Touches 0x5B; Voir "la touche Windows ouvre le menu de Nacre" (Attendre { Visible 'Menu Nacre' } 6); Start-Sleep 1; Image 'calculatrice-menu'; Touches 0x5B; Voir "elle le referme" (Attendre { -not (Visible 'Menu Nacre') } 6)
Ouvrir 'Microsoft.WindowsStore_8wekyb3d8bbwe!App'
Voir "le Microsoft Store s'affiche" (Attendre { [V]::Fen() -match 'ApplicationFrameWindow\[Microsoft Store\] visible À' } 25) ([V]::Fen()); Start-Sleep 4; Image 'store'

Get-Process CalculatorApp, WinStore.App -ErrorAction SilentlyContinue | Stop-Process -Force
Voir "l'explorateur repart une minute après la dernière app" (Attendre { -not (Get-Process explorer -ErrorAction SilentlyContinue) } 85); Start-Sleep 3
Voir "Nacre retrouve la fenêtre du bureau" ($(  $q = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::GetShellWindow(), [ref]$q); (Get-Process -Id $q -ErrorAction SilentlyContinue).Name -eq 'Nacre'))
Voir "la zone de travail n'a pas bougé" ((Zone) -eq $zone) "$(Zone)"
Touches 0x5B; Voir "la touche Windows répond toujours" (Attendre { Visible 'Menu Nacre' } 6); Touches 0x1B; Image 'apres'

# Nacre relancé, comme après une mise à jour : la touche doit répondre encore
$i = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Nacre.Surface', 'Barre Nacre'), [ref]$i); Stop-Process -Id $i -Force; Start-Sleep 2; Voir "Nacre relancé" (Attendre { Visible 'Barre Nacre' } 12); Start-Sleep 3
Touches 0x5B; Voir "la touche Windows répond après une relance" (Attendre { Visible 'Menu Nacre' } 6); Touches 0x1B; Start-Sleep 1

Ouvrir 'Microsoft.WindowsCalculator_8wekyb3d8bbwe!App'
Voir "la Calculatrice se rouvre" (Attendre { [V]::Fen() -match 'ApplicationFrameWindow\[Calc[^]]*\] visible À' } 20) ([V]::Fen()); Start-Sleep 2; Image 'calculatrice-2'
Touches 0x5B; Voir "le menu de Nacre aussi" (Attendre { Visible 'Menu Nacre' } 6); Touches 0x1B

# ouvertures à froid répétées : l'explorateur vient de démarrer, l'app ne doit pas rester sans fenêtre
foreach ($k in 1..4) {
  Get-Process CalculatorApp -ErrorAction SilentlyContinue | Stop-Process -Force; [void][U]::PostMessageW([X]::FindWindowExW([IntPtr](-3), [IntPtr]::Zero, 'Nacre.Service', $rien), 0x8002, 0, 0); [void](Attendre { -not (Get-Process explorer -ErrorAction SilentlyContinue) } 12); Start-Sleep 2
  $t = [Diagnostics.Stopwatch]::StartNew(); Start-Process $pose '--ouvrir', '"shell:AppsFolder\Microsoft.WindowsCalculator_8wekyb3d8bbwe!App"'
  Voir "ouverture à froid $k" (Attendre { [V]::Fen() -match 'ApplicationFrameWindow\[Calc[^]]*\] visible À' } 20) "$($t.ElapsedMilliseconds) ms"; Start-Sleep 1
}

Copy-Item "$env:LOCALAPPDATA\Nacre\journal.txt" "$dos\journal.txt" -ErrorAction SilentlyContinue
Dire "$($script:rate) échec(s)"; if ($script:rate) { exit 1 }
