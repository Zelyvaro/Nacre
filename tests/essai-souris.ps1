# Tout ce qui se fait à la souris, avec de vrais glissers : icônes, dossiers, corbeille, fenêtres. Réservé à une machine jetable.
. "$PSScriptRoot\commun.ps1"
$w = "$env:USERPROFILE\Desktop"; $d = "$env:LOCALAPPDATA\Nacre"; New-Item -ItemType Directory -Force $d | Out-Null; $corb = '::{645FF040-5081-101B-9F08-00AA002F954E}'
function Lien($n) { $s = (New-Object -ComObject WScript.Shell).CreateShortcut("$w\$n.lnk"); $s.TargetPath = "$env:WINDIR\System32\notepad.exe"; $s.Save() }
foreach ($n in 'un', 'deux', 'trois', 'quatre', 'jete') { "x" | Set-Content "$w\$n.txt" }; foreach ($n in 'pa1', 'pa2', 'pa3', 'pb1', 'pb2', 'pb3') { Lien $n }
$t = "`t"; [IO.File]::WriteAllText("$d\pochettes.txt", ("P${t}da${t}b${t}5${t}0${t}Alpha", "$t$w\pa1.lnk", "$t$w\pa2.lnk", "$t$w\pa3.lnk", "P${t}db${t}b${t}3${t}0${t}Beta", "$t$w\pb1.lnk", "$t$w\pb2.lnk", "$t$w\pb3.lnk" -join "`n") + "`n")
$places = [ordered]@{ $corb = '0 0'; "$w\un.txt" = '3 0'; "$w\deux.txt" = '3 1'; "$w\trois.txt" = '4 0'; "$w\quatre.txt" = '4 2'; "$w\jete.txt" = '2 3'; 'pochette:da' = '6 0'; 'pochette:db' = '6 4' }
[IO.File]::WriteAllText("$d\bureau.txt", (($places.Keys | ForEach-Object { "$_`t0`t" + ($places[$_] -replace ' ', "`t") }) -join "`n") + "`n")
function Place($c) { foreach ($l in [IO.File]::ReadAllLines("$d\bureau.txt")) { $x = $l -split "`t"; if ($x[0] -eq $c) { return "$($x[2]) $($x[3])" } }; 'absent' }
function Dans($id) { $la = $false; $v = @(); foreach ($l in [IO.File]::ReadAllLines("$d\pochettes.txt")) { if ($l.StartsWith("P`t")) { $la = $l.StartsWith("P`t$id`t") } elseif ($la -and $l) { $v += [IO.Path]::GetFileNameWithoutExtension($l.Trim()) } }; $v -join ' ' }
function MenuLa { $h = [IntPtr]::Zero; while (($h = [Y]::FindWindowExW([IntPtr]::Zero, $h, 'Nacre.Surface', 'Petit menu Nacre')) -ne [IntPtr]::Zero) { if ([U]::IsWindowVisible($h)) { return $true } }; $false }
function X($c) { 58 + 96 * $c }; function Y_($l) { 41 + 104 * $l }

$p = Start-Process $exe '--poser' -PassThru; [void]$p.WaitForExit(30000); $p = Start-Process $pose '--nacre' -PassThru; [void]$p.WaitForExit(40000)
Voir "Nacre en place" (Attendre { Visible 'Barre Nacre' } 15); Start-Sleep 8; Touches 0x5B, 0x4D; Start-Sleep 2; Image '1-bureau'
Voir "les icônes sont où on les a mises" ((Place "$w\un.txt") -eq '3 0' -and (Place "$w\quatre.txt") -eq '4 2' -and (Place 'pochette:db') -eq '6 4')

# plusieurs icônes tenues ensemble
function Boites { $b = Get-Process SystemProperties* -ErrorAction SilentlyContinue; if ($b) { $b | Stop-Process -Force; Start-Sleep 1; Dire 'boîte de Windows fermée' } }; Boites
Clic (X 3) (Y_ 0); Touche 0x11 0; Clic (X 3) (Y_ 1); Clic (X 4) (Y_ 0); Clic (X 4) (Y_ 2); Touche 0x11 2
Aller (X 3) (Y_ 0); Presser; Aller ((X 5) + 20) ((Y_ 2) + 15); Image '2-groupe-tenu'; Relacher; Image '3-groupe-pose'
$r = 'un', 'deux', 'trois', 'quatre' | ForEach-Object { Place "$w\$_.txt" }; $o = $r[0] -split ' '; $f = $r | ForEach-Object { $q = $_ -split ' '; "$([int]$q[0] - [int]$o[0]) $([int]$q[1] - [int]$o[1])" }; Voir "le groupe garde sa forme" (($f -join ', ') -eq '0 0, 0 1, 1 0, 1 2' -and $r[0] -ne '3 0') ($r -join ', ')
Clic (X 8) (Y_ 3)

