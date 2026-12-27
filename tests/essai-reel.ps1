# Essai réel, réservé à une machine jetable : remplace l'explorateur par Nacre, vérifie, puis revient à Windows.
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
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder b, int n);
}
'@
$dos = Join-Path $PWD 'essai'; New-Item -ItemType Directory -Force $dos | Out-Null
$exe = Join-Path $PWD 'dist\Nacre-Setup.exe'; $pose = "$env:LOCALAPPDATA\Programs\Nacre\Nacre.exe"; $logon = 'HKCU:\Software\Microsoft\Windows NT\CurrentVersion\Winlogon'
$rien = [NullString]::Value; $script:rate = 0; $lignes = [Collections.Generic.List[string]]::new()
function Dire($t) { $lignes.Add($t); Write-Host $t }
function Voir($nom, $ok, $detail = '') { if ($ok) { Dire "OK    $nom $detail" } else { $script:rate++; Dire "RATE  $nom $detail" } }
function Image($nom) { try { $s = [Windows.Forms.SystemInformation]::VirtualScreen; $b = [Drawing.Bitmap]::new($s.Width, $s.Height); $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen($s.X, $s.Y, 0, 0, $b.Size); $b.Save("$dos\$nom.png"); $g.Dispose(); $b.Dispose() } catch { Dire "image $nom : $_" } }
function Attendre([scriptblock]$c, $s = 10) { $f = (Get-Date).AddSeconds($s); while ((Get-Date) -lt $f) { if (& $c) { return $true }; Start-Sleep -Milliseconds 150 }; return [bool](& $c) }
# comme un vrai clavier : code matériel, et marque « étendue » pour Windows et les flèches
function Touche($k, $f) { $e = if ($k -in 0x5B, 0x5C -or ($k -ge 0x21 -and $k -le 0x2E)) { 1 } else { 0 }; [U]::keybd_event($k, [byte][U]::MapVirtualKeyW($k, 0), $f -bor $e, [UIntPtr]::Zero); Start-Sleep -Milliseconds 40 }
function Touches([byte[]]$v) { foreach ($k in $v) { Touche $k 0 }; [array]::Reverse($v); foreach ($k in $v) { Touche $k 2 } }
function Visible($t) { $h = [U]::FindWindowW('Nacre.Surface', $t); $h -ne [IntPtr]::Zero -and [U]::IsWindowVisible($h) }
function Prive($noms) { [math]::Round((Get-Process $noms -ErrorAction SilentlyContinue | Measure-Object PrivateMemorySize64 -Sum).Sum / 1MB, 1) }
$shell = 'explorer', 'StartMenuExperienceHost', 'SearchHost', 'ShellExperienceHost', 'ShellHost'

if (-not (Get-Process explorer -ErrorAction SilentlyContinue)) { Start-Process explorer.exe; Start-Sleep 8 }
$session = (Get-Process -Id $PID).SessionId; Dire "session $session, Windows $([Environment]::OSVersion.Version), explorateur : $((Get-Process explorer -ErrorAction SilentlyContinue).Count)"
Image '0-windows'; $avant = Prive $shell; Dire "mémoire de l'interface Windows : $avant Mo"

# ── Installation ──
$p = Start-Process $exe '--photo', "$dos\photos", '--essai' -PassThru; if (-not $p.WaitForExit(60000)) { $p.Kill() }
Start-Process $exe '--catalogue' -Wait; $p = Start-Process $exe '--poser' -PassThru -Wait
Voir 'installation' ($p.ExitCode -eq 0 -and (Test-Path $pose)); Voir 'ouverture de session confiée à Nacre' ((Get-ItemProperty $logon -ErrorAction SilentlyContinue).Shell -like '*Nacre.exe*--garde')
$p = Start-Process $pose '--nacre' -PassThru; [void]$p.WaitForExit(40000); Voir 'bascule' ($p.ExitCode -eq 0)
Start-Sleep 6; Image '1-nacre'
Voir "explorateur fermé" (-not (Get-Process explorer -ErrorAction SilentlyContinue))
$q = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Shell_TrayWnd', $rien), [ref]$q); Voir 'barre tenue par Nacre' ((Get-Process -Id $q -ErrorAction SilentlyContinue).Name -eq 'Nacre')
Voir 'bureau tenu par Nacre' ([U]::GetShellWindow() -eq [U]::FindWindowW('Progman', $rien) -and [U]::GetShellWindow() -ne [IntPtr]::Zero); Voir 'barre visible' (Visible 'Barre Nacre')

