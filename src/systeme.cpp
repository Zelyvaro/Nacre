#include "systeme.h"
#include <winsock2.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <wlanapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <powrprof.h>
#include <shlobj.h>
#include <set>

// ── Écrans ──
struct EchLire { DISPLAYCONFIG_DEVICE_INFO_HEADER h; int mini, cour, maxi; }; struct EchEcrire { DISPLAYCONFIG_DEVICE_INFO_HEADER h; int rel; };
static const int ECHS[] = { 100, 125, 150, 175, 200, 225, 250, 300, 350, 400, 450, 500 };
vector<Ecran_> Ecrans() {
    vector<Ecran_> v; for (DWORD i = 0;; i++) {
        DISPLAY_DEVICEW d{ sizeof d }; if (!EnumDisplayDevicesW(nullptr, i, &d, 0)) break; if (!(d.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue; Ecran_ e; e.dev = d.DeviceName; e.principal = d.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE; DEVMODEW m{}; m.dmSize = sizeof m; if (!EnumDisplaySettingsExW(d.DeviceName, ENUM_CURRENT_SETTINGS, &m, 0)) continue; e.l = m.dmPelsWidth; e.h = m.dmPelsHeight; e.f = m.dmDisplayFrequency; e.p = { m.dmPosition.x, m.dmPosition.y };
        std::map<std::pair<int, int>, std::set<int>> f; for (DWORD k = 0; EnumDisplaySettingsExW(d.DeviceName, k, &m, 0); k++) if (m.dmBitsPerPel == 32 && m.dmPelsWidth >= 1024 && m.dmPelsHeight >= 720) f[{ (int)m.dmPelsWidth, (int)m.dmPelsHeight }].insert(m.dmDisplayFrequency); for (auto j = f.rbegin(); j != f.rend(); ++j) { e.tailles.push_back(j->first); e.freq[j->first] = vector<int>(j->second.rbegin(), j->second.rend()); } v.push_back(e);
    }
    UINT32 np = 0, nm = 0; if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm)) return v; vector<DISPLAYCONFIG_PATH_INFO> p(np); vector<DISPLAYCONFIG_MODE_INFO> m(nm); if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, p.data(), &nm, m.data(), nullptr)) return v;
    for (UINT32 i = 0; i < np; i++) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME s{}; s.header = { DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof s, p[i].sourceInfo.adapterId, p[i].sourceInfo.id }; if (DisplayConfigGetDeviceInfo(&s.header)) continue;
        for (auto& e : v) if (e.dev == s.viewGdiDeviceName) {
            e.ad = p[i].sourceInfo.adapterId; e.src = p[i].sourceInfo.id; DISPLAYCONFIG_TARGET_DEVICE_NAME t{}; t.header = { DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof t, p[i].targetInfo.adapterId, p[i].targetInfo.id }; if (!DisplayConfigGetDeviceInfo(&t.header)) e.nom = t.monitorFriendlyDeviceName;
            EchLire q{}; q.h = { (DISPLAYCONFIG_DEVICE_INFO_TYPE)-3, sizeof q, e.ad, e.src }; if (!DisplayConfigGetDeviceInfo(&q.h)) { int b = -q.mini; for (int k = 0; k <= b + q.maxi && k < 12; k++) e.echs.push_back(ECHS[k]); if (b + q.cour >= 0 && b + q.cour < 12) e.ech = ECHS[b + q.cour]; }
        }
    } int n = 0; for (auto& e : v) { n++; if (e.nom.empty()) e.nom = Format(L"Écran %d", n); } return v;
}
bool EcranMode(const Ecran_& e, int l, int h, int f, bool garder) { DEVMODEW m{}; m.dmSize = sizeof m; m.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY; m.dmPelsWidth = l; m.dmPelsHeight = h; m.dmDisplayFrequency = f; if (ChangeDisplaySettingsExW(e.dev.c_str(), &m, nullptr, CDS_TEST, nullptr) != DISP_CHANGE_SUCCESSFUL) return false; return ChangeDisplaySettingsExW(e.dev.c_str(), &m, nullptr, garder ? CDS_UPDATEREGISTRY : 0, nullptr) == DISP_CHANGE_SUCCESSFUL; }
void EcranPrincipal(const vector<Ecran_>& v, int i) { for (int k = 0; k < (int)v.size(); k++) { DEVMODEW m{}; m.dmSize = sizeof m; EnumDisplaySettingsExW(v[k].dev.c_str(), ENUM_CURRENT_SETTINGS, &m, 0); m.dmFields = DM_POSITION; m.dmPosition.x = v[k].p.x - v[i].p.x; m.dmPosition.y = v[k].p.y - v[i].p.y; ChangeDisplaySettingsExW(v[k].dev.c_str(), &m, nullptr, CDS_UPDATEREGISTRY | CDS_NORESET | (k == i ? CDS_SET_PRIMARY : 0), nullptr); } ChangeDisplaySettingsExW(nullptr, nullptr, nullptr, 0, nullptr); }
LONG EcransPlacer(const vector<Ecran_>& v, const vector<RECT>& ou, bool essai) {
    int pr = 0; for (int i = 0; i < (int)v.size(); i++) if (v[i].principal) pr = i;      // l'écran principal est toujours à l'origine
    UINT32 np = 0, nm = 0; if (LONG r = GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm)) return r; vector<DISPLAYCONFIG_PATH_INFO> p(np); vector<DISPLAYCONFIG_MODE_INFO> m(nm); if (LONG r = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, p.data(), &nm, m.data(), nullptr)) return r;
    int faits = 0; for (UINT32 k = 0; k < nm; k++) if (m[k].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) for (int i = 0; i < (int)v.size(); i++) if (m[k].id == v[i].src && m[k].adapterId.LowPart == v[i].ad.LowPart && m[k].adapterId.HighPart == v[i].ad.HighPart) { m[k].sourceMode.position = { ou[i].left - ou[pr].left, ou[i].top - ou[pr].top }; faits++; }
    if (faits != (int)v.size()) return ERROR_NOT_FOUND;
    return SetDisplayConfig(np, p.data(), nm, m.data(), SDC_USE_SUPPLIED_DISPLAY_CONFIG | (essai ? SDC_VALIDATE : SDC_APPLY | SDC_SAVE_TO_DATABASE));
}
void EcranEchelle(const Ecran_& e, int pct) { EchLire q{}; q.h = { (DISPLAYCONFIG_DEVICE_INFO_TYPE)-3, sizeof q, e.ad, e.src }; if (DisplayConfigGetDeviceInfo(&q.h)) return; for (int k = 0; k < 12; k++) if (ECHS[k] == pct) { EchEcrire s{}; s.h = { (DISPLAYCONFIG_DEVICE_INFO_TYPE)-4, sizeof s, e.ad, e.src }; s.rel = k + q.mini; DisplayConfigSetDeviceInfo(&s.h); } }