# corbeille
Boites
Aller (X 2) (Y_ 3); Presser; Aller (X 0) (Y_ 0); Image '4-corbeille-visee'; Relacher; Voir "du bureau à la corbeille" (Attendre { -not (Test-Path "$w\jete.txt") } 8)
Clic (X 6) (Y_ 0); Start-Sleep 1; Image '5-dossier'; Voir "le dossier s'ouvre" (Visible 'Dossier Nacre')
Aller 584 102; Presser; Aller 400 400; Aller (X 0) (Y_ 0); Image '6-membre-corbeille'; Relacher; Voir "d'un dossier à la corbeille" (Attendre { -not (Test-Path "$w\pa1.lnk") } 8)

# d'un dossier à un autre
Boites
$pb = (Place 'pochette:db') -split ' '; Clic (X 6) (Y_ 0); Start-Sleep 1; Aller 584 102; Presser; Aller 400 400; Aller (X ([int]$pb[0])) (Y_ ([int]$pb[1])); Image '7-vers-autre'; Relacher
Voir "d'un dossier à un autre" (Attendre { (Dans 'db') -eq 'pb1 pb2 pb3 pa2' } 5) (Dans 'db')

Boites
# clic droit dans un dossier : toutes les options, puis supprimer
Clic (X ([int]$pb[0])) (Y_ ([int]$pb[1])); Start-Sleep 1; Image '8-beta'; $h = [U]::FindWindowW('Nacre.Surface', 'Dossier Nacre'); $z = [U+R]::new(); [void][U]::GetWindowRect($h, [ref]$z); Dire "panneau $($z.L),$($z.T) $($z.Ri),$($z.B)"
$cy = [math]::Max(10, [math]::Min((Y_ ([int]$pb[1])) - 141, 768 - 48 - 14 - 282)); $ix = (X ([int]$pb[0])) - 50; Droit $ix ($cy + 92); Voir "le menu complet s'ouvre" (Attendre { MenuLa } 8); Start-Sleep 1; Image '9-menu-complet'
Voir "le dossier reste ouvert derrière" (Visible 'Dossier Nacre'); Touches 0x1B; Start-Sleep 1
if (-not (Visible 'Dossier Nacre')) { Clic (X ([int]$pb[0])) (Y_ ([int]$pb[1])); Start-Sleep 1 }; $n0 = @(Get-ChildItem $w -Filter 'p*.lnk').Count; Aller $ix ($cy + 92); Touches 0x2E; Voir "Suppr dans un dossier jette le raccourci" (Attendre { @(Get-ChildItem $w -Filter 'p*.lnk').Count -eq $n0 - 1 } 8) "$n0 puis $(@(Get-ChildItem $w -Filter 'p*.lnk').Count)"; Touches 0x1B; Start-Sleep 1

# menu Démarrer : clic droit, raccourci, emplacement
$id = (Get-Content "$d\catalogue.txt" -Encoding utf8 | Where-Object { $_ -match 'charmap|mspaint|wordpad|cleanmgr|dfrgui|notepad' } | Select-Object -First 1) -split "`t"; Dire "app d'essai : $($id -join ' | ')"
Touches 0x5B; [void](Attendre { Visible 'Menu Nacre' } 6); Start-Sleep 1; [Windows.Forms.SendKeys]::SendWait($id[0].Substring(0, 5)); Start-Sleep 1; $h = [U]::FindWindowW('Nacre.Surface', 'Menu Nacre'); [void][U]::GetWindowRect($h, [ref]$z); Droit ($z.L + 200) ($z.T + 145); Voir "clic droit sur un résultat" (Attendre { MenuLa } 8); Start-Sleep 1; Image '10-menu-recherche'; Voir "le menu Démarrer reste ouvert" (Visible 'Menu Nacre'); Touches 0x1B; Start-Sleep 1; Touches 0x1B; Start-Sleep 1
$p = Start-Process $pose '--raccourci', "`"shell:AppsFolder\$($id[1])`"" -PassThru; [void]$p.WaitForExit(15000); Voir "raccourci d'app sur le bureau" (Test-Path "$w\$($id[0]).lnk") "$($id[0])"
Start-Process $pose '--emplacement', "`"shell:AppsFolder\$($id[1])`""; $dos_ = Split-Path (Split-Path $id[2]) -Leaf; Voir "emplacement du fichier" (Attendre { Visible $dos_ } 10) $dos_; Start-Sleep 1; Image '11-emplacement'
$f = "$d\essai.txt"; "shell:AppsFolder\$($id[1])" | Set-Content $f -Encoding utf8; Start-Process $pose '--menu', "`"$f`"", '-32000', '0', '0', 'm0' -Wait; "$w\pb2.lnk" | Set-Content $f -Encoding utf8; Start-Process $pose '--menu', "`"$f`"", '-32000', '0', '0', '"d:pochette:db"' -Wait

