# Un dossier dans un dossier, avec de vrais glissers : entrer, ouvrir, revenir, ressortir, et les vrais dossiers de Windows. Réservé à une machine jetable.
. "$PSScriptRoot\commun.ps1"
$w = "$env:USERPROFILE\Desktop"; $d = "$env:LOCALAPPDATA\Nacre"; New-Item -ItemType Directory -Force $d, "$w\Vrai1", "$w\Vrai2" | Out-Null; $t = "`t"
foreach ($n in 'a1', 'a2', 'b1', 'b2', 'c1', 'c2', 'd1', 'e1', 'e2', 'f1', 'g1') { $s = (New-Object -ComObject WScript.Shell).CreateShortcut("$w\$n.lnk"); $s.TargetPath = "$env:WINDIR\System32\charmap.exe"; $s.Arguments = $n; $s.Save() }
function Poch($id, $nom, $v) { "P${t}$id${t}b${t}3${t}0${t}$nom"; foreach ($x in $v) { if ($x.Length -eq 1) { "${t}pochette:$x" } else { "$t$w\$x.lnk" } } }
# D contient déjà E ; F et G se contiennent l'un l'autre, ce qui ne doit rien bloquer
[IO.File]::WriteAllText("$d\pochettes.txt", ((@(Poch 'A' 'Alpha' 'a1', 'a2') + (Poch 'B' 'Beta' 'b1', 'b2') + (Poch 'C' 'Gamma' 'c1', 'c2') + (Poch 'D' 'Delta' 'd1', 'E') + (Poch 'E' 'Epsilon' 'e1', 'e2') + (Poch 'F' 'Phi' 'f1', 'G') + (Poch 'G' 'Rho' 'g1', 'F')) -join "`n") + "`n")
$places = [ordered]@{ '::{645FF040-5081-101B-9F08-00AA002F954E}' = '0 0'; 'pochette:A' = '3 1'; 'pochette:B' = '6 3'; 'pochette:C' = '3 4'; 'pochette:D' = '8 0'; 'pochette:F' = '9 5'; 'pochette:G' = '9 5'; "$w\Vrai1" = '4 5'; "$w\Vrai2" = '1 5' }
[IO.File]::WriteAllText("$d\bureau.txt", (($places.Keys | ForEach-Object { "$_`t0`t" + ($places[$_] -replace ' ', "`t") }) -join "`n") + "`n")
function Place($c) { foreach ($l in [IO.File]::ReadAllLines("$d\bureau.txt")) { $x = $l -split "`t"; if ($x[0] -eq $c) { return "$($x[2]) $($x[3])" } }; 'absent' }
function Dans($id) { $la = $false; $v = @(); foreach ($l in [IO.File]::ReadAllLines("$d\pochettes.txt")) { if ($l.StartsWith("P`t")) { $la = $l.StartsWith("P`t$id`t") } elseif ($la -and $l) { $v += [IO.Path]::GetFileNameWithoutExtension($l.Trim()) -replace 'pochette:', '' } }; $v -join ' ' }
function X($c) { 58 + 96 * $c }; function Y_($l) { 41 + 104 * $l }
function Boites { Get-Process SystemProperties* -ErrorAction SilentlyContinue | Stop-Process -Force }
function Glisser($x, $y, $a, $b, $image) { Boites; Aller $x $y; Presser; Aller ([int](($x + $a) / 2)) ([int](($y + $b) / 2)); Aller $a $b; Image $image; Relacher }
function Ouvre { if (-not (Visible 'Dossier Nacre')) { Clic (X 6) (Y_ 3); Start-Sleep 1 } }
function Lance { [bool](Get-Process charmap -ErrorAction SilentlyContinue) }

$p = Start-Process $exe '--poser' -PassThru; [void]$p.WaitForExit(30000); $p = Start-Process $pose '--nacre' -PassThru; [void]$p.WaitForExit(40000)
Voir "Nacre en place" (Attendre { Visible 'Barre Nacre' } 15); Start-Sleep 8; Touches 0x5B, 0x4D; Start-Sleep 2; Image '1-bureau'
Voir "un dossier déjà rangé n'est pas sur le bureau" ((Place 'pochette:D') -eq '8 0' -and (Place 'pochette:E') -eq 'absent' -and (Place "$w\e1.lnk") -eq 'absent')
Voir "deux dossiers qui se contiennent : un seul reste dans l'autre" (((Place 'pochette:F') -eq 'absent') -ne ((Place 'pochette:G') -eq 'absent')) "F $(Place 'pochette:F'), G $(Place 'pochette:G')"