// ── Son ──
MIDL_INTERFACE("f8679f50-850a-41cf-9c72-430f290290c8") IPolicyConfig_ : public IUnknown { virtual HRESULT __stdcall a0() = 0; virtual HRESULT __stdcall a1() = 0; virtual HRESULT __stdcall a2() = 0; virtual HRESULT __stdcall a3() = 0; virtual HRESULT __stdcall a4() = 0; virtual HRESULT __stdcall a5() = 0; virtual HRESULT __stdcall a6() = 0; virtual HRESULT __stdcall a7() = 0; virtual HRESULT __stdcall a8() = 0; virtual HRESULT __stdcall a9() = 0; virtual HRESULT __stdcall SetDefaultEndpoint(PCWSTR, ERole) = 0; };
static ComPtr<IMMDeviceEnumerator> Enum_() { ComPtr<IMMDeviceEnumerator> e; CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&e)); return e; }
static wstring IdDe(IMMDevice* d) { PWSTR p = nullptr; wstring r; if (d && SUCCEEDED(d->GetId(&p))) r = p; CoTaskMemFree(p); return r; }
vector<Appareil> SonAppareils(bool micro) {
    vector<Appareil> v; auto e = Enum_(); ComPtr<IMMDeviceCollection> c; ComPtr<IMMDevice> d; UINT n = 0; auto f = micro ? eCapture : eRender; if (!e || FAILED(e->EnumAudioEndpoints(f, DEVICE_STATE_ACTIVE, &c))) return v; e->GetDefaultAudioEndpoint(f, eConsole, &d); wstring def = IdDe(d.Get()); c->GetCount(&n);
    for (UINT i = 0; i < n; i++) { ComPtr<IMMDevice> x; ComPtr<IPropertyStore> p; PROPVARIANT q; PropVariantInit(&q); if (FAILED(c->Item(i, &x))) continue; Appareil a; a.id = IdDe(x.Get()); a.choisi = a.id == def; if (SUCCEEDED(x->OpenPropertyStore(STGM_READ, &p)) && SUCCEEDED(p->GetValue(PKEY_Device_FriendlyName, &q)) && q.vt == VT_LPWSTR) a.nom = q.pwszVal; PropVariantClear(&q); v.push_back(a); } return v;
}
void SonChoisir(const wstring& id) { static const CLSID k = { 0x870af99c, 0x171d, 0x4f9e, { 0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9 } }; ComPtr<IPolicyConfig_> p; if (SUCCEEDED(CoCreateInstance(k, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&p)))) for (auto r : { eConsole, eMultimedia, eCommunications }) p->SetDefaultEndpoint(id.c_str(), r); }
float MicroVolume(float m) { auto e = Enum_(); ComPtr<IMMDevice> d; ComPtr<IAudioEndpointVolume> v; float f = -1; if (!e || FAILED(e->GetDefaultAudioEndpoint(eCapture, eConsole, &d)) || FAILED(d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr, (void**)v.GetAddressOf()))) return -1; if (m >= 0) v->SetMasterVolumeLevelScalar(m, nullptr); v->GetMasterVolumeLevelScalar(&f); return f; }

