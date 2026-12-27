# Du bureau à la barre, avec de vrais glissers : réveil, place, dossier, retour, lancement. Réservé à une machine jetable.
. "$PSScriptRoot\commun.ps1"
Add-Type 'using System; using System.Runtime.InteropServices; public static class Z { [StructLayout(LayoutKind.Sequential)] public struct P { public int x, y; } [DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(P p); [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l); }'
$w = "$env:USERPROFILE\Desktop"; $d = "$env:LOCALAPPDATA\Nacre"; New-Item -ItemType Directory -Force $d | Out-Null
$i = 2; $t = foreach ($n in 'Essai1', 'Essai2', 'Essai3', 'Essai4') { $s = (New-Object -ComObject WScript.Shell).CreateShortcut("$w\$n.lnk"); $s.TargetPath = "$env:WINDIR\System32\charmap.exe"; $s.Arguments = $n; $s.Save(); "$w\$n.lnk`t0`t$i`t0"; $i++ }
[IO.File]::WriteAllText("$d\bureau.txt", ($t -join "`n") + "`n")
function X($c) { 58 + 96 * $c }; $H = [Windows.Forms.SystemInformation]::PrimaryMonitorSize.Height; $yb = $H - 30; $haut = 41
function Barre { [U]::FindWindowW('Nacre.Surface', 'Barre Nacre') }
function Icones { $b = Barre; $v = @(); for ($k = 0; $k -lt 40; $k++) { $r = [Z]::SendMessageW($b, 0x8008, [IntPtr]$k, [IntPtr]::Zero).ToInt64(); if (-not $r) { break }; $v += [int]($r -band 0xFFFF) }; , $v }
function Sortie { $p = [Z+P]::new(); $p.x = (Icones)[0]; $p.y = $yb; [Z]::WindowFromPoint($p) -eq (Barre) }
function Epingles { , @([IO.File]::ReadAllLines("$d\reglages.ini") | Where-Object { $_ -like 'epingle=*' } | ForEach-Object { $_.Substring(8) }) }
function Rang($n) { $e = Epingles; for ($k = 0; $k -lt $e.Count; $k++) { if ($e[$k] -like "fichier:*\$n.lnk") { return $k } }; -1 }
function Lieu($n) { foreach ($l in [IO.File]::ReadAllLines("$d\bureau.txt")) { if ($l.StartsWith("$w\$n.lnk`t")) { return ($l -split "`t", 2)[1] } } }
function Relire($t) { [IO.File]::WriteAllText("$d\reglages.ini", $t); [void][U]::PostMessageW([U]::FindWindowW('Nacre.Noyau', 'Nacre'), 0x8015, [IntPtr]::Zero, [IntPtr]::Zero) }
function Boites { Get-Process SystemProperties* -ErrorAction SilentlyContinue | Stop-Process -Force }
function Tenir($c) { Boites; Aller (X $c) $haut; Presser }

[IO.File]::WriteAllText("$d\reglages.ini", (('regedit.exe', 'notepad.exe', 'System32\taskmgr.exe' | ForEach-Object { "epingle=fichier:$env:WINDIR\$_" }) -join "`n") + "`n")
$p = Start-Process $exe '--poser' -PassThru; [void]$p.WaitForExit(30000); $p = Start-Process $pose '--nacre' -PassThru; [void]$p.WaitForExit(40000)
Voir "Nacre en place" (Attendre { Visible 'Barre Nacre' } 15); Start-Sleep 7; Touches 0x5B, 0x4D; Boites
Image '1-depart'; $av = (Epingles).Count; Dire "icônes : $((Icones) -join ' ') ; épinglées : $av"

# barre toujours visible : lâchée entre la première et la deuxième
$v = Icones; $x = if ($v.Count -gt 1) { [int](($v[0] + $v[1]) / 2) } else { $v[0] + 20 }; $l0 = Lieu 'Essai1'
Tenir 2; Aller $x 450; Aller $x $yb; Start-Sleep -Milliseconds 400; Image '2-tenue'; Relacher; Image '3-epinglee'
Voir "glissée du bureau à la barre" ((Rang 'Essai1') -eq 1) "rang $(Rang 'Essai1')"; Voir "le raccourci reste à sa place sur le bureau" ((Test-Path "$w\Essai1.lnk") -and (Lieu 'Essai1') -eq $l0) "$(Lieu 'Essai1')"

# masquage automatique : le bord de l'écran réveille la barre pendant qu'on tient l'icône
$ini = [IO.File]::ReadAllText("$d\reglages.ini") -replace '(?m)^cacher=.*\r?\n?', ''; Aller $x $yb; Start-Sleep 1; Relire "cacher=1`n$ini"; Start-Sleep 1
Aller 500 300; Voir "barre rangée" (Attendre { -not (Sortie) } 6)
Tenir 3; Aller 512 450; Voir "toujours rangée loin du bord" (-not (Sortie)); Aller 512 ($H - 1); Voir "le bord réveille la barre" (Attendre { Sortie } 2); Image '4-reveil'; Relacher; Image '5-lachee'; Voir "lâchée tout au bord : épinglée" ((Rang 'Essai2') -ge 0) "rang $(Rang 'Essai2')"
Aller 500 300; Voir "la barre se range ensuite" (Attendre { -not (Sortie) } 6)

# finalement non : retour sur le bureau
$l0 = Lieu 'Essai3'; Tenir 4; Aller 512 ($H - 1); [void](Attendre { Sortie } 2); Aller 512 $yb; Aller (X 6) 353; Voir "repartie sans lâcher : la barre se range" (Attendre { -not (Sortie) } 4); Relacher
Voir "rien n'est épinglé" ((Rang 'Essai3') -eq -1); Voir "l'icône va où on la pose sur le bureau" ((Lieu 'Essai3') -ne $l0 -and (Lieu 'Essai3')) "$(Lieu 'Essai3')"

# arrêtée sur une icône : un dossier
Tenir 5; Aller 512 ($H - 1); [void](Attendre { Sortie } 2); Aller 512 $yb; $cx = (Icones)[0]; Aller $cx $yb; Aller ((Icones)[0]) $yb; Start-Sleep 1; Image '6-dossier-propose'; Relacher; Image '7-dossier'
$po = @([IO.File]::ReadAllLines("$d\pochettes.txt") | Where-Object { $_ -match "^P`t[^`t]+`tm`t" }).Count; Voir "arrêtée sur une épinglée : un dossier" ($po -eq 1 -and @((Epingles) | Where-Object { $_ -like 'pochette:*' }).Count -eq 1) "$((Epingles) -join ' | ')"

# l'épingle marche, même sans le raccourci du bureau
Remove-Item "$w\Essai2.lnk"; Aller 500 300; Start-Sleep 1; Aller 512 ($H - 1); [void](Attendre { Sortie } 3); $k = Rang 'Essai2'; Aller ((Icones)[$k]) $yb; Presser; Relacher; Voir "un clic la lance, raccourci du bureau supprimé" (Attendre { Get-Process charmap -ErrorAction SilentlyContinue } 10); Image '8-lancee'
Voir "Nacre toujours en place" (Visible 'Barre Nacre')
Copy-Item "$d\journal.txt", "$d\bureau.txt", "$d\pochettes.txt", "$d\reglages.ini" $dos -ErrorAction SilentlyContinue
Dire "$($script:rate) échec(s)"; if ($script:rate) { exit 1 }
