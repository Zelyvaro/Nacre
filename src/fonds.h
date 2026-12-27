// Fonds d'écran, communs ou propres à un écran.
#pragma once
#include "dessin.h"
wstring CleEcran(const Moniteur& m);                     // identité stable d'un écran, même s'il change de numéro
wstring FondDe(const Moniteur& m);
bool FondEtendu(const wstring& c);
RECT ToutEcran();
vector<wstring> FondImages();
wstring FondAjouter(const wstring& chemin);              // chemin de la copie, vide si ce n'est pas une image
void FondsReprendre();                                   // depuis Parure, une seule fois