# ── Usage ──
Touches 0x5B; Voir 'touche Windows ouvre le menu' (Attendre { Visible 'Menu Nacre' } 4); Start-Sleep 2; Image '2-menu'
[Windows.Forms.SendKeys]::SendWait('calc'); Start-Sleep 1; Image '3-recherche'; [Windows.Forms.SendKeys]::SendWait('{ESC}{ESC}'); Voir 'Échap ferme le menu' (Attendre { -not (Visible 'Menu Nacre') } 3)
Touches 0x5B; [void](Attendre { Visible 'Menu Nacre' } 4); Start-Sleep 1; [Windows.Forms.SendKeys]::SendWait('character map'); Start-Sleep 1; [Windows.Forms.SendKeys]::SendWait('{ENTER}'); Voir 'le menu lance une app' (Attendre { Get-Process charmap -ErrorAction SilentlyContinue } 10); Get-Process charmap -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Process notepad; $n = Attendre { Get-Process notepad -ErrorAction SilentlyContinue | Where-Object MainWindowHandle } 10; Start-Sleep 1; $h = (Get-Process notepad | Where-Object MainWindowHandle | Select-Object -First 1).MainWindowHandle; Voir "ouverture d'une app" ($n -and $h)
(New-Object -ComObject WScript.Shell).AppActivate((Get-Process notepad | Select-Object -First 1).Id) | Out-Null; Start-Sleep 1; Dire "INFO  Bloc-notes devant : $([U]::GetForegroundWindow() -eq $h)"; $r = New-Object U+R; Touches 0x5B, 0x25; Start-Sleep 1; [void][U]::GetWindowRect($h, [ref]$r); $l = [Windows.Forms.Screen]::PrimaryScreen.Bounds; Voir 'Win + gauche range la fenêtre' ([math]::Abs($r.Ri - $l.Width / 2) -lt 16) "$($r.L),$($r.T),$($r.Ri),$($r.B)"
Voir 'place gardée pour la barre' ([Windows.Forms.SystemInformation]::WorkingArea.Height -lt $l.Height) "$([Windows.Forms.SystemInformation]::WorkingArea)"
Touches 0x5B, 0x44; Start-Sleep 1; Image '4-bureau'; Touches 0x5B, 0x44; Start-Sleep 1; Touches 0x5B, 0x41; Start-Sleep 2; Image '5-volet'; Voir 'Win + A ouvre le centre de contrôle' (Visible 'Nacre'); Touches 0x1B; Touches 0x5B, 0x4E; Start-Sleep 2; Image '6-calendrier'; Touches 0x1B
$f = [Windows.Forms.Form]::new(); $id = New-Object U+NID; $id.cb = [Runtime.InteropServices.Marshal]::SizeOf($id); $id.h = $f.Handle; $id.id = 7; $id.fl = 7; $id.cbm = 0x8001; $id.ic = [U]::LoadIconW([IntPtr]::Zero, [IntPtr]32516); $id.tip = 'Essai'
Voir 'icône de notification acceptée' ([U]::Shell_NotifyIconW(0, [ref]$id)); $id.fl = 16; $id.info = 'Le message arrive bien.'; $id.titre = 'Essai'; Voir 'bulle acceptée' ([U]::Shell_NotifyIconW(1, [ref]$id)); Start-Sleep 1; Image '7-avis'; Voir 'icône retirée' ([U]::Shell_NotifyIconW(2, [ref]$id))
Start-Process explorer.exe "$env:WINDIR"; $d = Attendre { [U]::FindWindowW('CabinetWClass', $rien) -ne [IntPtr]::Zero } 15; Start-Sleep 2; Image '8-dossier'; Voir "un dossier s'ouvre, sans l'interface de Windows" ($d -and (Visible 'Barre Nacre')); $q = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Shell_TrayWnd', $rien), [ref]$q); Voir 'Nacre garde la barre' ((Get-Process -Id $q).Name -eq 'Nacre'); Get-Process explorer -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Process $pose '--ouvrir', 'ms-settings:' -Wait; $s = Attendre { $x = [U]::FindWindowW('ApplicationFrameWindow', $rien); $x -ne [IntPtr]::Zero -and [U]::IsWindowVisible($x) } 8; Image '9-parametres'; Dire "INFO  Paramètres de Windows sous Nacre : $s, processus : $([bool](Get-Process SystemSettings -ErrorAction SilentlyContinue))"
Start-Process $pose '--ouvrir', 'control.exe' -Wait; Start-Sleep 4; Image '9-panneau'; Dire "INFO  CustomShellHost : $(Test-Path $env:WINDIR\System32\CustomShellHost.exe)"
Get-Process SystemSettings, notepad, explorer -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep 4; $ap = Prive 'Nacre'; Dire "mémoire de Nacre : $ap Mo, contre $avant Mo pour Windows"; Voir 'plus légère que Windows' ($ap -gt 0 -and $ap -lt $avant)

