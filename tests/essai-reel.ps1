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
function Dire($t) { $lignes.Add($t); Write-Host $t }
function Voir($nom, $ok, $detail = '') { if ($ok) { Dire "OK    $nom $detail" } else { $script:rate++; Dire "RATE  $nom $detail"; Write-Host "::error::$nom | $detail" } }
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

function Couleurs { $k = 'HKCU:\Software\Microsoft\Windows\DWM', 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Accent', 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize'; ($k | ForEach-Object { $p = Get-ItemProperty $_ -ErrorAction SilentlyContinue; foreach ($n in 'AccentColor', 'ColorizationColor', 'ColorizationAfterglow', 'AccentColorMenu', 'StartColorMenu', 'AccentPalette', 'AppsUseLightTheme', 'SystemUsesLightTheme') { "$n=$($p.$n)" } }) -join ';' }
$coul = Couleurs
# Accès aux notifications : coupé par défaut sur la machine d'essai, permis comme sur un Windows 11 ordinaire
foreach ($k in 'HKLM:', 'HKCU:') { $c = "$k\SOFTWARE\Microsoft\Windows\CurrentVersion\CapabilityAccessManager\ConsentStore\userNotificationListener"; Dire "INFO  notifications $k $((Get-ItemProperty $c -ErrorAction SilentlyContinue).Value)"; foreach ($x in $c, "$c\NonPackaged") { New-Item $x -Force -ErrorAction SilentlyContinue | Out-Null; Set-ItemProperty $x Value Allow -ErrorAction SilentlyContinue } }

# ── Installation ──
$p = Start-Process $exe '--photo', "$dos\photos", '--essai' -PassThru; if (-not $p.WaitForExit(60000)) { $p.Kill() }
Start-Process $exe '--catalogue' -Wait; $p = Start-Process $exe '--poser' -PassThru -Wait
Voir 'installation' ($p.ExitCode -eq 0 -and (Test-Path $pose)); Voir 'ouverture de session confiée à Nacre' ((Get-ItemProperty $logon -ErrorAction SilentlyContinue).Shell -like '*Nacre.exe*--garde')
$ini = "$env:LOCALAPPDATA\Nacre\reglages.ini"; $ids = Get-Content "$env:LOCALAPPDATA\Nacre\catalogue.txt" -Encoding utf8 | ForEach-Object { ($_ -split "`t")[1] } | Where-Object { $_ } | Select-Object -First 4; $l0 = @(Get-Content $ini -Encoding utf8 -ErrorAction SilentlyContinue | Where-Object { $_ -notlike 'epingle=*' }) + ($ids | ForEach-Object { "epingle=$_" }); [IO.File]::WriteAllLines($ini, $l0); Dire "INFO  épinglées : $($ids -join ', ')"
$p = Start-Process $pose '--nacre' -PassThru; [void]$p.WaitForExit(40000); Voir 'bascule' ($p.ExitCode -eq 0)
Start-Sleep 6; Image '1-nacre'
Voir "explorateur fermé" (-not (Get-Process explorer -ErrorAction SilentlyContinue))
$q = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Shell_TrayWnd', $rien), [ref]$q); Voir 'barre tenue par Nacre' ((Get-Process -Id $q -ErrorAction SilentlyContinue).Name -eq 'Nacre')
[void][U]::GetWindowThreadProcessId([U]::GetShellWindow(), [ref]$q); Voir 'bureau tenu par Nacre' ((Get-Process -Id $q -ErrorAction SilentlyContinue).Name -eq 'Nacre' -and [U]::FindWindowW('Nacre.Bureau', $rien) -ne [IntPtr]::Zero); Voir 'barre visible' (Visible 'Barre Nacre')

