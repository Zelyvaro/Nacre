// Fonds d'écran : un choix commun, un choix propre à chaque écran, et les images de l'utilisateur.
// Valeurs : « nacre:<nom> », « windows », un chemin d'image, ou « etendu:<chemin> » (une image sur tous les écrans).
#include "fonds.h"

wstring CleEcran(const Moniteur& m) { DISPLAY_DEVICEW d{ sizeof d }; return EnumDisplayDevicesW(m.nom.c_str(), 0, &d, EDD_GET_DEVICE_INTERFACE_NAME) && d.DeviceID[0] ? wstring(d.DeviceID) : m.nom; }
wstring FondDe(const Moniteur& m) { if (R.fonds.empty()) return R.fond; auto i = R.fonds.find(Bas(CleEcran(m))); return i == R.fonds.end() ? R.fond : i->second; }
bool FondEtendu(const wstring& c) { return c.rfind(L"etendu:", 0) == 0; }
RECT ToutEcran() { RECT t{}; for (auto& m : Moniteurs()) UnionRect(&t, &t, &m.r); return t; }

static bool EstImage(const wstring& n) { size_t p = n.rfind(L'.'); wstring e = p == wstring::npos ? L"" : Bas(n.substr(p + 1)); for (auto x : { L"jpg", L"jpeg", L"png", L"bmp", L"webp", L"heic", L"avif", L"tif", L"tiff" }) if (e == x) return true; return false; }
static wstring Dos() { return Donnees() + L"\\images"; }
vector<wstring> FondImages() {
    vector<std::pair<ULONGLONG, wstring>> v; WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((Dos() + L"\\*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return {};
    do if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && EstImage(d.cFileName)) v.push_back({ (ULONGLONG)d.ftCreationTime.dwHighDateTime << 32 | d.ftCreationTime.dwLowDateTime, Dos() + L"\\" + d.cFileName }); while (FindNextFileW(h, &d)); FindClose(h);
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first < b.first; }); vector<wstring> r; for (auto& x : v) r.push_back(x.second); return r;
}
wstring FondAjouter(const wstring& c) {           // copiée : l'original peut disparaître
    if (!EstImage(c)) return L""; CreateDirectoryW(Dos().c_str(), nullptr); wstring n = NomDe(c); if (!_wcsicmp(DossierDe(c).c_str(), Dos().c_str())) return c; size_t p = n.rfind(L'.');
    for (int i = 1; i < 99; i++) { wstring s = Dos() + L"\\" + (i == 1 ? n : n.substr(0, p) + Format(L" %d", i) + n.substr(p)); if (CopyFileW(c.c_str(), s.c_str(), TRUE)) { SetFileAttributesW(s.c_str(), FILE_ATTRIBUTE_NORMAL); return s; } if (GetLastError() != ERROR_FILE_EXISTS) return L""; WIN32_FILE_ATTRIBUTE_DATA a{}, b{}; GetFileAttributesExW(c.c_str(), GetFileExInfoStandard, &a); GetFileAttributesExW(s.c_str(), GetFileExInfoStandard, &b); if (a.nFileSizeLow == b.nFileSizeLow && CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) == 0) return s; } return L"";
}

// Les fonds choisis dans Parure, écran par écran. Ses réglages et ses images ne sont que lus.
static vector<std::pair<wstring, wstring>> Paires(const wstring& j) {   // clés et textes d'un JSON plat, objets compris
    vector<std::pair<wstring, wstring>> v; wstring cle; size_t i = 0; while (i < j.size()) {
        if (j[i++] != L'"') continue; wstring s; while (i < j.size() && j[i] != L'"') { if (j[i] != L'\\' || i + 1 >= j.size()) { s += j[i++]; continue; } wchar_t e = j[i + 1]; i += 2; if (e == L'u' && i + 4 <= j.size()) { s += (wchar_t)wcstoul(j.substr(i, 4).c_str(), nullptr, 16); i += 4; } else s += e; }
        i++; size_t k = i; while (k < j.size() && iswspace(j[k])) k++; if (k < j.size() && j[k] == L':') cle = s; else v.push_back({ cle, s });
    } return v;
}
void FondsReprendre() {
    wstring f = Donnees() + L"\\fonds-repris"; if (Existe(f)) return; wstring b = Env(L"LOCALAPPDATA") + L"\\Barre"; auto j = Utf16(LireFichier(b + L"\\reglages.json")); EcrireFichier(f, "1"); if (j.empty() || R.fond != L"windows" || !R.fonds.empty()) return;
    int n = 0; WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((b + L"\\fonds\\*").c_str(), &d); if (h != INVALID_HANDLE_VALUE) { do if (EstImage(d.cFileName)) FondAjouter(b + L"\\fonds\\" + d.cFileName); while (FindNextFileW(h, &d)); FindClose(h); }
    for (auto& [k, v] : Paires(j)) { if (k == L"Papier" && EstImage(v) && Existe(Dos() + L"\\" + v)) { R.fond = Dos() + L"\\" + v; n++; } if (k.rfind(L"\\\\?\\DISPLAY", 0) == 0 && v.rfind(L"i:", 0) == 0 && Existe(Dos() + L"\\" + v.substr(2))) { R.fonds[Bas(k)] = Dos() + L"\\" + v.substr(2); n++; } }
    if (n) { R.Ecrire(); Journal(L"fonds : %d repris de Parure", n); }
}
