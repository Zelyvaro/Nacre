# L'habillage de tout Windows, réservé à une machine jetable : police, icônes, sons, verrouillage. Tout doit être posé, puis rendu à l'identique.
. "$PSScriptRoot\commun.ps1"
$exe = (Resolve-Path dist\Nacre-Setup.exe).Path; $fonts = 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Fonts'; $expl = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer'
Add-Type @"
using System; using System.Runtime.InteropServices; using System.Text;
public static class H {
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct LF { public int h, w, e, o, p; public byte i, u, s, c, op, cp, q, pf; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string n; }
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct M { public int cb, bw, sw, sh, cw, ch; public LF cap; public int scw, sch; public LF scap; public int mw, mh; public LF menu, st, msg; public int pb; }
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool SystemParametersInfoW(int a, int b, ref M m, int f);
  [DllImport("gdi32.dll", CharSet = CharSet.Unicode)] public static extern int AddFontResourceW(string f);
  [DllImport("gdi32.dll", CharSet = CharSet.Unicode)] public static extern bool RemoveFontResourceW(string f);
  public static string Police() { var m = new M(); m.cb = Marshal.SizeOf(m); SystemParametersInfoW(0x29, m.cb, ref m, 0); return m.msg.n + "/" + m.cap.n + "/" + m.menu.n; }
}
"@
# ce que Windows montre vraiment, demandé dans un processus neuf : couleurs des icônes, largeur d'un texte en Segoe UI
@'
Add-Type -AssemblyName System.Drawing; Add-Type 'using System; using System.Runtime.InteropServices; public static class S { [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct I { public IntPtr h; public int i; public uint a; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string n; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 80)] public string t; } [DllImport("shell32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SHGetFileInfoW(string p, uint a, ref I i, int c, uint f); }'
foreach ($c in "$env:TEMP\dossier-neuf", 'C:\') { [void](New-Item -ItemType Directory -Force "$env:TEMP\dossier-neuf"); $i = New-Object S+I; [void][S]::SHGetFileInfoW($c, 0, [ref]$i, [Runtime.InteropServices.Marshal]::SizeOf($i), 0x100); $b = [Drawing.Icon]::FromHandle($i.h).ToBitmap(); $r = $g = $v = $n = 0; foreach ($y in 0..($b.Height - 1)) { foreach ($x in 0..($b.Width - 1)) { $p = $b.GetPixel($x, $y); if ($p.A -gt 200) { $r += $p.R; $g += $p.G; $v += $p.B; $n++ } } }; "$([int]($r / $n)),$([int]($g / $n)),$([int]($v / $n))" }
$b = New-Object Drawing.Bitmap 900, 90; $g = [Drawing.Graphics]::FromImage($b); [int]$g.MeasureString('Mémoire, gestion, Rangement 0123', (New-Object Drawing.Font 'Segoe UI', 40)).Width
'@ | Set-Content "$dos\montre.ps1" -Encoding utf8BOM
function Montre { @(& powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$dos\montre.ps1") }
function Lancer_($a) { $p = Start-Process $exe $a -PassThru; if (-not $p.WaitForExit(90000)) { $p.Kill(); return 'trop long' }; $p.ExitCode }
function Etat($cles) { $l = foreach ($c in $cles) { if (Test-Path $c) { @(Get-Item $c) + @(Get-ChildItem $c -Recurse -ErrorAction SilentlyContinue) | ForEach-Object { $k = $_; foreach ($n in $k.GetValueNames()) { "$($k.Name)|$n|$($k.GetValueKind($n))|$($k.GetValue($n, $null, 'DoNotExpandEnvironmentNames') -join ',')" } } } }; $l | Sort-Object }
function Ecarts($a, $b) { @(Compare-Object @($a) @($b) | Select-Object -First 6 | ForEach-Object { "$($_.SideIndicator) $($_.InputObject)" }) -join ' ; ' }
$machine = $fonts, "$expl\Shell Icons", "$expl\FolderDescriptions", "$expl\DriveIcons", 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Authentication\LogonUI\BootAnimation'
$compte = 'HKCU:\Control Panel\Colors', 'HKCU:\AppEvents\Schemes', 'HKCU:\Software\Microsoft\Windows NT\CurrentVersion\Fonts', 'HKCU:\Software\Classes\Folder', 'HKCU:\Software\Classes\Directory', 'HKCU:\Software\Classes\Drive', 'HKCU:\Software\Classes\Applications\Explorer.exe', 'HKCU:\Software\Classes\CLSID\{20D04FE0-3AEA-1069-A2D8-08002B30309D}', 'HKCU:\Software\Classes\CLSID\{645FF040-5081-101B-9F08-00AA002F954E}'
$m0 = Etat $machine; $c0 = Etat $compte; $p0 = [H]::Police()
function Fenetres($nom) { $p = Start-Process control.exe 'main.cpl' -PassThru; Start-Sleep 3; Start-Process explorer.exe 'shell:MyComputerFolder'; Start-Sleep 5; Image $nom; Get-Process rundll32 -ErrorAction SilentlyContinue | Stop-Process -Force; (New-Object -ComObject Shell.Application).Windows() | ForEach-Object { $_.Quit() } }
$v0 = Montre; Dire "INFO  avant : $($v0 -join ' / ')"
Fenetres 'windows-avant'

# le compte
Voir "le compte est habillé" ((Lancer_ '--habits') -eq 0); Copy-Item "$env:LOCALAPPDATA\Nacre\journal.txt" "$dos\journal-habits.txt" -ErrorAction SilentlyContinue; Voir "la police de Windows est celle de Nacre" ([H]::Police() -eq 'Nacre UI/Nacre UI/Nacre UI') ([H]::Police())
$w = (Get-Item 'HKCU:\AppEvents\Schemes\Apps\.Default\SystemAsterisk\.Current').GetValue(''); $ok = $false; try { (New-Object Media.SoundPlayer $w).Load(); $ok = $true } catch {}; Voir "les sons se lisent" $ok $w
$i = "$((Get-Item 'HKCU:\Software\Classes\CLSID\{20D04FE0-3AEA-1069-A2D8-08002B30309D}\DefaultIcon' -ErrorAction SilentlyContinue).GetValue(''))" -replace ',0$'; $ok = $false; try { $x = New-Object Drawing.Icon $i, 48, 48; $ok = $x.Width -eq 48 } catch {}; Voir "les icônes se lisent" $ok $i
$v = "$((Get-ItemProperty 'HKCU:\Software\Nacre\Habits').verrou)"; Voir "l'écran de verrouillage est suivi" ($v -like 'nacre:*') $v
$c1 = Etat $compte; Voir "deuxième passage sans changement" (((Lancer_ '--habits') -eq 0) -and -not (Ecarts $c1 (Etat $compte)))

$vc = Montre; Dire "INFO  compte seul : $($vc -join ' / ')"; Write-Host "::notice::compte seul $($vc -join ' / ')"

# toute la machine
Voir "la machine est habillée" ((Lancer_ '--coeur poser') -eq 0); $m1 = Etat $machine
$f = "$((Get-ItemProperty $fonts).'Segoe UI (TrueType)')"; $c = New-Object Drawing.Text.PrivateFontCollection; $c.AddFontFile("$env:windir\Fonts\$f"); Voir "la police répond au nom de Segoe UI" ($c.Families[0].Name -eq 'Segoe UI') "$f : $($c.Families[0].Name)"
Voir "les cinq graisses sont là" (@(Get-ChildItem "$env:windir\Fonts\nacre-*.ttf").Count -eq 5)
Voir "les fichiers de Windows sont intacts" ((Get-AuthenticodeSignature "$env:windir\System32\imageres.dll").Status -eq 'Valid' -and (Test-Path "$env:windir\Fonts\segoeui.ttf"))
# ce que fera le redémarrage, en avance : la police de Windows laisse sa place
foreach ($n in 'segoeui', 'segoeuib', 'segoeuil', 'segoeuisl', 'seguisb', 'segoeuii', 'segoeuiz') { for ($k = 0; $k -lt 12 -and [H]::RemoveFontResourceW("$env:windir\Fonts\$n.ttf"); $k++) {} }
Get-ChildItem "$env:windir\Fonts\nacre-*.ttf" | ForEach-Object { [void][H]::AddFontResourceW($_.FullName) }
Stop-Process -Name explorer -Force; Start-Sleep 6; if (-not (Get-Process explorer -ErrorAction SilentlyContinue)) { Start-Process explorer.exe; Start-Sleep 5 }
Fenetres 'windows-apres'; $v1 = Montre; Dire "INFO  après : $($v1 -join ' / ')"; Voir "Windows montre le dossier de Nacre" ($v1[0] -ne $v0[0]) "$($v0[0]) puis $($v1[0])"; Voir "Windows montre le disque de Nacre" ($v1[1] -ne $v0[1]) "$($v0[1]) puis $($v1[1])"; Voir "Windows écrit avec la police de Nacre" ($v1[2] -ne $v0[2]) "$($v0[2]) puis $($v1[2])"
Write-Host "::notice::avant $($v0 -join ' / ') ; après $($v1 -join ' / ')"

Copy-Item "$env:LOCALAPPDATA\Nacre\journal.txt" "$dos\journal-coeur.txt" -ErrorAction SilentlyContinue
# tout rendu
Voir "la machine est rendue" ((Lancer_ '--coeur rendre') -eq 0); $e = Ecarts $m0 (Etat $machine); Voir "registre de la machine à l'identique" (-not $e) $e
$p = Start-Process $exe '--retirer-tout' -PassThru; [void]$p.WaitForExit(90000); Start-Sleep 3
$e = Ecarts $c0 (Etat $compte); Voir "registre du compte à l'identique" (-not $e) $e; $v2 = Montre; Voir "les icônes d'origine reviennent" ("$($v2[0..1])" -eq "$($v0[0..1])") ($v2 -join " / "); Voir "la police d'origine revient" ([H]::Police() -eq $p0) ([H]::Police())
Voir "plus rien de Nacre au registre" (-not (Test-Path 'HKCU:\Software\Nacre'))

# les nouvelles fenêtres
$img = (Get-ChildItem "$env:windir\Web\Wallpaper" -Recurse -Filter *.jpg | Select-Object -First 1).FullName; $env:NACRE_DATA = "$env:TEMP\nacre-fenetres"
foreach ($x in @('taches', 'taskmgr.exe', 'Tâches'), @('calculatrice', 'calc.exe', 'Calculatrice'), @('projeter', 'DisplaySwitch.exe', 'Projeter'), @('images', $img, (Split-Path $img -Leaf))) {
  $p = Start-Process $exe '--ouvrir', "`"$($x[1])`"", '--essai' -PassThru; Voir "$($x[2]) s'ouvre" (Attendre { [U]::FindWindowW('Nacre.Surface', $x[2]) -ne [IntPtr]::Zero } 15); Start-Sleep 3; Image $x[0]; $p.Refresh(); "     $([math]::Round($p.PrivateMemorySize64 / 1MB, 1)) Mo"; Stop-Process $p -Force -ErrorAction SilentlyContinue }
$n = Start-Process notepad.exe -PassThru; Start-Sleep 2; Voir "une tâche s'arrête" ((Lancer_ "--arreter $($n.Id)") -eq 0 -and $n.WaitForExit(5000))
Copy-Item "$env:LOCALAPPDATA\Nacre\journal.txt" $dos -ErrorAction SilentlyContinue
Dire "$script:rate échec(s)"; if ($script:rate) { exit 1 }; exit 0