# ── Usage ──
Touches 0x5B; Voir 'touche Windows ouvre le menu' (Attendre { Visible 'Menu Nacre' } 4); Start-Sleep 2; Image '2-menu'
[Windows.Forms.SendKeys]::SendWait('calc'); Start-Sleep 1; Image '3-recherche'; [Windows.Forms.SendKeys]::SendWait('{ESC}{ESC}'); Voir 'Échap ferme le menu' (Attendre { -not (Visible 'Menu Nacre') } 3)
# la même touche ouvre et referme, appuyée brièvement ou plus longtemps, et sans rouvrir juste après
function Fenetre($ms) { [U]::keybd_event(0x5B, 0x5B, 1, [UIntPtr]::Zero); Start-Sleep -Milliseconds $ms; [U]::keybd_event(0x5B, 0x5B, 3, [UIntPtr]::Zero) }
foreach ($ms in 30, 120, 350) { Fenetre $ms; Voir "touche Windows ($ms ms) : ouvre" (Attendre { Visible 'Menu Nacre' } 4); Start-Sleep 1; Fenetre $ms; Start-Sleep -Milliseconds 900; Voir "touche Windows ($ms ms) : referme" (-not (Visible 'Menu Nacre')); if (Visible 'Menu Nacre') { Touches 0x1B; Start-Sleep 1 } }
Touches 0x5B; [void](Attendre { Visible 'Menu Nacre' } 4); Start-Sleep 1; [Windows.Forms.SendKeys]::SendWait('character map'); Start-Sleep 1; [Windows.Forms.SendKeys]::SendWait('{ENTER}'); Voir 'le menu lance une app' (Attendre { Get-Process charmap -ErrorAction SilentlyContinue } 10); Get-Process charmap -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Process notepad; $n = Attendre { Get-Process notepad -ErrorAction SilentlyContinue | Where-Object MainWindowHandle } 10; Start-Sleep 1; $h = (Get-Process notepad | Where-Object MainWindowHandle | Select-Object -First 1).MainWindowHandle; Voir "ouverture d'une app" ($n -and $h)
(New-Object -ComObject WScript.Shell).AppActivate((Get-Process notepad | Select-Object -First 1).Id) | Out-Null; Start-Sleep 1; Dire "INFO  Bloc-notes devant : $([U]::GetForegroundWindow() -eq $h)"; $r = New-Object U+R; Touches 0x5B, 0x25; Start-Sleep 1; [void][U]::GetWindowRect($h, [ref]$r); $l = [Windows.Forms.Screen]::PrimaryScreen.Bounds; Voir 'Win + gauche range la fenêtre' ([math]::Abs($r.Ri - $l.Width / 2) -lt 16) "$($r.L),$($r.T),$($r.Ri),$($r.B)"
Voir 'place gardée pour la barre' ([Windows.Forms.SystemInformation]::WorkingArea.Height -lt $l.Height) "$([Windows.Forms.SystemInformation]::WorkingArea)"
Touches 0x5B, 0x44; Start-Sleep 1; Image '4-bureau'; Touches 0x5B, 0x44; Start-Sleep 1; Touches 0x5B, 0x41; Start-Sleep 2; Image '5-volet'; Voir 'Win + A ouvre le centre de contrôle' (Visible 'Nacre'); Touches 0x1B; Touches 0x5B, 0x4E; Start-Sleep 2; Image '6-calendrier'; Touches 0x1B
$f = [Windows.Forms.Form]::new(); $id = New-Object U+NID; $id.cb = [Runtime.InteropServices.Marshal]::SizeOf($id); $id.h = $f.Handle; $id.id = 7; $id.fl = 7; $id.cbm = 0x8001; $id.ic = [U]::LoadIconW([IntPtr]::Zero, [IntPtr]32516); $id.tip = 'Essai'
Voir 'icône de notification acceptée' ([U]::Shell_NotifyIconW(0, [ref]$id)); $id.fl = 16; $id.info = 'Le message arrive bien.'; $id.titre = 'Essai'; Voir 'bulle acceptée' ([U]::Shell_NotifyIconW(1, [ref]$id)); Start-Sleep 1; Image '7-avis'; Voir 'icône retirée' ([U]::Shell_NotifyIconW(2, [ref]$id))

