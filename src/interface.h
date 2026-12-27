// Nacre : ce que les morceaux de l'interface se partagent.
#pragma once
#include "dessin.h"

// ── Catalogue des apps (écrit par le processus outil, lu ici) ──
struct App { wstring nom, id, exe, cherche; wstring Source() const { return L"app:" + id; } };
extern vector<App> g_apps;
void CatalogueLire();
void CatalogueRafraichir();                      // relance le recensement en arrière-plan
const App* AppParId(const wstring& id);
const App* AppFichier(const wstring& id);        // « fichier:<chemin> » vu comme une app
wstring EpingleDe(const wstring& fichier);       // ce qu'on épingle quand on lâche ce fichier sur la barre
wstring EpingleDuProgramme(const wstring& exe);
void ClesOublier();                              // les fenêtres ouvertes retrouvent leur app
void LancerApp(const wstring& id);

// ── Fenêtres ouvertes ──
struct Fen { HWND h; wstring titre, cle; HMONITOR mon; bool mini; };
struct Groupe { wstring cle, nom, source, id; vector<Fen> fen; bool epingle = false, clignote = false; vector<wstring> membres = {}; int teinte = 0; };   // membres : sources des icônes d'un dossier
extern vector<Fen> g_fen;                        // la plus récente en premier
extern HWND g_active;
void FenetresRelire();
bool FenetreValable(HWND h);
vector<Groupe> Groupes(HMONITOR mon = nullptr);  // dans l'ordre de la barre
void GroupeDeplacer(const wstring& cle, const wstring& repere, bool apres);   // glissée dans la barre
void EpinglerIci(const wstring& id);             // l'app garde la place qu'elle a dans la barre
void Activer(HWND h);
void Basculer(HWND h);                           // active, ou réduit si déjà devant
bool PleinEcran(HMONITOR m);
bool JeuDevant(HMONITOR m);                      // un jeu occupe cet écran, fenêtré ou non
void Ranger(HWND h, int zone);                   // 0 plein, 1 gauche, 2 droite, 3-6 quarts, 7 réduire, 8 restaurer
void RangerTouche(UINT vk, bool maj);
void PoserEn(HWND h, RECT zone, RECT avant);    // zone libre ; avant : place à retrouver ensuite
void RendreTaille(HWND h);                       // fenêtre rangée puis déplacée : sa taille d'origine
void DispositionsArrimage(bool nacre);          // l'accrochage aux bords de Windows se tait quand Nacre s'en charge
void DispositionsDebut();                        // plans en haut de l'écran pendant qu'on tient une fenêtre
void DispositionsOuvrir();                       // Win + Z

// ── Barre ──
void BarreDebut();
void BarresZone(bool muet = false);                               // zone de travail seule
void BarresRefaire();                            // écrans ou réglages changés
void BarresRedessiner();
void BarrePochette(const wstring& cle);          // ouvre un dossier de la barre
RECT AncreMenu(const Moniteur& m);               // zone libre au-dessus de la barre
void BarreAccueil(bool oui);                     // une icône du bureau est tenue : le bas de l'écran la reçoit
void BarreMontrer(bool force);                   // barre rangée ou jeu : la faire revenir
bool PanneauOuvert();

// ── Panneaux ──
void MenuBasculer(const wstring& texte = L"");
void VoletBasculer(int x = -1);
void CalendrierBasculer(int x = -1);
void PlateauBasculer(int x);
void FermerPanneaux(Surface* sauf = nullptr);
struct Entree { const char* icone; wstring texte; Fn action; bool rouge = false; wstring touche = L""; bool gris = false, coche = false; ComPtr<ID2D1Bitmap> img = {}; std::function<vector<Entree>()> sous = {}; };   // texte vide : séparation
void MenuPetit(int x, int y, vector<Entree> e);  // s'ouvre au-dessus du point si besoin
Surface* MenuPetitSurface(); bool MenuDehors();   // le menu complet, tenu par un autre processus, est devant
void Apercu(const Groupe& g, int cx, int haut);  // miniatures d'un groupe
void ApercuFermer(bool vite = false);
void Pastille(const char* icone, const wstring& texte, float niveau);  // volume
void Avis_(const wstring& app, const wstring& titre, const wstring& texte, const wstring& source, Fn clic);
struct UnAvis { wstring app, titre, texte, source, quand; unsigned id; int64_t ne = 0; };
extern vector<UnAvis> g_avis; void CalendrierSuivre();
void MenuAlim();                                 // écran d'arrêt, sur tous les écrans
bool ArretLa(); void ArretFermer(); void ToucheMenu(DWORD quand); extern double g_menuPerdu;   // quand le menu s'est fermé faute d'être devant
void Alim(int quoi);                             // 0 verrou, 1 veille, 2 session, 3 redémarrer, 4 arrêter
void BasculeSuivante(bool arriere);              // Alt + Tab

