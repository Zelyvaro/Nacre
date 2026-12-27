// Questions, copies de fichiers et propriétés : ce que Windows affichait dans ses propres boîtes.
#pragma once
#include "dessin.h"
#include <ole2.h>
int Question(HWND parent, const char* icone, const wstring& titre, const wstring& texte, vector<wstring> boutons, bool rouge = false, int delai = 0);   // délai en secondes, -1 si fermée
void CopierFichiers(const vector<wstring>& v, bool couper);
vector<wstring> FichiersCopies(bool& couper);
vector<wstring> FichiersDans(IDataObject* d);
int Operation(int quoi, vector<wstring> v, const wstring& dest);  // 0 copier, 1 déplacer, 2 corbeille, 3 effacer, 4 extraire, 5 compresser
int Proprietes(const wstring& c);
wstring TailleTexte(uint64_t t);
wstring DateTexte(FILETIME f);
wstring TypeDe(const wstring& ext, bool dossier);
const char* EmblemeDossier(const wstring& c);
