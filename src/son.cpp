// Volume du PC et de chaque app (Core Audio).
#include "interface.h"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>

static ComPtr<IMMDeviceEnumerator> g_enum;
static ComPtr<IAudioEndpointVolume> g_vol;
static float g_v = 0; static bool g_m = false;

struct Suivi : IAudioEndpointVolumeCallback, IMMNotificationClient {
    ULONG __stdcall AddRef() override { return 2; }
    ULONG __stdcall Release() override { return 1; }
    HRESULT __stdcall QueryInterface(REFIID i, void** p) override {
        if (i == __uuidof(IAudioEndpointVolumeCallback)) *p = (IAudioEndpointVolumeCallback*)this;
        else if (i == __uuidof(IMMNotificationClient) || i == __uuidof(IUnknown)) *p = (IMMNotificationClient*)this;
        else { *p = nullptr; return E_NOINTERFACE; }
        return S_OK;
    }
    HRESULT __stdcall OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA d) override { float v = d->fMasterVolume; bool m = d->bMuted; DansInterface([v, m] { g_v = v; g_m = m; BarresRedessiner(); }); return S_OK; }
    HRESULT __stdcall OnDefaultDeviceChanged(EDataFlow f, ERole r, LPCWSTR) override { if (f == eRender && r == eConsole) DansInterface([] { g_vol.Reset(); Volume(); BarresRedessiner(); }); return S_OK; }
    HRESULT __stdcall OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; }
    HRESULT __stdcall OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT __stdcall OnDeviceRemoved(LPCWSTR) override { return S_OK; }
    HRESULT __stdcall OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
};
static Suivi g_suivi;

static ComPtr<IMMDevice> Sortie() {
    ComPtr<IMMDevice> d;
    if (!g_enum) {
        CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_enum));
        if (g_enum) g_enum->RegisterEndpointNotificationCallback(&g_suivi);
    }
    if (g_enum) g_enum->GetDefaultAudioEndpoint(eRender, eConsole, &d);
    return d;
}
static IAudioEndpointVolume* Vol() {
    static double essai = -9;
    if (!g_vol && Maintenant() - essai > 5) {
        essai = Maintenant();
        if (auto d = Sortie()) d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr, (void**)g_vol.GetAddressOf());
        if (g_vol) { BOOL m; g_vol->GetMasterVolumeLevelScalar(&g_v); g_vol->GetMute(&m); g_m = m != 0; g_vol->RegisterControlChangeNotify(&g_suivi); }
    }
    return g_vol.Get();
}
float Volume() { Vol(); return g_v; }
bool Muet() { Vol(); return g_m; }
void VolumeMettre(float v) { if (auto x = Vol()) { g_v = std::clamp(v, 0.f, 1.f); x->SetMasterVolumeLevelScalar(g_v, nullptr); } }
void MuetMettre(bool m) { if (auto x = Vol()) { g_m = m; x->SetMute(m, nullptr); } }

template <class F> static void Sessions(F f) {
    auto d = Sortie(); ComPtr<IAudioSessionManager2> g; ComPtr<IAudioSessionEnumerator> e; int n = 0;
    if (!d || FAILED(d->Activate(__uuidof(IAudioSessionManager2), CLSCTX_INPROC_SERVER, nullptr, (void**)g.GetAddressOf())) || FAILED(g->GetSessionEnumerator(&e))) return;
    e->GetCount(&n);
    for (int i = 0; i < n; i++) {
        ComPtr<IAudioSessionControl> c; ComPtr<IAudioSessionControl2> c2; ComPtr<ISimpleAudioVolume> v; DWORD pid = 0;
        if (FAILED(e->GetSession(i, &c)) || FAILED(c.As(&c2)) || FAILED(c.As(&v))) continue;
        AudioSessionState st; c->GetState(&st); c2->GetProcessId(&pid);
        if (!pid || st == AudioSessionStateExpired) continue;
        f(pid, v.Get(), st == AudioSessionStateActive);
    }
}
vector<SonApp> SonApps() {
    vector<SonApp> r;
    Sessions([&](DWORD pid, ISimpleAudioVolume* v, bool actif) {
        wstring x = CheminDuProcessus(pid); if (x.empty()) return;
        for (auto& a : r) if (!_wcsicmp(a.exe.c_str(), x.c_str())) return;
        float f = 1; BOOL m = FALSE; v->GetMasterVolume(&f); v->GetMute(&m);
        wstring n = NomDe(x); size_t p = n.rfind(L'.'); if (p != wstring::npos) n.resize(p);
        for (auto& a : g_apps) if (!a.exe.empty() && a.exe == Bas(x)) { n = a.nom; break; }
        if (!n.empty()) n[0] = towupper(n[0]);
        SonApp s{ n, x, f, m != 0, pid }; if (actif) r.insert(r.begin(), s); else r.push_back(s);
    });
    return r;
}
void SonAppMettre(DWORD pid, float f) {
    wstring x = CheminDuProcessus(pid);
    Sessions([&](DWORD p, ISimpleAudioVolume* v, bool) { if (p == pid || !_wcsicmp(CheminDuProcessus(p).c_str(), x.c_str())) { v->SetMasterVolume(f, nullptr); if (f > 0) v->SetMute(FALSE, nullptr); } });
}
float SonNiveau() { static ComPtr<IAudioMeterInformation> m; static double lu = 0; if (Maintenant() - lu > 5) { m.Reset(); lu = Maintenant(); if (auto d = Sortie()) d->Activate(__uuidof(IAudioMeterInformation), CLSCTX_INPROC_SERVER, nullptr, (void**)m.GetAddressOf()); } float p = 0; if (m) m->GetPeakValue(&p); return p; }