// ── Réseau ──
vector<Carte> Cartes() {
    vector<Carte> v; ULONG n = 32768; std::string b(n, 0); auto p = (IP_ADAPTER_ADDRESSES*)b.data(); ULONG r = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr, p, &n); if (r == ERROR_BUFFER_OVERFLOW) { b.assign(n, 0); p = (IP_ADAPTER_ADDRESSES*)b.data(); r = GetAdaptersAddresses(AF_INET, 0, nullptr, p, &n); } if (r) return v;
    for (; p; p = p->Next) { if (p->IfType != IF_TYPE_ETHERNET_CSMACD && p->IfType != IF_TYPE_IEEE80211) continue; Carte c; c.nom = p->FriendlyName; c.desc = p->Description; c.la = p->OperStatus == IfOperStatusUp; c.wifi = p->IfType == IF_TYPE_IEEE80211; c.debit = p->TransmitLinkSpeed; if (p->FirstUnicastAddress && c.la) { auto a = (BYTE*)&((sockaddr_in*)p->FirstUnicastAddress->Address.lpSockaddr)->sin_addr; c.ip = Format(L"%d.%d.%d.%d", a[0], a[1], a[2], a[3]); } if (c.la) v.insert(v.begin(), c); else v.push_back(c); } return v;
}
static HMODULE Wl() { static HMODULE m = LoadLibraryW(L"wlanapi.dll"); return m; }
#define WLAN(f) ((decltype(&f))GetProcAddress(Wl(), #f))
struct Wifi_ { HANDLE h = nullptr; GUID g{}; bool ok = false; Wifi_() { if (!Wl()) return; DWORD v; WLAN_INTERFACE_INFO_LIST* l = nullptr; if (WLAN(WlanOpenHandle)(2, nullptr, &v, &h)) { h = nullptr; return; } if (!WLAN(WlanEnumInterfaces)(h, nullptr, &l) && l) { if (l->dwNumberOfItems) { g = l->InterfaceInfo[0].InterfaceGuid; ok = true; } WLAN(WlanFreeMemory)(l); } } ~Wifi_() { if (h) WLAN(WlanCloseHandle)(h, nullptr); } };
int WifiLire(vector<Reseau>& v, bool chercher) {
    Wifi_ w; if (!w.ok) return -1; if (chercher) { WLAN(WlanScan)(w.h, &w.g, nullptr, nullptr, nullptr); Sleep(3500); } WLAN_AVAILABLE_NETWORK_LIST* l = nullptr; DWORD r = WLAN(WlanGetAvailableNetworkList)(w.h, &w.g, 0, nullptr, &l); if (r) return (int)r;
    for (DWORD i = 0; i < l->dwNumberOfItems; i++) { auto& n = l->Network[i]; if (!n.dot11Ssid.uSSIDLength) continue; Reseau x{ Utf16(std::string((char*)n.dot11Ssid.ucSSID, n.dot11Ssid.uSSIDLength)), (int)n.wlanSignalQuality, (n.dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) != 0, (n.dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE) != 0, n.bSecurityEnabled != 0 }; bool la = false; for (auto& y : v) if (y.nom == x.nom) { la = true; y.connecte |= x.connecte; y.connu |= x.connu; y.force = std::max(y.force, x.force); } if (!la) v.push_back(x); }
    WLAN(WlanFreeMemory)(l); std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.connecte != b.connecte ? a.connecte : a.force > b.force; }); return 0;
}
static wstring Xml(const wstring& s) { wstring r; for (auto c : s) r += c == L'&' ? L"&amp;" : c == L'<' ? L"&lt;" : c == L'>' ? L"&gt;" : c == L'"' ? L"&quot;" : c == L'\'' ? L"&apos;" : wstring(1, c); return r; }
bool WifiJoindre(const Reseau& r, const wstring& cle) {
    Wifi_ w; if (!w.ok) return false; if (!r.connu || !cle.empty()) for (int essai = 0; essai < 2; essai++) {
        wstring sec = !r.ferme ? L"<authEncryption><authentication>open</authentication><encryption>none</encryption><useOneX>false</useOneX></authEncryption>" : wstring(L"<authEncryption><authentication>") + (essai ? L"WPA3SAE" : L"WPA2PSK") + L"</authentication><encryption>AES</encryption><useOneX>false</useOneX></authEncryption><sharedKey><keyType>passPhrase</keyType><protected>false</protected><keyMaterial>" + Xml(cle) + L"</keyMaterial></sharedKey>";
        wstring x = L"<?xml version=\"1.0\"?><WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\"><name>" + Xml(r.nom) + L"</name><SSIDConfig><SSID><name>" + Xml(r.nom) + L"</name></SSID></SSIDConfig><connectionType>ESS</connectionType><connectionMode>auto</connectionMode><MSM><security>" + sec + L"</security></MSM></WLANProfile>"; DWORD why; if (!WLAN(WlanSetProfile)(w.h, &w.g, 0, x.c_str(), nullptr, TRUE, nullptr, &why)) break; if (essai || !r.ferme) return false;
    }
    WLAN_CONNECTION_PARAMETERS p{}; p.wlanConnectionMode = wlan_connection_mode_profile; p.strProfile = r.nom.c_str(); p.dot11BssType = dot11_BSS_type_any; if (WLAN(WlanConnect)(w.h, &w.g, &p, nullptr)) return false;
    for (int i = 0; i < 40; i++) { Sleep(300); WLAN_CONNECTION_ATTRIBUTES* a = nullptr; DWORD n; if (!WLAN(WlanQueryInterface)(w.h, &w.g, wlan_intf_opcode_current_connection, nullptr, &n, (void**)&a, nullptr) && a) { bool ok = a->isState == wlan_interface_state_connected && r.nom == a->strProfileName; WLAN(WlanFreeMemory)(a); if (ok) return true; } } return false;
}
void WifiQuitter() { Wifi_ w; if (w.ok) WLAN(WlanDisconnect)(w.h, &w.g, nullptr); }