// ── Zone de notification ──
struct Icone { HWND h; UINT id, msg, version; GUID guid; bool aGuid, cachee; wstring infobulle; ComPtr<ID2D1Bitmap> img; };
extern vector<Icone> g_plateau;
void PlateauDebut(); void PlateauCeder(); void PlateauDevant();   // céder : l'explorateur ne prend la place du bureau que si aucune barre n'existe
void PlateauClic(const Icone& i, int bouton, int x, int y);   // 0 gauche, 1 droit, 2 double

// ── Clavier et système ──
void ClavierDebut(HWND h); void ClavierCeder(); void ClavierReprendre(); bool ClavierCede();
void ClavierRaccourci(int id);
void CaptureEcran();
void CommandeApp(int cmd);                       // touches volume et média
void Demarrages();                               // programmes lancés à l'ouverture de session
void ReseauDebut(HWND h);
extern int g_reseau;                             // 0 hors ligne, 1 câble, 2 wifi

// ── Son ──
float Volume();
bool Muet();
void VolumeMettre(float v);
void MuetMettre(bool m);
float SonNiveau();                               // crête en cours, 0 à 1
struct SonApp { wstring nom, exe; float vol; bool muet; DWORD pid; };
vector<SonApp> SonApps();
void SonAppMettre(DWORD pid, float v);

// ── Média et notifications (WinRT, chargé à la demande) ──
struct Media { wstring titre, artiste, app; bool lecture = false, la = false, pareil = false; double pos = 0, duree = 0, quand = 0; ComPtr<ID2D1Bitmap> image; Coul teinte{}; };   // pareil : même pochette qu'avant
void MediaLire(std::function<void(Media)> fini);
void MediaSuivre(std::function<void(Media)> f);  // appelé à chaque changement, sans interroger en boucle
void MediaAller(double secondes);
void MediaAction(int a);                         // 0 lecture/pause, 1 suivant, 2 précédent
void AvisDebut();
void AvisLire();
void AvisRetirer(unsigned id);                   // 0 : tout

// ── Bureau ──
void MenuComplet(const vector<wstring>& cibles, POINT p, const wstring& suite = L"");   // le menu de Windows, dessiné par Nacre ; suite : « d:<dossier> », « m0 » ou « m1 » (menu Démarrer, épinglée ou non)
inline wstring CibleApp(const wstring& id) { return id.rfind(L"fichier:", 0) == 0 ? id.substr(8) : L"shell:AppsFolder\\" + id; }
void Commande(const wstring& c);                 // reçue du menu complet, qui tourne à part
void BureauDebut();
void BureauRefaire();
void BureauMontrer();                            // Win + D
void BureauRelire();
ComPtr<ID2D1Bitmap> BureauFlou(const Moniteur& m, float sombre);

// ── Mises à jour ──
void MajDebut();
extern wstring g_majPrete;                       // version téléchargée, prête à poser
void MajPoser();

// ── Habillage de Windows : cadres des fenêtres, couleur d'accent, curseurs, dossiers ouverts par les autres apps ──
int FenetreTaches(); int FenetreCalcul(); int FenetreImage(const wstring& f); int FenetreProjection(); int FenetreAvec(const wstring& f); int Arreter(const wstring& pids); bool EstImage(const wstring& f);
void Identite(HWND h, const wchar_t* id);          // sous quelle app la fenêtre se range dans la barre
void HabitsSuivre();                             // réglages d'habillage changés : les appliquer, un peu plus tard
void HabillageDebut();
void HabillageSuivre();                          // fenêtres apparues ou passées devant
void HabillageRefaire();                         // thème changé
void HabillageRendre();                          // tout remettre comme avant

// ── Presse-papiers et emojis ──
void PresseDebut(HWND h);
void PresseNoter();                              // le contenu du presse-papiers a changé
void PresseBasculer();
void EmojisBasculer();
int FenetreEmojis(HWND avant);
void Fil();

// ── Général ──
extern HWND g_noyau;
void Plus_tard(int ms, Fn f);                    // exécuté dans le fil de l'interface
void DansInterface(Fn f);                        // depuis un autre fil
void Relire();                                   // réglages changés
