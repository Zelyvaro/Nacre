# Nacre

Une autre interface pour Windows 11, écrite de zéro. Elle prend la place de l'explorateur à l'ouverture de session : barre, menu, bureau, centre de contrôle, calendrier, notifications, Alt + Tab, captures d'écran, explorateur de fichiers, Paramètres, presse-papiers, emojis, cadres des fenêtres et curseurs.

[Télécharger Nacre-Setup.exe](https://github.com/Zelyvaro/Nacre/releases/latest/download/Nacre-Setup.exe), pour Windows 11 64 bits.

- **Légère** : un seul programme natif en C++, sans .NET, sans navigateur, sans pilote graphique chargé.
- **À la place de Windows, pas par-dessus** : `explorer.exe` ne tourne plus. Un dossier ouvert par une autre app arrive dans l'explorateur de Nacre.
- **Dossiers d'icônes** : une icône posée sur une autre forme un dossier, sur le bureau, dans la barre et dans le menu. Aucun fichier n'est déplacé.
- **Île** : musique, minuteurs, micro, caméra et volume, en haut de l'écran principal.
- **Un fond par écran**, ou une image étendue sur tous.
- **Réversible** : seuls des réglages du compte changent (ouverture de session, couleurs), et ils sont rendus au retour. Les fichiers signés de Windows ne sont pas modifiés, le mode sans échec et les autres comptes gardent Windows.
- **Gardée** : si Nacre s'arrête, elle est relancée. Au bout de trois fois, Windows revient. Maj enfoncée à l'ouverture de session ouvre Windows.
- **À jour toute seule** : empreinte vérifiée, jamais pendant un jeu.

Nacre n'est pas signé : au premier lancement, Windows peut demander une confirmation.

Compiler : `scripts\compiler.cmd` (Visual Studio 2022, outils C++).