// ── Applications ──
vector<Prog> Programmes() {
    vector<Prog> v; const wchar_t* k = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall"; struct { HKEY r; REGSAM s; } rs[] = { { HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY }, { HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY }, { HKEY_CURRENT_USER, 0 } }; std::set<wstring> vu;
    for (auto& r : rs) { HKEY h; if (RegOpenKeyExW(r.r, k, 0, KEY_READ | r.s, &h)) continue; wchar_t n[512]; for (DWORD i = 0;; i++) { DWORD l = 512; if (RegEnumKeyExW(h, i, n, &l, nullptr, nullptr, nullptr, nullptr)) break; HKEY q; if (RegOpenKeyExW(h, n, 0, KEY_READ | r.s, &q)) continue; auto s = [&](const wchar_t* c) { return RegLire(q, nullptr, c); }; Prog p; p.nom = s(L"DisplayName"); p.ligne = s(L"UninstallString"); p.version = s(L"DisplayVersion"); p.editeur = s(L"Publisher"); p.icone = s(L"DisplayIcon"); p.taille = (uint64_t)RegNombre(q, nullptr, L"EstimatedSize") * 1024; bool non = RegNombre(q, nullptr, L"SystemComponent") == 1 || !s(L"ParentKeyName").empty(); RegCloseKey(q); if (non || p.nom.empty() || p.ligne.empty() || !vu.insert(p.nom + p.version).second) continue; size_t c = p.icone.rfind(L','); if (c != wstring::npos && c > 2) p.icone.resize(c); p.icone.erase(std::remove(p.icone.begin(), p.icone.end(), L'"'), p.icone.end()); if (!Existe(p.icone)) p.icone.clear(); v.push_back(p); } RegCloseKey(h); }
    for (auto& a : g_apps) { size_t e = a.id.find(L'!'); if (e == wstring::npos || a.id.find(L'_') == wstring::npos) continue; wstring f = a.id.substr(0, e); if (Bas(f).find(L"cw5n1h2txyewy") != wstring::npos || !vu.insert(f).second) continue; Prog p; p.nom = a.nom; p.store = f; p.editeur = L"Microsoft Store"; p.icone = L"app:" + a.id; p.taille = 0; v.push_back(p); }
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return SansAccent(a.nom) < SansAccent(b.nom); }); return v;
}
static bool LancerEtAttendre(wstring l, DWORD drapeaux) { STARTUPINFOW s{ sizeof s }; PROCESS_INFORMATION p{}; if (!CreateProcessW(nullptr, l.data(), nullptr, nullptr, FALSE, drapeaux, nullptr, nullptr, &s, &p)) return false; WaitForSingleObject(p.hProcess, 600000); CloseHandle(p.hProcess); CloseHandle(p.hThread); return true; }
bool Retirer(const Prog& p) {
    if (!p.store.empty()) { for (auto c : p.store) if (!iswalnum(c) && !wcschr(L"._-", c)) return false; return LancerEtAttendre(L"powershell.exe -NoProfile -NonInteractive -Command \"Get-AppxPackage | Where-Object PackageFamilyName -eq '" + p.store + L"' | Remove-AppxPackage\"", CREATE_NO_WINDOW); }
    wstring l = p.ligne; if (Bas(l).find(L"msiexec") != wstring::npos) { size_t i = Bas(l).find(L"/i{"); if (i != wstring::npos) l[i + 1] = L'X'; } wchar_t b[4096]; ExpandEnvironmentStringsW(l.c_str(), b, 4096); if (LancerEtAttendre(b, 0)) return true;
    // refusé sans droits : même ligne, en demandant l'accord de Windows
    wstring f = b, a; if (f[0] == L'"') { size_t e = f.find(L'"', 1); a = e == wstring::npos ? L"" : f.substr(e + 1); f = f.substr(1, e - 1); } else { size_t e = Bas(f).find(L".exe"); if (e != wstring::npos) { a = f.substr(e + 4); f.resize(e + 4); } } SHELLEXECUTEINFOW s{ sizeof s }; s.fMask = SEE_MASK_NOCLOSEPROCESS; s.lpFile = f.c_str(); s.lpParameters = a.c_str(); s.nShow = SW_SHOWNORMAL; if (!ShellExecuteExW(&s)) return false; if (s.hProcess) { WaitForSingleObject(s.hProcess, 600000); CloseHandle(s.hProcess); } return true;
}