# dispositions
Boites
[void][Y]::SystemParametersInfoW(0x25, 1, [IntPtr]::Zero, 0)      # la fenêtre suit la souris, comme sur un vrai PC
Start-Process notepad; [void](Attendre { (Get-Process notepad -ErrorAction SilentlyContinue).MainWindowHandle -gt 0 } 10); $n = (Get-Process notepad | Select-Object -First 1).MainWindowHandle; Start-Process $pose '--fichiers', "`"$env:WINDIR\Web`""; [void](Attendre { Visible 'Web' } 8); Start-Sleep 1
function Etat { $r = [U+R]::new(); [void][U]::GetWindowRect($n, [ref]$r); "$($r.L) $($r.T) $($r.Ri - $r.L) $($r.B - $r.T)" }
function Prendre { [void][Y]::ShowWindow($n, 9); [void][Y]::SetWindowPos($n, [IntPtr]::Zero, 150, 250, 700, 400, 0x40); [void][U]::SetForegroundWindow($n); Start-Sleep 1; Aller 620 266; Presser }
function Pres($a, $b) { $x = $a -split ' '; $y = $b -split ' '; for ($i = 0; $i -lt 4; $i++) { if ([math]::Abs([int]$x[$i] - [int]$y[$i]) -gt 16) { return $false } }; $true }
$za = [Windows.Forms.SystemInformation]::WorkingArea; $mi = [int]($za.Width / 2)
Prendre; Aller 512 1; Start-Sleep 1; Voir "les plans descendent" (Visible 'Dispositions Nacre'); Image '12-plans'; Relacher 1500; Voir "lâchée tout en haut : plein écran" ([Y]::IsZoomed($n)) (Etat)
Prendre; Aller 512 1; Start-Sleep -Milliseconds 400; Aller 295 60; Image '13-plan-vise'; Relacher 1500; Voir "moitié d'écran" ((Pres (Etat) "0 0 $mi $($za.Height)") -or (Pres (Etat) "$mi 0 $mi $($za.Height)")) (Etat); Voir "les autres fenêtres sont proposées" (Visible 'Suite Nacre'); Image '14-suite'
[U]::keybd_event(0x1B, 1, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 5; [U]::keybd_event(0x1B, 1, 2, [UIntPtr]::Zero); Start-Sleep 1; Voir "Échap les referme, même effleurée" (-not (Visible 'Suite Nacre'))
$av = 700; [void][U]::SetForegroundWindow($n); Start-Sleep 1; $e = (Etat) -split ' '; Aller ([int]$e[0] + 250) 14; Presser; Aller 480 300; Relacher 1200; Voir "reprise, elle retrouve sa taille" ([math]::Abs([int]((Etat) -split ' ')[2] - $av) -lt 12) (Etat)
Prendre; Aller 0 380; Image '15-bord'; Relacher 1500; Voir "bord gauche : moitié gauche" (Pres (Etat) "0 0 $mi $($za.Height)") (Etat); Touches 0x1B
[void][Y]::SystemParametersInfoW(0x25, 0, [IntPtr]::Zero, 0); Prendre; Aller 512 1; Start-Sleep 1; Voir "les plans descendent, contour seul" (Visible 'Dispositions Nacre'); Aller ($za.Width - 1) 380; Image '16-contour'; Relacher 1500; Voir "bord droit, contour seul" (Pres (Etat) "$mi 0 $mi $($za.Height)") (Etat); Touches 0x1B; [void][Y]::SystemParametersInfoW(0x25, 1, [IntPtr]::Zero, 0)
Prendre; Aller 512 1; Aller 512 420; Voir "les plans remontent quand on s'éloigne" (Attendre { -not (Visible 'Dispositions Nacre') } 3); Touches 0x1B; Relacher
Voir "Nacre toujours en place" (Visible 'Barre Nacre'); Get-Process Nacre | ForEach-Object { Dire "$([math]::Round($_.PrivateMemorySize64 / 1MB, 1)) Mo : $((Get-CimInstance Win32_Process -Filter "ProcessId=$($_.Id)").CommandLine -replace '^\S+ ')" }

Copy-Item "$d\journal.txt" "$dos\journal.txt" -ErrorAction SilentlyContinue; Copy-Item "$d\bureau.txt", "$d\pochettes.txt" $dos -ErrorAction SilentlyContinue
Dire "$($script:rate) échec(s)"; if ($script:rate) { exit 1 }