# ── Dossiers, Paramètres, presse-papiers, cadres ──
function Fermer($t) { $h = [U]::FindWindowW('Nacre.Surface', $t); if ($h -ne [IntPtr]::Zero) { [void][U]::PostMessageW($h, 0x10, [IntPtr]::Zero, [IntPtr]::Zero); [void](Attendre { -not (Visible $t) } 4) } }
function Devant($t) { $h = [U]::FindWindowW('Nacre.Surface', $t); [void][U]::SetForegroundWindow($h); Start-Sleep -Milliseconds 500; [U]::GetForegroundWindow() -eq $h }
Touches 0x5B, 0x45; Voir "Win + E ouvre l'explorateur de Nacre" (Attendre { Visible 'Ce PC' } 8); Start-Sleep 1; Image '8-ce-pc'; Fermer 'Ce PC'
$w = "$env:USERPROFILE\essai-nacre"; New-Item -ItemType Directory -Force "$w\source", "$w\arrivee" | Out-Null; 'un' | Set-Content "$w\source\un.txt"; 'deux' | Set-Content "$w\source\deux.txt"
Start-Process explorer.exe "$w\source"; Voir "dossier d'une autre app repris" (Attendre { Visible 'source' } 12); Start-Sleep 1; Voir "la fenêtre de Windows est partie" (Attendre { $x = [U]::FindWindowW('CabinetWClass', $rien); $x -eq [IntPtr]::Zero -or -not [U]::IsWindowVisible($x) } 6); Voir 'Nacre garde la barre' ((Get-Process -Id $(($q = [uint32]0); [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Shell_TrayWnd', $rien), [ref]$q); $q)).Name -eq 'Nacre')
$d = Devant 'source'; Dire "INFO  dossier devant : $d"; Touches 0x11, 0x41; Touches 0x11, 0x43; Start-Sleep 1; Image '8-dossier'; Fermer 'source'
Start-Process $pose '--fichiers', "`"$w\arrivee`""; [void](Attendre { Visible 'arrivee' } 8); [void](Devant 'arrivee'); Touches 0x11, 0x56; Voir 'copier-coller entre dossiers' (Attendre { (Test-Path "$w\arrivee\un.txt") -and (Test-Path "$w\arrivee\deux.txt") } 10); Start-Sleep 1
[void](Devant 'arrivee'); Touches 0x11, 0x10, 0x4E; Start-Sleep 1; [Windows.Forms.SendKeys]::SendWait('photos{ENTER}'); Voir 'nouveau dossier nommé' (Attendre { Test-Path "$w\arrivee\photos" } 6)
[Windows.Forms.SendKeys]::SendWait('un'); Start-Sleep 1; Touches 0x71; Start-Sleep -Milliseconds 400; [Windows.Forms.SendKeys]::SendWait('renomme{ENTER}'); Voir 'renommage' (Attendre { Test-Path "$w\arrivee\renomme.txt" } 6); Start-Sleep 1
Image '8-renomme'; Touches 0x2E; Voir 'suppression vers la corbeille' (Attendre { -not (Test-Path "$w\arrivee\renomme.txt") } 8); Fermer 'arrivee'; Start-Process $pose '--fichiers', 'corbeille'; [void](Attendre { Visible 'Corbeille' } 8); [void](Devant 'Corbeille'); Start-Sleep 1; Touches 0x11, 0x41; Image '8-corbeille'; Touches 0x0D; Voir 'restauration depuis la corbeille' (Attendre { Test-Path "$w\arrivee\renomme.txt" } 8); Fermer 'Corbeille'
"$w\source\un.txt" | Set-Content "$w\liste.txt" -Encoding utf8NoBOM; Start-Process $pose '--menu', "`"$w\liste.txt`"", '300', '200'; Voir 'clic droit dessiné par Nacre' (Attendre { Visible 'Petit menu Nacre' } 10); Start-Sleep 1; Image '8-clic-droit'; Touches 0x1B
Start-Process $pose '--proprietes', "`"$w\source\un.txt`""; Voir 'propriétés' (Attendre { Visible 'Propriétés Nacre' } 6); Start-Sleep 1; Image '8-proprietes'; Fermer 'Propriétés Nacre'
Start-Process $pose '--ouvrir', 'ms-settings:display'; Voir 'Paramètres de Nacre' (Attendre { Visible 'Paramètres' } 8); Start-Sleep 2; Image '9-parametres'; Start-Process $pose '--ouvrir', 'ms-settings:appsfeatures'; Start-Sleep 3; Image '9-applications'; Voir 'une seule fenêtre de Paramètres' (@(Get-CimInstance Win32_Process -Filter "Name='Nacre.exe'" | Where-Object CommandLine -match 'ms-settings').Count -eq 1); Fermer 'Paramètres'
$rates = 0; foreach ($i in 0..5) { Fermer 'Paramètres'; Start-Sleep -Milliseconds (40 * $i); Touches 0x5B, 0x46; if (-not (Attendre { Visible 'Paramètres' } 5)) { $rates++; Touches 0x5B, 0x46; [void](Attendre { Visible 'Paramètres' } 5) }; Start-Sleep 1 }; Voir 'Paramètres rouverts juste après leur fermeture, 6 fois' ($rates -eq 0) "$rates raté(s)"
Fermer 'Paramètres'; Touches 0x5B, 0x46; Voir 'Win + F ouvre les suggestions' (Attendre { Visible 'Paramètres' } 8); Start-Sleep 2; Image '9-suggestions'; Fermer 'Paramètres'
Touches 0x11, 0x10, 0x1B; Voir 'Ctrl + Maj + Échap ouvre les tâches de Nacre' ((Attendre { Visible 'Tâches' } 8) -and -not (Get-Process Taskmgr -ErrorAction SilentlyContinue)); Start-Sleep 4; Image '9-taches'; Fermer 'Tâches'; Touches 0x5B, 0x50; Voir 'Win + P ouvre la projection de Nacre' ((Attendre { Visible 'Projeter' } 8) -and -not (Visible 'Menu Nacre') -and -not (Get-Process DisplaySwitch -ErrorAction SilentlyContinue)); Start-Sleep 1; Image '9-projeter'; Touches 0x1B; [void](Attendre { -not (Visible 'Projeter') } 4)
Voir 'le compte est habillé' (Attendre { "$((Get-ItemProperty 'HKCU:\Software\Nacre\Habits' -ErrorAction SilentlyContinue).icones)" -like '1/*' } 20)
Start-Process $pose '--ouvrir', 'control.exe'; Start-Sleep 7; Image '9-panneau'; $x = [U]::FindWindowW('CabinetWClass', $rien); Voir 'le panneau classique reste ouvert' ($x -ne [IntPtr]::Zero -and [U]::IsWindowVisible($x)); [void][U]::PostMessageW($x, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)
$fe = [Windows.Forms.Form]::new(); $fe.Text = 'App'; $fe.StartPosition = 'Manual'; $fe.Left = 100; $fe.Top = 80; $fe.Width = 600; $fe.Height = 300; $zt = [Windows.Forms.TextBox]::new(); $zt.Multiline = $true; $zt.Dock = 'Fill'; $fe.Controls.Add($zt); $fe.Show(); $fe.Activate(); [void]$zt.Focus()
function Pomper($ms) { $t = (Get-Date).AddMilliseconds($ms); while ((Get-Date) -lt $t) { [Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 20 } }
Pomper 2000; Image '9-cadre'; $bm = [Drawing.Bitmap]::new("$dos\9-cadre.png"); $px = $bm.GetPixel(400, 95); $bm.Dispose(); Voir 'cadre Nacre sur une autre app' ($px.R -lt 30 -and $px.G -lt 30 -and $px.B -lt 40) "$($px.R),$($px.G),$($px.B)"
[Windows.Forms.Clipboard]::SetText('premier'); Pomper 700; [Windows.Forms.Clipboard]::SetText('second'); Pomper 700; [void][U]::SetForegroundWindow($fe.Handle); [void]$zt.Focus(); Pomper 300; Touches 0x5B, 0x56; Pomper 1500; Voir 'Win + V ouvre le presse-papiers' (Visible 'Presse-papiers Nacre'); Image '9-presse'; Touches 0x28; Touches 0x0D; Pomper 1200; Voir 'coller depuis le presse-papiers' ($zt.Text -eq 'premier') "« $($zt.Text) »"
[void][U]::SetForegroundWindow($fe.Handle); Touches 0x5B, 0xBE; Pomper 1500; Voir 'Win + point ouvre les emojis' (Visible 'Emojis Nacre'); [Windows.Forms.SendKeys]::SendWait('feu'); Pomper 600; Image '9-emojis'; Touches 0x0D; Pomper 1200; Voir 'emoji écrit' ($zt.Text -match [char]::ConvertFromUtf32(0x1F525)) "« $($zt.Text) »"; $fe.Close(); $fe.Dispose()
$acc = 'HKCU:\Software\Microsoft\Windows\DWM'; Voir "couleur d'accent posée" (Test-Path 'HKCU:\Software\Nacre\Avant')
Get-Process SystemSettings, notepad, explorer -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep 4; $ap = Prive 'Nacre'; Get-CimInstance Win32_Process -Filter "Name='Nacre.exe'" | ForEach-Object { Dire "INFO  $([math]::Round($_.PrivatePageCount / 1MB, 1)) Mo : $($_.CommandLine -replace '^.*?Nacre.exe"?\s*', '')" }; Dire "mémoire de Nacre : $ap Mo, contre $avant Mo pour Windows"; Voir 'plus légère que Windows' ($ap -gt 0 -and $ap -lt $avant)

# ── Dossiers d'icônes ──
$bur = [Environment]::GetFolderPath('Desktop'); $don = "$env:LOCALAPPDATA\Nacre"
function Aller($x, $y) { [void][U]::SetCursorPos($x, $y); [U]::mouse_event(1, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 15 }
function Bouton($f) { [U]::mouse_event($f, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 60 }
function Clic($x, $y, $droit) { Aller $x $y; Start-Sleep -Milliseconds 120; if ($droit) { Bouton 8; Bouton 16 } else { Bouton 2; Bouton 4 } }
function Glisser($a, $b, $photo) { Aller $a[0] $a[1]; Start-Sleep -Milliseconds 150; Bouton 2; foreach ($i in 1..24) { Aller ([int]($a[0] + ($b[0] - $a[0]) * $i / 24)) ([int]($a[1] + ($b[1] - $a[1]) * $i / 24)) }; foreach ($i in 1..30) { Aller ($b[0] + $i % 2) $b[1]; Start-Sleep -Milliseconds 15 }; if ($photo) { Image $photo }; Bouton 4; Start-Sleep -Milliseconds 700 }
function Ou($n) { $l = Get-Content "$don\bureau.txt" -Encoding utf8 | Where-Object { ($_ -split "`t")[0] -like "*$n" } | Select-Object -Last 1; if (-not $l) { return $null }; $c = $l -split "`t"; , @((10 + [int]$c[2] * 96 + 48), (10 + [int]$c[3] * 104 + 32)) }
function Dossiers($lieu) { $r = @(); foreach ($l in Get-Content "$don\pochettes.txt" -Encoding utf8 -ErrorAction SilentlyContinue) { $c = $l -split "`t"; if ($c[0] -eq 'P') { $r += [pscustomobject]@{ id = $c[1]; lieu = $c[2]; nom = $c[5]; cles = [Collections.Generic.List[string]]::new() } } elseif ($r.Count) { $r[-1].cles.Add($c[1]) } }; @($r | Where-Object lieu -eq $lieu) }
$sp = [U]::FindWindowW('#32770', 'System Properties'); if ($sp -ne [IntPtr]::Zero) { $q = [uint32]0; [void][U]::GetWindowThreadProcessId($sp, [ref]$q); Dire "INFO  avis de $((Get-Process -Id $q).Name) fermé"; Stop-Process -Id $q -Force }   # avis du PC d'essai, au milieu du chemin
Touches 0x5B, 0x44; Start-Sleep 1; foreach ($n in 'alpha.txt', 'beta.txt', 'gamma.txt', 'delta.pdf', 'photo1.png', 'photo2.png') { 'x' | Set-Content "$bur\$n" }; Start-Sleep 2; Image '20-avant'
Glisser (Ou 'alpha.txt') (Ou 'beta.txt') '21-forme'; $d = Dossiers 'b'; Voir "une icône posée sur une autre fait un dossier" ($d.Count -eq 1 -and $d[0].cles.Count -eq 2) "$($d.Count) dossier, « $($d[0].nom) »"; Voir 'aucun fichier déplacé' ((Test-Path "$bur\alpha.txt") -and (Test-Path "$bur\beta.txt"))
Glisser (Ou 'gamma.txt') (Ou $d[0].id); $d = Dossiers 'b'; Voir 'une troisième icône y entre' ($d[0].cles.Count -eq 3)
Glisser (Ou $d[0].id) @(538, 344); $o = Ou $d[0].id; Voir 'le dossier se déplace' ($o[0] -eq 538) "$o"
Clic $o[0] $o[1]; Voir 'un clic ouvre le dossier' (Attendre { Visible 'Dossier Nacre' } 3); Start-Sleep 1; Image '22-ouvert'
Touches 0x71; Start-Sleep -Milliseconds 300; [Windows.Forms.SendKeys]::SendWait('Mes textes{ENTER}'); Start-Sleep 1; Voir 'renommé' ((Dossiers 'b')[0].nom -eq 'Mes textes') "« $((Dossiers 'b')[0].nom) »"
$n0 = (Dossiers 'b')[0].cles.Count; $pr = $o[0] - 50; Glisser @($pr, ($o[1] - 40)) @(826, 552) '23-sortir'; $d = Dossiers 'b'; Voir 'une icône tirée dehors sort du dossier' ($n0 -eq 3 -and $d.Count -eq 1 -and $d[0].cles.Count -eq 2) "$($d[0].cles.Count) dedans"; $g = @('alpha.txt', 'beta.txt', 'gamma.txt' | Where-Object { $x = Ou $_; $x -and $x[0] -eq 826 }); Voir 'elle se pose où on la lâche' ($g.Count -eq 1) "$g"
Voir 'panneau refermé' (Attendre { -not (Visible 'Dossier Nacre') } 3); $a = Ou 'photo1.png'; $b = Ou 'photo2.png'; Clic $a[0] $a[1]; [U]::keybd_event(0x11, 0, 0, [UIntPtr]::Zero); Clic $b[0] $b[1]; Touches 0x47; [U]::keybd_event(0x11, 0, 2, [UIntPtr]::Zero); Start-Sleep 1; $d = Dossiers 'b'; Voir 'Ctrl + G regroupe la sélection' ($d.Count -eq 2 -and $d[1].nom -eq 'Images') "« $($d[1].nom) »"
$o = Ou $d[0].id; Clic $o[0] $o[1] $true; Voir 'clic droit sur un dossier' (Attendre { Visible 'Petit menu Nacre' } 3); Start-Sleep 1; Image '24-menu'; foreach ($i in 1..5) { Touches 0x28 }; Touches 0x0D; Start-Sleep 1; Image '25-grand'; Voir 'grand format' ([bool](Get-Content "$don\pochettes.txt" -Encoding utf8 | Where-Object { $_ -match "^P`t$($d[0].id)`tb`t\d`t1`t" }))
$avantR = Get-Content "$don\pochettes.txt" -Raw; Clic 700 660 $true; [void](Attendre { Visible 'Petit menu Nacre' } 3); foreach ($i in 1..4) { Touches 0x28 }; Touches 0x0D; Voir 'rangement par genre' (Attendre { @(Dossiers 'b' | Where-Object nom -in 'Applications', 'Internet', 'Développement', 'Documents').Count -ge 1 } 10) "$((Dossiers 'b').nom -join ', ')"; Start-Sleep 2; Image '26-range'
Clic 700 660 $true; [void](Attendre { Visible 'Petit menu Nacre' } 3); foreach ($i in 1..5) { Touches 0x28 }; Touches 0x0D; Start-Sleep 1; Voir 'rangement annulé' ((Get-Content "$don\pochettes.txt" -Raw) -eq $avantR)
function Barre($i) { $r = [U]::SendMessageW([U]::FindWindowW('Nacre.Surface', 'Barre Nacre'), 0x8008, [IntPtr]$i, [IntPtr]::Zero).ToInt64(); , @([int]($r -band 0xFFFF), [int](($r -shr 16) -band 0xFFFF)) }
# une icône tenue se déplace, les autres s'écartent
function Epingles { @(Get-Content $ini -Encoding utf8 | Where-Object { $_ -like 'epingle=*' }) -join '|' }
$e0 = (Epingles) -split '\|'; $c = (Barre 1)[0] - (Barre 0)[0]; $but = Barre 2; $but[0] += [int]($c * .4); Glisser (Barre 0) $but '26-deplacer'; Voir 'une icône de la barre se déplace vers la droite' ((Epingles) -eq (@($e0[1], $e0[2], $e0[0]) + @($e0 | Select-Object -Skip 3) -join '|')) (Epingles)
$but = Barre 0; $but[0] -= [int]($c * .4); Glisser (Barre 2) $but; Voir 'et revient vers la gauche' ((Epingles) -eq ($e0 -join '|')) (Epingles); Voir 'sans former de dossier' (@(Dossiers 'm').Count -eq 0)
Glisser (Barre 0) (Barre 1) '27-barre'; $m = Dossiers 'm'; Voir 'dossier dans la barre' ($m.Count -eq 1 -and $m[0].cles.Count -eq 2) "$($m[0].cles -join ', ')"; Voir 'il remplace les deux épingles' (@(Get-Content $ini -Encoding utf8 | Where-Object { $_ -like 'epingle=*' }).Count -eq 3)
$x = Barre 0; Clic $x[0] $x[1]; Voir "il s'ouvre au-dessus de la barre" (Attendre { Visible 'Dossier Nacre' } 3); Start-Sleep 1; Image '28-barre-ouverte'; Touches 0x1B; Voir 'Échap le referme' (Attendre { -not (Visible 'Dossier Nacre') } 3); Start-Sleep 1; Touches 0x5B, 0x31; Voir "Win + 1 l'ouvre" (Attendre { Visible 'Dossier Nacre' } 3); Touches 0x1B; Start-Sleep 1
Glisser (Barre 2) (Barre 0); $m = Dossiers 'm'; Voir 'une app de plus dans le dossier de la barre' ($m[0].cles.Count -eq 3); Touches 0x5B; [void](Attendre { Visible 'Menu Nacre' } 4); Start-Sleep 2; Image '29-menu'; Touches 0x1B; Touches 0x5B, 0x44
$ap2 = Prive 'Nacre'; Dire "mémoire après les dossiers : $ap2 Mo"

# ── Écran d'arrêt ──
Touches 0x5B; [void](Attendre { Visible 'Menu Nacre' } 4); Start-Sleep 1; $r = New-Object U+R; [void][U]::GetWindowRect([U]::FindWindowW('Nacre.Surface', 'Menu Nacre'), [ref]$r); Clic ($r.Ri - 72) ($r.B - 59); Voir "le bouton du menu ouvre l'écran d'arrêt" (Attendre { Visible 'Arrêt Nacre' } 4); Voir 'le menu se referme' (Attendre { -not (Visible 'Menu Nacre') } 2); Start-Sleep 2; Image '29-arret'
Touches 0x27; Start-Sleep 1; Image '29-arret-2'; Touches 0x1B; Voir 'Échap le quitte' (Attendre { -not (Visible 'Arrêt Nacre') } 3); Start-Sleep 1
Touches 0x5B, 0x58; Voir "Win + X l'ouvre" (Attendre { Visible 'Arrêt Nacre' } 4); Start-Sleep 1; Touches 0x5B; Voir 'la touche Windows le quitte' (Attendre { -not (Visible 'Arrêt Nacre') } 3); Start-Sleep 1; Voir 'sans ouvrir le menu' (-not (Visible 'Menu Nacre')); Dire "mémoire après l'écran d'arrêt : $(Prive 'Nacre') Mo"

# ── Île ──
$don = "$env:LOCALAPPDATA\Nacre"; Voir "pas d'île quand il n'y a rien à dire" (-not (Visible 'Île Nacre'))
Touches 0x5B; [void](Attendre { Visible 'Menu Nacre' } 4); Start-Sleep 1; [Windows.Forms.SendKeys]::SendWait('minuteur 12 s'); Start-Sleep 1; Image '30-minuteur'; [Windows.Forms.SendKeys]::SendWait('{ENTER}')
Voir "l'île montre le minuteur" (Attendre { Visible 'Île Nacre' } 4); Start-Sleep 1; Image '31-ile'; $il = New-Object U+R; $hi = [U]::FindWindowW('Nacre.Surface', 'Île Nacre'); [void][U]::GetWindowRect($hi, [ref]$il); $h0 = $il.B - $il.T; $cx = [int](($il.L + $il.Ri) / 2)
foreach ($k in 1..8) { Aller ($cx - 4 + $k) 1; Start-Sleep -Milliseconds 60 }; Start-Sleep 1; [void][U]::GetWindowRect($hi, [ref]$il); Voir "elle s'ouvre sous la souris" (($il.B - $il.T) -gt $h0 + 100); Image '32-ile-ouverte'
Aller 700 600; Start-Sleep 2; [void][U]::GetWindowRect($hi, [ref]$il); Voir 'elle se referme' (($il.B - $il.T) -eq $h0); Start-Sleep 8; Image '33-fini'; Voir 'fin du minuteur annoncée' (Visible 'Île Nacre'); Voir "puis l'île s'en va" (Attendre { -not (Visible 'Île Nacre') } 14)
Touches 0xAF; Voir "le volume s'affiche dans l'île" (Attendre { Visible 'Île Nacre' } 2); Start-Sleep -Milliseconds 500; Image '34-volume'; Touches 0xAE

# ── Fond d'écran ──
$im = [Drawing.Bitmap]::new(1200, 700); $gr = [Drawing.Graphics]::FromImage($im); $gr.Clear([Drawing.Color]::FromArgb(200, 30, 60)); $im.Save("$w\rouge.png"); $gr.Dispose(); $im.Dispose()
$l1 = @(Get-Content $ini -Encoding utf8 | Where-Object { $_ -notlike 'fond=*' -and $_ -notlike 'fondecran=*' }); ($l1 + "fond=$w\rouge.png") | Set-Content $ini -Encoding utf8NoBOM; [void][U]::PostMessageW([U]::FindWindowW('Nacre.Noyau', 'Nacre'), 0x8015, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep 4; Touches 0x5B, 0x44; Start-Sleep 1; Image '35-fond'; Touches 0x5B, 0x44
$bm = [Drawing.Bitmap]::new("$dos\35-fond.png"); $px = $bm.GetPixel(900, 500); $bm.Dispose(); Voir "image choisie en fond d'écran" ([math]::Abs($px.R - 200) -lt 6 -and [math]::Abs($px.G - 30) -lt 6) "$($px.R),$($px.G),$($px.B)"

# ── Notifications ──
@'
[void][Windows.UI.Notifications.ToastNotificationManager, Windows.UI.Notifications, ContentType = WindowsRuntime]; [void][Windows.Data.Xml.Dom.XmlDocument, Windows.Data.Xml.Dom, ContentType = WindowsRuntime]
$q = '{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}\WindowsPowerShell\v1.0\powershell.exe'; "services : $((Get-Service Wpn* | ForEach-Object { "$($_.Name) $($_.Status)" }) -join ', ') ; réglage : $([Windows.UI.Notifications.ToastNotificationManager]::CreateToastNotifier($q).Setting)"
foreach ($t in $args) { $x = New-Object Windows.Data.Xml.Dom.XmlDocument; $x.LoadXml("<toast><visual><binding template='ToastGeneric'><text>$t</text><text>Corps</text></binding></visual><audio silent='true'/></toast>"); [Windows.UI.Notifications.ToastNotificationManager]::CreateToastNotifier($q).Show((New-Object Windows.UI.Notifications.ToastNotification $x)); Start-Sleep 1 }
"historique : $([Windows.UI.Notifications.ToastNotificationManager]::History.GetHistory($q).Count)"
'@ | Set-Content "$w\avis.ps1" -Encoding utf8BOM
Get-Service WpnService, WpnUserService* -ErrorAction SilentlyContinue | Where-Object Status -ne 'Running' | ForEach-Object { Set-Service $_.Name -StartupType Manual -ErrorAction SilentlyContinue; Start-Service $_.Name -ErrorAction SilentlyContinue }
function Avis { Dire "INFO  $((& powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$w\avis.ps1" @args 2>&1) -join ' | ')"; Start-Sleep 5 }
function Calendrier($photo) { Touches 0x5B, 0x4E; [void](Attendre { Visible 'Calendrier Nacre' } 3); Start-Sleep 1; Image $photo; $r = New-Object U+R; [void][U]::GetWindowRect([U]::FindWindowW('Nacre.Surface', 'Calendrier Nacre'), [ref]$r); $r }
$jr = "$env:LOCALAPPDATA\Nacre\journal.txt"; $r = Calendrier '36-sans-avis'; $vide = $r.B - $r.T; Touches 0x1B; Start-Sleep 1
Avis 'Premiere' 'Deuxieme'; $r = Calendrier '37-avis'; Voir 'les notifications arrivent' (($r.B - $r.T) -gt $vide + 100) "$vide puis $($r.B - $r.T)"
Clic ($r.Ri - 94) ($r.T + 56); Start-Sleep 2; Image '38-tout-efface'; Voir 'tout effacer vide la liste' (Select-String -Path $jr -Pattern 'notifications : \d+ effacées' -Quiet) "$((Select-String -Path $jr -Pattern 'notifications : ').Line | Select-Object -Last 1)"; Touches 0x1B; Start-Sleep 2
$r = Calendrier '39-rouvert'; Voir 'rien ne revient à la réouverture' (($r.B - $r.T) -eq $vide) "$($r.B - $r.T)"; Touches 0x1B; Avis 'Troisieme'; $r = Calendrier '40-nouvelle'; Voir 'seule la nouvelle est là' (($r.B - $r.T) -eq $vide + 124) "$($r.B - $r.T)"; Touches 0x1B; Start-Sleep 1

# ── Pannes ──
$i = { $q = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Nacre.Noyau', $rien), [ref]$q); $q }
$a = & $i; Stop-Process -Id $a -Force; Voir "relancée après un plantage" (Attendre { $z = & $i; $z -and $z -ne $a } 10); Start-Sleep 3; Voir 'barre revenue' (Visible 'Barre Nacre')
foreach ($k in 1, 2) { $a = & $i; if ($a) { Stop-Process -Id $a -Force }; Start-Sleep 5 }
Voir 'trois plantages : Windows revient' (Attendre { Get-Process explorer -ErrorAction SilentlyContinue } 15); Voir 'ouverture de session rendue à Windows' (-not (Get-ItemProperty $logon -ErrorAction SilentlyContinue).Shell); Start-Sleep 8; Image '10-windows'
$q = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Shell_TrayWnd', $rien), [ref]$q); Voir "l'explorateur retrouve sa barre" ((Get-Process -Id $q -ErrorAction SilentlyContinue).Name -eq 'explorer')
Start-Process $pose '--poser' -Wait; $p = Start-Process $pose '--nacre' -PassThru; [void]$p.WaitForExit(40000); Start-Sleep 3; Voir 'seconde bascule' (Visible 'Barre Nacre'); $p = Start-Process $pose '--windows' -PassThru; [void]$p.WaitForExit(40000); Voir 'retour demandé à Windows' ((Get-Process explorer -ErrorAction SilentlyContinue) -and -not (Visible 'Barre Nacre')); $cf = Couleurs; Voir 'couleurs de Windows rendues' ($cf -eq $coul); if ($cf -ne $coul) { Dire "avant $coul"; Dire "après $cf" }
Copy-Item "$env:LOCALAPPDATA\Nacre\journal.txt" $dos -ErrorAction SilentlyContinue
Start-Process $pose '--retirer-tout' -Wait; Voir 'désinstallation : fichiers effacés' (Attendre { -not (Test-Path $pose) -and -not (Test-Path "$env:LOCALAPPDATA\Nacre") } 15); Voir 'désinstallation : registre rendu' (-not (Get-ItemProperty $logon -ErrorAction SilentlyContinue).Shell -and -not (Test-Path 'HKCU:\Software\Nacre') -and -not (Test-Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Nacre'))
 Dire "$script:rate échec(s)"; $lignes | Set-Content "$dos\resultat.txt" -Encoding utf8; Get-Content "$dos\journal.txt"
if ($script:rate) { exit 1 }
exit 0