// ── Démarrage ──
static const wchar_t* APPR = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\";
static bool EnService(HKEY r, const wstring& sous, const wstring& n) { BYTE b[16]{}; DWORD t = sizeof b; return RegGetValueW(r, (APPR + sous).c_str(), n.c_str(), RRF_RT_REG_BINARY, nullptr, b, &t) != ERROR_SUCCESS || !(b[0] & 1); }
static wstring ExeDe(const wstring& l) { wchar_t b[4096]; ExpandEnvironmentStringsW(l.c_str(), b, 4096); wstring f = b; if (!f.empty() && f[0] == L'"') { size_t e = f.find(L'"', 1); return f.substr(1, e == wstring::npos ? e : e - 1); } size_t e = Bas(f).find(L".exe"); return e == wstring::npos ? f : f.substr(0, e + 4); }
vector<Dem> Demarre() {
    vector<Dem> v; const wchar_t* run = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"; struct { HKEY r; const wchar_t* a; REGSAM s; } t[] = { { HKEY_CURRENT_USER, L"Run", 0 }, { HKEY_LOCAL_MACHINE, L"Run", KEY_WOW64_64KEY }, { HKEY_LOCAL_MACHINE, L"Run32", KEY_WOW64_32KEY } };
    for (auto& x : t) { HKEY k; if (RegOpenKeyExW(x.r, run, 0, KEY_READ | x.s, &k)) continue; wchar_t n[512], c[4096]; for (DWORD i = 0;; i++) { DWORD a = 512, b = sizeof c - 2, ty; if (RegEnumValueW(k, i, n, &a, nullptr, &ty, (BYTE*)c, &b)) break; c[b / 2] = 0; if ((ty != REG_SZ && ty != REG_EXPAND_SZ) || !c[0] || !n[0]) continue; Dem d{ n, c, n, x.a, ExeDe(c), x.r == HKEY_LOCAL_MACHINE, EnService(x.r, x.a, n) }; if (!Existe(d.icone)) d.icone.clear(); else { d.cmd = d.icone; if (d.nom.size() > 22 || d.nom.find(L'.') != wstring::npos) { d.nom = NomDe(d.icone); d.nom.resize(d.nom.rfind(L'.')); } } v.push_back(d); } RegCloseKey(k); }
    for (auto id : { FOLDERID_Startup, FOLDERID_CommonStartup }) { PWSTR p = nullptr; if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &p))) continue; wstring d = p; CoTaskMemFree(p); bool m = id != FOLDERID_Startup; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue; do { if (f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN)) continue; wstring n = f.cFileName; size_t e = n.rfind(L'.'); v.push_back({ n.substr(0, e), d + L"\\" + n, n, L"StartupFolder", d + L"\\" + n, m, EnService(m ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER, L"StartupFolder", n) }); } while (FindNextFileW(h, &f)); FindClose(h); }
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return SansAccent(a.nom) < SansAccent(b.nom); }); return v;
}
bool DemarreMettre(bool machine, const wstring& sous, const wstring& valeur, bool on) { BYTE b[12]{}; b[0] = on ? 2 : 3; if (!on) GetSystemTimeAsFileTime((FILETIME*)(b + 4)); return RegSetKeyValueW(machine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER, (APPR + sous).c_str(), valeur.c_str(), REG_BINARY, b, 12) == ERROR_SUCCESS; }

