// Média en cours et notifications des apps (WinRT). Chargé seulement quand on en a besoin.
#include <set>
#include "interface.h"
#include <atomic>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.UI.Notifications.h>
#include <winrt/Windows.UI.Notifications.Management.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Storage.Streams.h>
using namespace winrt::Windows::Media::Control;
using namespace winrt::Windows::UI::Notifications;
using namespace winrt::Windows::UI::Notifications::Management;

template <class F> static void AuFond(F f) {
    std::thread([f] { try { winrt::init_apartment(); f(); } catch (winrt::hresult_error const& e) { static int n = 0; if (n++ < 5) Journal(L"winrt : %s", e.message().c_str()); } catch (...) {} winrt::uninit_apartment(); }).detach();
}
// celle qui joue d'abord, sinon celle que Windows met en avant
static GlobalSystemMediaTransportControlsSession Choix(GlobalSystemMediaTransportControlsSessionManager const& g) {
    auto joue = [](auto const& s) { return s.GetPlaybackInfo().PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing; }; auto c = g.GetCurrentSession(); if (c && joue(c)) return c; for (auto s : g.GetSessions()) if (joue(s)) return s; return c;
}
static GlobalSystemMediaTransportControlsSession Session() { return Choix(GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get()); }
void MediaLire(std::function<void(Media)> fini) {
    AuFond([fini] {
        Media m; if (auto s = Session()) {
            auto p = s.TryGetMediaPropertiesAsync().get(); m.titre = p.Title(); m.artiste = p.Artist(); m.app = s.SourceAppUserModelId(); m.la = !m.titre.empty();
            m.lecture = s.GetPlaybackInfo().PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
        }
        DansInterface([fini, m] { fini(m); });
    });
}
// Pochette ramenée à un carré de 116 points, et sa couleur moyenne
static void Pochette_(winrt::Windows::Storage::Streams::IRandomAccessStreamReference const& r, vector<uint32_t>& px, Coul& t) {
    if (!r) return; auto s = r.OpenReadAsync().get(); uint32_t n = (uint32_t)s.Size(); if (!n || n > 16000000) return; winrt::Windows::Storage::Streams::Buffer b(n); auto lu = s.ReadAsync(b, n, winrt::Windows::Storage::Streams::InputStreamOptions::None).get();
    ComPtr<IWICImagingFactory> w; ComPtr<IWICStream> st; ComPtr<IWICBitmapDecoder> d; ComPtr<IWICBitmapFrameDecode> f; ComPtr<IWICBitmapClipper> c; ComPtr<IWICBitmapScaler> e; ComPtr<IWICFormatConverter> k; UINT a = 0, h = 0; constexpr UINT N = 116; if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&w))) || FAILED(w->CreateStream(&st)) || FAILED(st->InitializeFromMemory(lu.data(), lu.Length())) || FAILED(w->CreateDecoderFromStream(st.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &d)) || FAILED(d->GetFrame(0, &f))) return;
    f->GetSize(&a, &h); UINT q = std::min(a, h); if (!q) return; WICRect z{ (int)(a - q) / 2, (int)(h - q) / 2, (int)q, (int)q }; w->CreateBitmapClipper(&c); w->CreateBitmapScaler(&e); w->CreateFormatConverter(&k); px.resize(N * N); if (FAILED(c->Initialize(f.Get(), &z)) || FAILED(e->Initialize(c.Get(), N, N, WICBitmapInterpolationModeFant)) || FAILED(k->Initialize(e.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) || FAILED(k->CopyPixels(nullptr, N * 4, N * N * 4, (BYTE*)px.data()))) { px.clear(); return; }
    double r_ = 0, v = 0, l = 0, p = 1; for (auto x : px) { double R_ = (x >> 16) & 255, G = (x >> 8) & 255, B = x & 255, sat = std::max({ R_, G, B }) - std::min({ R_, G, B }) + 4; r_ += R_ * sat; v += G * sat; l += B * sat; p += sat; } t = { (float)(r_ / p / 255), (float)(v / p / 255), (float)(l / p / 255), 1 };
}
// Un seul fil, réveillé par les évènements de Windows
void MediaSuivre(std::function<void(Media)> f) {
    std::thread([f] {
        winrt::init_apartment(); HANDLE ev = CreateEventW(nullptr, FALSE, TRUE, nullptr); auto sonner = [ev](auto&&...) { SetEvent(ev); };
        for (;;) { try {
            auto g = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get(); std::atomic<bool> neuf{ true }; auto r1 = g.SessionsChanged(winrt::auto_revoke, [&neuf, ev](auto&&...) { neuf = true; SetEvent(ev); }); auto r2 = g.CurrentSessionChanged(winrt::auto_revoke, [&neuf, ev](auto&&...) { neuf = true; SetEvent(ev); });
            using S = GlobalSystemMediaTransportControlsSession; vector<S> tenues; vector<S::MediaPropertiesChanged_revoker> a; vector<S::PlaybackInfoChanged_revoker> b; vector<S::TimelinePropertiesChanged_revoker> c; wstring avant; bool image = false; int essais = 0;
            for (;;) {
                if (neuf.exchange(false)) { a.clear(); b.clear(); c.clear(); tenues.clear(); for (auto s : g.GetSessions()) { a.push_back(s.MediaPropertiesChanged(winrt::auto_revoke, sonner)); b.push_back(s.PlaybackInfoChanged(winrt::auto_revoke, sonner)); c.push_back(s.TimelinePropertiesChanged(winrt::auto_revoke, sonner)); tenues.push_back(s); } }
                Media m; vector<uint32_t> px; try { if (auto s = Choix(g)) {
                    auto p = s.TryGetMediaPropertiesAsync().get(); m.titre = p.Title(); m.artiste = p.Artist(); m.app = s.SourceAppUserModelId(); m.la = !m.titre.empty(); m.lecture = s.GetPlaybackInfo().PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
                    auto t = s.GetTimelineProperties(); double o = t.StartTime().count() / 1e7; m.duree = t.EndTime().count() / 1e7 - o; m.pos = t.Position().count() / 1e7 - o; double vieux = (winrt::clock::now() - t.LastUpdatedTime()).count() / 1e7; if (m.lecture && vieux > 0 && vieux < 86400) m.pos += vieux; if (m.duree > 86400 || m.duree < 0) m.duree = 0;
                    wstring cle = m.app + L"|" + m.titre + L"|" + m.artiste; if (cle != avant) { avant = cle; image = false; essais = 0; } if (!image && essais < 4) { essais++; try { Pochette_(p.Thumbnail(), px, m.teinte); } catch (...) {} image = !px.empty(); if (!image && essais == 1) { std::thread([ev] { Sleep(1200); SetEvent(ev); }).detach(); } } else m.pareil = image;
                } } catch (winrt::hresult_error const&) {}
                DansInterface([f, m, px]() mutable { m.quand = Maintenant(); if (!px.empty()) m.image = BitmapDe(px.data(), 116, 116); f(m); }); WaitForSingleObject(ev, INFINITE); Sleep(70);
            }
        } catch (winrt::hresult_error const& e) { static bool dit = false; if (!dit) Journal(L"média : 0x%08x", (unsigned)e.code()); dit = true; } catch (...) {} Sleep(10000); }
    }).detach();
}
void MediaAller(double p) { AuFond([p] { if (auto s = Session()) s.TryChangePlaybackPositionAsync((int64_t)((p + s.GetTimelineProperties().StartTime().count() / 1e7) * 1e7)).get(); }); }
void MediaAction(int a) { AuFond([a] { if (auto s = Session()) { if (a == 0) s.TryTogglePlayPauseAsync().get(); else if (a == 1) s.TrySkipNextAsync().get(); else s.TrySkipPreviousAsync().get(); } }); }

