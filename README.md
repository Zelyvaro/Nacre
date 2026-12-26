# Nacre

Une autre interface pour Windows 11, écrite de zéro. Elle prend la place de l'explorateur à l'ouverture de session : barre, menu, bureau, centre de contrôle, calendrier, notifications, Alt + Tab, captures d'écran.

[Télécharger Nacre-Setup.exe](https://github.com/Zelyvaro/Nacre/releases/latest/download/Nacre-Setup.exe), pour Windows 11 64 bits.

- **Légère** : un seul programme natif en C++, sans .NET, sans navigateur, sans pilote graphique chargé.
- **À la place de Windows, pas par-dessus** : `explorer.exe` ne tourne plus, sauf pour afficher un dossier.
- **Réversible** : seule l'ouverture de session du compte change. Les fichiers signés de Windows ne sont pas modifiés, le mode sans échec et les autres comptes gardent Windows.
- **Gardée** : si Nacre s'arrête, elle est relancée. Au bout de trois fois, Windows revient. Maj enfoncée à l'ouverture de session ouvre Windows.
- **À jour toute seule** : empreinte vérifiée, jamais pendant un jeu.

Nacre n'est pas signé : au premier lancement, Windows peut demander une confirmation.

Compiler : `scripts\compiler.cmd` (Visual Studio 2022, outils C++).