// ── Alimentation ──
static const GUID G_ECRAN = { 0x7516b95f, 0xf776, 0x4464, { 0x8c, 0x53, 0x06, 0x16, 0x7f, 0x40, 0xcc, 0x99 } }, G_ECRANT = { 0x3c0bc021, 0xc8a8, 0x4e07, { 0xa9, 0x73, 0x6b, 0x14, 0xcb, 0xcb, 0x2b, 0x7e } }, G_VEILLE = { 0x238c9fa8, 0x0aad, 0x41ed, { 0x83, 0xf4, 0x97, 0xbe, 0x24, 0x2c, 0x8f, 0x20 } }, G_VEILLET = { 0x29f6c1db, 0x86da, 0x48c5, { 0x9f, 0xdb, 0xf2, 0xb6, 0x7b, 0x1f, 0x44, 0xda } };
static GUID Actif_() { GUID* a = nullptr; GUID g{}; if (!PowerGetActiveScheme(nullptr, &a) && a) { g = *a; LocalFree(a); } return g; }
vector<Plan> Plans() { vector<Plan> v; GUID a = Actif_(), g; for (ULONG i = 0;; i++) { DWORD n = sizeof g; if (PowerEnumerate(nullptr, nullptr, nullptr, ACCESS_SCHEME, i, (UCHAR*)&g, &n)) break; wchar_t t[256] = L""; n = sizeof t; PowerReadFriendlyName(nullptr, &g, nullptr, nullptr, (UCHAR*)t, &n); v.push_back({ g, t, g == a }); } return v; }
void PlanMettre(const GUID& g) { PowerSetActiveScheme(nullptr, &g); }
DWORD Delai(bool ve) { GUID a = Actif_(); DWORD v = 0; PowerReadACValueIndex(nullptr, &a, ve ? &G_VEILLE : &G_ECRAN, ve ? &G_VEILLET : &G_ECRANT, &v); return v; }
void DelaiMettre(bool ve, DWORD s) { GUID a = Actif_(); PowerWriteACValueIndex(nullptr, &a, ve ? &G_VEILLE : &G_ECRAN, ve ? &G_VEILLET : &G_ECRANT, s); PowerSetActiveScheme(nullptr, &a); }