static std::map<unsigned, bool> g_vus; static bool g_premier = true;
// Windows garde parfois une notification malgré la demande : Nacre retient ce qui a été effacé et ne le remontre jamais
static std::set<std::pair<unsigned, int64_t>> g_effaces; static bool g_effLus = false;
static wstring FicEffaces() { return Donnees() + L"\\avis-effaces.txt"; }
static void EffacesLire() { if (g_effLus) return; g_effLus = true; std::string s = LireFichier(FicEffaces()); const char* p = s.c_str(); unsigned i; long long n; int k; while (sscanf_s(p, "%u %lld%n", &i, &n, &k) == 2) { g_effaces.insert({ i, n }); p += k; } }
static void EffacesEcrire() { std::string s; for (auto& e : g_effaces) s += std::to_string(e.first) + " " + std::to_string(e.second) + "\n"; EcrireFichier(FicEffaces(), s); }
void AvisLire() {
    if (g_essai) return;
    AuFond([] {
        auto l = UserNotificationListener::Current(); if (auto s = l.RequestAccessAsync().get(); s != UserNotificationListenerAccessStatus::Allowed) { static bool dit = false; if (!dit) { dit = true; Journal(L"notifications : accès refusé (%d)", (int)s); } return; }
        vector<UnAvis> v;
        for (auto n : l.GetNotificationsAsync(NotificationKinds::Toast).get()) try {
            UnAvis a; a.id = n.Id(); a.ne = n.CreationTime().time_since_epoch().count(); try { auto i = n.AppInfo(); a.source = L"app:" + wstring(i.AppUserModelId()); a.app = i.DisplayInfo().DisplayName(); } catch (...) {}
            if (auto b = n.Notification().Visual().GetBinding(KnownNotificationBindings::ToastGeneric())) for (auto t : b.GetTextElements()) { wstring x{ t.Text() }; if (x.empty()) continue; if (a.titre.empty()) a.titre = x; else a.texte += (a.texte.empty() ? L"" : L" ") + x; }
            if (a.titre.empty()) a.titre = a.app; if (a.titre.empty()) continue;
            FILETIME f = winrt::clock::to_file_time(n.CreationTime()), lo; SYSTEMTIME t; FileTimeToLocalFileTime(&f, &lo); FileTimeToSystemTime(&lo, &t); a.quand = Format(L"%02d:%02d", t.wHour, t.wMinute); v.push_back(a);
        } catch (...) {}
        std::reverse(v.begin(), v.end());
        DansInterface([tous = v] {
            EffacesLire(); vector<UnAvis> v; std::set<std::pair<unsigned, int64_t>> la; for (auto& a : tous) if (g_effaces.count({ a.id, a.ne })) la.insert({ a.id, a.ne }); else v.push_back(a);
            if (!tous.empty() && la.size() != g_effaces.size()) { g_effaces = la; EffacesEcrire(); }          // les autres ont bien quitté Windows
            for (auto& a : v) if (!g_vus.count(a.id)) { g_vus[a.id] = true; if (!g_premier) { UnAvis q = a; if (!ClavierCede()) Avis_(a.app, a.titre, a.texte, a.source, [q] { AvisRetirer(q.id); if (q.source.size() > 4) LancerApp(q.source.substr(4)); }); } }
            g_premier = false; bool c = g_avis.size() != v.size(); g_avis = v; if (c) { BarresRedessiner(); CalendrierSuivre(); }
        });
    });
}
void AvisRetirer(unsigned id) {
    EffacesLire(); vector<unsigned> ids; for (auto& a : g_avis) if (!id || a.id == id) { ids.push_back(a.id); g_effaces.insert({ a.id, a.ne }); }
    g_avis.erase(std::remove_if(g_avis.begin(), g_avis.end(), [id](auto& a) { return !id || a.id == id; }), g_avis.end()); if (g_essai || ids.empty()) return; EffacesEcrire();
    AuFond([ids] { auto l = UserNotificationListener::Current(); int rate = 0; for (auto i : ids) try { l.RemoveNotification(i); } catch (...) { rate++; } Journal(L"notifications : %d effacées, %d gardées par Windows", (int)ids.size() - rate, rate); });
}
// Windows écrit chaque notification dans sa base : on attend ce signal au lieu d'interroger en boucle.
void AvisDebut() {
    if (g_essai) return;
    std::thread([] {
        HANDLE h = FindFirstChangeNotificationW((Env(L"LOCALAPPDATA") + L"\\Microsoft\\Windows\\Notifications").c_str(), FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE);
        if (h == INVALID_HANDLE_VALUE) return; DansInterface([] { AvisLire(); });
        while (WaitForSingleObject(h, INFINITE) == WAIT_OBJECT_0) { Sleep(350); FindNextChangeNotification(h); DansInterface([] { AvisLire(); }); Sleep(1500); }
    }).detach();
}
