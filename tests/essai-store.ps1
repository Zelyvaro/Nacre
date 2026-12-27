# Apps du Store sous Windows 11, réservé à une machine jetable : la vraie Calculatrice, le vrai Store et le Bloc-notes doivent s'ouvrir sous Nacre.
. "$PSScriptRoot\commun.ps1"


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
# cette machine ouvre toute seule une fenêtre « wsl.exe » qui passe devant et ferme le menu en plein essai : un programme muet la remplace
$wsl = 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\wsl.exe'; New-Item $wsl -Force | Out-Null; Set-ItemProperty $wsl Debugger "$env:WINDIR\System32\systray.exe"
Get-Process WWAHost, wsl -ErrorAction SilentlyContinue | Stop-Process -Force
# fausse ouverture de session : l'explorateur croirait devoir lancer les démarrages
$se = (Get-Process -Id $PID).SessionId; Remove-Item "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\SessionInfo\$se\StartupHasBeenRun" -Recurse -Force -ErrorAction SilentlyContinue
Set-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' Temoin "cmd.exe /c echo x>>$dos\demarrages.txt"
function Demarrages { @(Get-Content "$dos\demarrages.txt" -ErrorAction SilentlyContinue).Count }
function Zone { [Windows.Forms.SystemInformation]::WorkingArea.Height }
function Barre { $n = 0; $h = [IntPtr]::Zero; while (($h = [X]::FindWindowExW([IntPtr]::Zero, $h, 'Shell_TrayWnd', $rien)) -ne [IntPtr]::Zero) { $q = [uint32]0; [void][U]::GetWindowThreadProcessId($h, [ref]$q); if ((Get-Process -Id $q).Name -eq 'explorer' -and [U]::IsWindowVisible($h)) { $n++ } }; $n }
function Ouvrir($id) { $p = Start-Process $pose '--ouvrir', "`"shell:AppsFolder\$id`"" -PassThru; [void]$p.WaitForExit(40000) }
Add-Type 'using System; using System.Runtime.InteropServices; public static class X { [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowExW(IntPtr a, IntPtr b, string c, string t); }'

New-Item 'HKCU:\Software\Nacre' -Force | Out-Null; Set-ItemProperty 'HKCU:\Software\Nacre' Trace '1'     # chaque appui sur la touche Windows est noté dans le journal
function Serie($quand) { $rates = 0; foreach ($i in 1..8) { Touches 0x5B; $o = Attendre { Visible 'Menu Nacre' } 3; Start-Sleep -Milliseconds (300 + 90 * $i); Touches 0x5B; Start-Sleep -Milliseconds 1100; if (-not $o -or (Visible 'Menu Nacre')) { $rates++; if (Visible 'Menu Nacre') { Touches 0x1B; Start-Sleep 1 } } }; Voir "la touche Windows, 8 fois de suite ($quand)" ($rates -eq 0) "$rates raté(s)" }
$p = Start-Process $exe '--poser' -PassThru; [void]$p.WaitForExit(30000); Add-Content "$env:LOCALAPPDATA\Nacre\reglages.ini" 'outils=0' -Encoding utf8NoBOM; $p = Start-Process $pose '--nacre' -PassThru; [void]$p.WaitForExit(40000)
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
Serie 'app du Store ouverte'
Ouvrir 'Microsoft.WindowsStore_8wekyb3d8bbwe!App'
Voir "le Microsoft Store s'affiche" (Attendre { [V]::Fen() -match 'ApplicationFrameWindow\[Microsoft Store\] visible À' } 25) ([V]::Fen()); Start-Sleep 4; Image 'store'

Get-Process CalculatorApp, WinStore.App -ErrorAction SilentlyContinue | Stop-Process -Force
Voir "l'explorateur repart une minute après la dernière app" (Attendre { -not (Get-Process explorer -ErrorAction SilentlyContinue) } 85); Start-Sleep 3
Voir "Nacre retrouve la fenêtre du bureau" ($(  $q = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::GetShellWindow(), [ref]$q); (Get-Process -Id $q -ErrorAction SilentlyContinue).Name -eq 'Nacre'))
Voir "la zone de travail n'a pas bougé" ((Zone) -eq $zone) "$(Zone)"
Touches 0x5B; Voir "la touche Windows répond toujours" (Attendre { Visible 'Menu Nacre' } 6); Start-Sleep 1; Touches 0x5B; Start-Sleep 1; Voir "et elle le referme (toujours)" (-not (Visible 'Menu Nacre')); if (Visible 'Menu Nacre') { Touches 0x1B }; Image 'apres'

Serie 'app du Store refermée'
# Nacre occupé pendant l'appui, comme sur un PC qui rame : figé juste avant, réveillé après
Add-Type 'using System; using System.Runtime.InteropServices; public static class G { [DllImport("ntdll.dll")] public static extern int NtSuspendProcess(IntPtr p); [DllImport("ntdll.dll")] public static extern int NtResumeProcess(IntPtr p); }'
function Rame($ms) { $q = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Nacre.Noyau', $rien), [ref]$q); $p = Get-Process -Id $q; [U]::keybd_event(0x5B, 0x5B, 1, [UIntPtr]::Zero); Start-Sleep -Milliseconds 30; [void][G]::NtSuspendProcess($p.Handle); Start-Sleep -Milliseconds 20; [U]::keybd_event(0x5B, 0x5B, 3, [UIntPtr]::Zero); Start-Sleep -Milliseconds $ms; [void][G]::NtResumeProcess($p.Handle); Start-Sleep -Milliseconds 1200 }
function Occupe($quand) { foreach ($ms in 150, 450, 900, 1400) { Rame $ms; $o = Visible 'Menu Nacre'; if (-not $o) { Touches 0x5B; Start-Sleep 1 }; Rame $ms; $f = -not (Visible 'Menu Nacre'); if (-not $f) { Touches 0x1B; Start-Sleep 1 }; Voir "Nacre occupé $ms ms, $quand : la touche ouvre et referme" ($o -and $f) "ouvre $o, referme $f" } }
Occupe 'après une app du Store'
# Nacre relancé, comme après une mise à jour : la touche doit répondre encore
$i = [uint32]0; [void][U]::GetWindowThreadProcessId([U]::FindWindowW('Nacre.Surface', 'Barre Nacre'), [ref]$i); Stop-Process -Id $i -Force; Start-Sleep 2; Voir "Nacre relancé" (Attendre { Visible 'Barre Nacre' } 12); Start-Sleep 3
Touches 0x5B; Voir "la touche Windows répond après une relance" (Attendre { Visible 'Menu Nacre' } 6); Start-Sleep 1; Touches 0x5B; Start-Sleep 1; Voir "et elle le referme (relance)" (-not (Visible 'Menu Nacre')); if (Visible 'Menu Nacre') { Touches 0x1B }; Start-Sleep 1
Occupe 'après une relance'
# Windows annonce parfois l'appui bien après le relâchement : le menu refermé ne doit pas se rouvrir
Add-Type 'using System.Runtime.InteropServices; public static class S { [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern uint RegisterWindowMessageW(string n); }'
$annonce = [S]::RegisterWindowMessageW('SHELLHOOK')
foreach ($ms in 200, 500, 900) { Touches 0x5B; $o = Attendre { Visible 'Menu Nacre' } 3; Start-Sleep 1; Touches 0x5B; Start-Sleep -Milliseconds $ms; $f = -not (Visible 'Menu Nacre'); [void][U]::PostMessageW([U]::FindWindowW('Nacre.Noyau', $rien), $annonce, [IntPtr]7, [IntPtr]::Zero); Start-Sleep 1; $r = -not (Visible 'Menu Nacre'); if (-not $r) { Touches 0x1B; Start-Sleep 1 }; Start-Sleep 1; Voir "annonce en retard de $ms ms : le menu reste fermé" ($o -and $f -and $r) "ouvre $o, referme $f, reste fermé $r" }
# la toute première ouverture du menu, celle qui charge les icônes, doit se refermer aussi
$rates = 0; foreach ($i in 1..4) { $n = [U]::FindWindowW('Nacre.Noyau', $rien); [void][U]::PostMessageW($n, 0x8014, [IntPtr]78, [IntPtr]::Zero); Start-Sleep 1; [void](Attendre { Visible 'Barre Nacre' } 12); Start-Sleep -Milliseconds (300 * ($i % 6)); Touches 0x5B; $o = Attendre { Visible 'Menu Nacre' } 6; Start-Sleep -Milliseconds (700 + 40 * $i); Touches 0x5B; Start-Sleep -Milliseconds 1300; if (-not $o -or (Visible 'Menu Nacre')) { $rates++; Dire "INFO  $(Get-Date -Format HH:mm:ss) relance $i : ouvert $o, puis $(if (Visible 'Menu Nacre') { 'resté ouvert' } else { 'fermé' }), devant $([U]::GetForegroundWindow() -eq [U]::FindWindowW('Nacre.Surface', 'Menu Nacre'))"; Touches 0x1B; Start-Sleep 1 } }; Voir "première ouverture après relance, 4 fois" ($rates -eq 0) "$rates raté(s)"

Ouvrir 'Microsoft.WindowsCalculator_8wekyb3d8bbwe!App'
Voir "la Calculatrice se rouvre" (Attendre { [V]::Fen() -match 'ApplicationFrameWindow\[Calc[^]]*\] visible À' } 20) ([V]::Fen()); Start-Sleep 2; Image 'calculatrice-2'
Touches 0x5B; Voir "le menu de Nacre aussi" (Attendre { Visible 'Menu Nacre' } 6); Start-Sleep 1; Touches 0x5B; Start-Sleep 1; Voir "et elle le referme (aussi)" (-not (Visible 'Menu Nacre')); if (Visible 'Menu Nacre') { Touches 0x1B }

# ouvertures à froid répétées : l'explorateur vient de démarrer, l'app ne doit pas rester sans fenêtre
foreach ($k in 1..4) {
  Get-Process CalculatorApp -ErrorAction SilentlyContinue | Stop-Process -Force; [void][U]::PostMessageW([X]::FindWindowExW([IntPtr](-3), [IntPtr]::Zero, 'Nacre.Service', $rien), 0x8002, 0, 0); [void](Attendre { -not (Get-Process explorer -ErrorAction SilentlyContinue) } 12); Start-Sleep 2
  $t = [Diagnostics.Stopwatch]::StartNew(); Start-Process $pose '--ouvrir', '"shell:AppsFolder\Microsoft.WindowsCalculator_8wekyb3d8bbwe!App"'
  Voir "ouverture à froid $k" (Attendre { [V]::Fen() -match 'ApplicationFrameWindow\[Calc[^]]*\] visible À' } 20) "$($t.ElapsedMilliseconds) ms"; Start-Sleep 1
}

# un son, une photo : associés à des apps empaquetées
[void][U]::PostMessageW([X]::FindWindowExW([IntPtr](-3), [IntPtr]::Zero, 'Nacre.Service', $rien), 0x8002, 0, 0); Get-Process CalculatorApp -ErrorAction SilentlyContinue | Stop-Process -Force; [void](Attendre { -not (Get-Process explorer -ErrorAction SilentlyContinue) } 12); Start-Sleep 2
$w = "$env:USERPROFILE\Desktop"; Copy-Item "$env:WINDIR\Media\Alarm01.wav" "$w\son.wav"; Start-Process $pose '--ouvrir', "`"$w\son.wav`""
Voir "un fichier son s'ouvre dans le Lecteur multimédia" (Attendre { [V]::Fen() -match 'ApplicationFrameWindow\[[^]]*Media Player\] visible À' } 25) ([V]::Fen()); Start-Sleep 2; Image 'son'; Get-Process Microsoft.Media.Player -ErrorAction SilentlyContinue | Stop-Process -Force
$pr = (Get-Item 'Registry::HKEY_CLASSES_ROOT\.jpg\OpenWithProgids' -ErrorAction SilentlyContinue).Property | Where-Object { (Get-ItemProperty "Registry::HKEY_CLASSES_ROOT\$_\Application" -ErrorAction SilentlyContinue).AppUserModelID -like '*Windows.Photos*' } | Select-Object -First 1
if ($pr) { New-Item 'HKCU:\Software\Classes\.jpg' -Force -Value $pr | Out-Null; Copy-Item (Get-ChildItem "$env:WINDIR\Web\Wallpaper" -Recurse -Filter *.jpg | Select-Object -First 1).FullName "$w\image.jpg"; Start-Process $pose '--ouvrir', "`"$w\image.jpg`""
  Voir "une image s'ouvre dans Photos" (Attendre { Get-Process Photos -ErrorAction SilentlyContinue | Where-Object MainWindowTitle } 25) "$((Get-Process Photos -ErrorAction SilentlyContinue).MainWindowTitle)"; Start-Sleep 3; Image 'photo'; Get-Process Photos -ErrorAction SilentlyContinue | Stop-Process -Force } else { Dire "Photos : pas d'association sur cette machine" }

# Outil Capture d'écran : « Nouveau » doit ouvrir la découpe
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
function Nouveau {
  $p = Get-Process SnippingTool -ErrorAction SilentlyContinue | Select-Object -First 1; if (-not $p) { return $false }
  $f = [Windows.Automation.AutomationElement]::RootElement.FindFirst('Children', [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::ProcessIdProperty, $p.Id)); if (-not $f) { return $false }
  $b = $f.FindFirst('Descendants', [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::AutomationIdProperty, 'NewCaptureButton')); if (-not $b) { return $false }
  $b.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke(); $true
}
function Decoupe { $p = Get-Process SnippingTool -ErrorAction SilentlyContinue | Select-Object -First 1; if (-not $p) { return $false }; $null -ne [Windows.Automation.AutomationElement]::RootElement.FindFirst('Children', [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::NameProperty, 'Snipping Tool Overlay')) }
Ouvrir 'Microsoft.ScreenSketch_8wekyb3d8bbwe!App'; Start-Sleep 4; Voir "le bouton Nouveau est là" (Attendre { Nouveau } 30); $la = Attendre { Decoupe } 5
# la première fois, Windows demande son accord, parfois tard
foreach ($i in 1..4) { if (-not $la) { Touches 0x0D; $la = Attendre { Decoupe } 5 }; if (-not $la) { [void](Nouveau); $la = Attendre { Decoupe } 6 } }
Voir "Nouveau ouvre la découpe" $la; Image 'decoupe'; Touches 0x1B; Start-Sleep 1; Get-Process SnippingTool -ErrorAction SilentlyContinue | Stop-Process -Force

Copy-Item "$env:LOCALAPPDATA\Nacre\journal.txt" "$dos\journal.txt" -ErrorAction SilentlyContinue
Dire "$($script:rate) échec(s)"; if ($script:rate) { exit 1 }