// ── Le PC ──
vector<std::pair<wstring, wstring>> Machine() {
    vector<std::pair<wstring, wstring>> v; wchar_t n[256]; DWORD t = 256; if (GetComputerNameW(n, &t)) v.push_back({ L"Nom", n }); const wchar_t* cv = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"; DWORD b = _wtoi(RegLire(HKEY_LOCAL_MACHINE, cv, L"CurrentBuildNumber").c_str()); wstring w = RegLire(HKEY_LOCAL_MACHINE, cv, L"ProductName"); size_t p = w.find(L"Windows 10"); if (b >= 22000 && p != wstring::npos) w.replace(p, 10, L"Windows 11"); v.push_back({ L"Windows", w + L" " + RegLire(HKEY_LOCAL_MACHINE, cv, L"DisplayVersion") + Format(L" (%u.%u)", b, RegNombre(HKEY_LOCAL_MACHINE, cv, L"UBR")) });
    wstring c = RegLire(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString"); while (!c.empty() && c.back() == L' ') c.pop_back(); v.push_back({ L"Processeur", c }); std::set<wstring> g; DISPLAY_DEVICEW d{ sizeof d }; for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &d, 0); i++) if ((d.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) && g.insert(d.DeviceString).second) v.push_back({ L"Carte graphique", d.DeviceString });
    ULONGLONG k = 0; GetPhysicallyInstalledSystemMemory(&k); MEMORYSTATUSEX m{ sizeof m }; GlobalMemoryStatusEx(&m); v.push_back({ L"Mémoire", Format(L"%llu Go, %d %% utilisés", (k ? k / 1048576 : (m.ullTotalPhys + 536870912) >> 30), (int)m.dwMemoryLoad) }); wstring cm = RegLire(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BaseBoardProduct"); if (!cm.empty()) v.push_back({ L"Carte mère", cm }); ULONGLONG s = GetTickCount64() / 60000; v.push_back({ L"Allumé depuis", s >= 1440 ? Format(L"%llu j %llu h", s / 1440, s / 60 % 24) : Format(L"%llu h %02llu", s / 60, s % 60) }); return v;
}