# ── Pannes ──
$i = { $q = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Nacre.Noyau', $rien), [ref]$q); $q }
$a = & $i; Stop-Process -Id $a -Force; Voir "relancée après un plantage" (Attendre { $z = & $i; $z -and $z -ne $a } 10); Start-Sleep 3; Voir 'barre revenue' (Visible 'Barre Nacre')
foreach ($k in 1, 2) { $a = & $i; if ($a) { Stop-Process -Id $a -Force }; Start-Sleep 5 }
Voir 'trois plantages : Windows revient' (Attendre { Get-Process explorer -ErrorAction SilentlyContinue } 15); Voir 'ouverture de session rendue à Windows' (-not (Get-ItemProperty $logon -ErrorAction SilentlyContinue).Shell); Start-Sleep 8; Image '10-windows'
$q = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Shell_TrayWnd', $rien), [ref]$q); Voir "l'explorateur retrouve sa barre" ((Get-Process -Id $q -ErrorAction SilentlyContinue).Name -eq 'explorer')
Start-Process $pose '--poser' -Wait; $p = Start-Process $pose '--nacre' -PassThru; [void]$p.WaitForExit(40000); Start-Sleep 3; Voir 'seconde bascule' (Visible 'Barre Nacre'); $p = Start-Process $pose '--windows' -PassThru; [void]$p.WaitForExit(40000); Voir 'retour demandé à Windows' ((Get-Process explorer -ErrorAction SilentlyContinue) -and -not (Visible 'Barre Nacre'))
Copy-Item "$env:LOCALAPPDATA\Nacre\journal.txt" $dos -ErrorAction SilentlyContinue
Start-Process $pose '--retirer-tout' -Wait; Voir 'désinstallation : fichiers effacés' (Attendre { -not (Test-Path $pose) -and -not (Test-Path "$env:LOCALAPPDATA\Nacre") } 15); Voir 'désinstallation : registre rendu' (-not (Get-ItemProperty $logon -ErrorAction SilentlyContinue).Shell -and -not (Test-Path 'HKCU:\Software\Nacre') -and -not (Test-Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Nacre'))
 Dire "$script:rate échec(s)"; $lignes | Set-Content "$dos\resultat.txt" -Encoding utf8; Get-Content "$dos\journal.txt"
if ($script:rate) { exit 1 }
exit 0