# un dossier dans l'autre
Glisser (X 3) (Y_ 1) (X 6) (Y_ 3) '2-au-dessus'; Image '3-range'
Voir "le dossier entre dans l'autre, entier" ((Dans 'B') -eq 'b1 b2 A' -and (Dans 'A') -eq 'a1 a2' -and (Place 'pochette:A') -eq 'absent') "B : $(Dans 'B') ; A : $(Dans 'A')"

# dans le panneau : une icône rejoint le sous-dossier, on y entre, on revient
Ouvre; Image '4-ouvert'; Glisser 584 304 584 408 '5-vers-sous-dossier'; Voir "une icône rejoint le sous-dossier" ((Dans 'B') -eq 'b2 A' -and (Dans 'A') -eq 'a1 a2 b1') "B : $(Dans 'B') ; A : $(Dans 'A')"
Start-Sleep 1; Ouvre; Image '6-avant-entrer'; Clic 684 356; Start-Sleep 1; Image '7-dedans'; Voir "le panneau reste ouvert" (Visible 'Dossier Nacre'); Clic 529 244; Start-Sleep 1; Image '8-revenu'; Clic 684 356; Start-Sleep 1; Voir "entrer et revenir ne lancent rien" (-not (Lance)); Image '9-dedans'
Glisser 584 304 (X 2) (Y_ 5) '10-dehors'; Voir "une icône ressort du sous-dossier, là où on la pose" ((Dans 'A') -eq 'a2 b1' -and (Place "$w\a1.lnk") -eq '2 5') "A : $(Dans 'A') ; a1 : $(Place "$w\a1.lnk")"

# un deuxième sous-dossier, puis le premier ressort
Glisser (X 3) (Y_ 4) (X 6) (Y_ 3) '11-deuxieme'; Voir "un deuxième dossier entre" ((Dans 'B') -eq 'b2 A C') (Dans 'B')
Ouvre; Image '12-trois'; Glisser 684 304 (X 2) (Y_ 1) '13-dossier-dehors'; Voir "le sous-dossier ressort entier" ((Dans 'B') -eq 'b2 C' -and (Dans 'A') -eq 'a2 b1' -and (Place 'pochette:A') -eq '2 1') "B : $(Dans 'B') ; A en $(Place 'pochette:A')"

# vrais dossiers de Windows
Glisser (X 1) (Y_ 5) (X 4) (Y_ 5) '14-vrai-sur-vrai'; Voir "un vrai dossier entre dans un vrai dossier" (Attendre { (Test-Path "$w\Vrai1\Vrai2") -and -not (Test-Path "$w\Vrai2") } 10)
Glisser (X 6) (Y_ 3) (X 4) (Y_ 5) '15-icones-sur-vrai'; Voir "un dossier d'icônes devient un vrai dossier, avec ses sous-dossiers" (Attendre { (Test-Path "$w\Vrai1\Beta\b2.lnk") -and (Test-Path "$w\Vrai1\Beta\Gamma\c1.lnk") -and (Test-Path "$w\Vrai1\Beta\Gamma\c2.lnk") -and -not (Test-Path "$w\b2.lnk") } 12) ((Get-ChildItem "$w\Vrai1" -Recurse).FullName -replace '^.*Vrai1' -join ' ')
Voir "il quitte le bureau" (Attendre { (Place 'pochette:B') -eq 'absent' } 5); Image '16-fin'
Voir "les autres n'ont pas bougé" ((Dans 'D') -eq 'd1 E' -and (Place 'pochette:D') -eq '8 0' -and (Place 'pochette:A') -eq '2 1')
Voir "Nacre toujours en place" (Visible 'Barre Nacre')
Copy-Item "$d\journal.txt", "$d\bureau.txt", "$d\pochettes.txt" $dos -ErrorAction SilentlyContinue
Dire "$($script:rate) échec(s)"; if ($script:rate) { exit 1 }
