// Média en cours et notifications des apps (WinRT). Chargé seulement quand on en a besoin.
#include "interface.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.UI.Notifications.h>
#include <winrt/Windows.UI.Notifications.Management.h>
#include <winrt/Windows.ApplicationModel.h>
using namespace winrt::Windows::Media::Control;
using namespace winrt::Windows::UI::Notifications;
using namespace winrt::Windows::UI::Notifications::Management;

template <class F> static void AuFond(F f) {
    std::thread([f] { try { winrt::init_apartment(); f(); } catch (winrt::hresult_error const& e) { static int n = 0; if (n++ < 5) Journal(L"winrt : %s", e.message().c_str()); } catch (...) {} winrt::uninit_apartment(); }).detach();
}
static GlobalSystemMediaTransportControlsSession Session() { return GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get().GetCurrentSession(); }
void MediaLire(std::function<void(Media)> fini) {
    AuFond([fini] {
        Media m; if (auto s = Session()) {
            auto p = s.TryGetMediaPropertiesAsync().get(); m.titre = p.Title(); m.artiste = p.Artist(); m.app = s.SourceAppUserModelId(); m.la = !m.titre.empty();
            m.lecture = s.GetPlaybackInfo().PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
        }
        DansInterface([fini, m] { fini(m); });
    });
}
void MediaAction(int a) { AuFond([a] { if (auto s = Session()) { if (a == 0) s.TryTogglePlayPauseAsync().get(); else if (a == 1) s.TrySkipNextAsync().get(); else s.TrySkipPreviousAsync().get(); } }); }

static std::map<unsigned, bool> g_vus; static bool g_premier = true;
void AvisLire() {
    if (g_essai) return;
    AuFond([] {
        auto l = UserNotificationListener::Current(); if (l.RequestAccessAsync().get() != UserNotificationListenerAccessStatus::Allowed) return;
        vector<UnAvis> v;
        for (auto n : l.GetNotificationsAsync(NotificationKinds::Toast).get()) try {
            UnAvis a; a.id = n.Id(); try { auto i = n.AppInfo(); a.source = L"app:" + wstring(i.AppUserModelId()); a.app = i.DisplayInfo().DisplayName(); } catch (...) {}
            if (auto b = n.Notification().Visual().GetBinding(KnownNotificationBindings::ToastGeneric())) for (auto t : b.GetTextElements()) { wstring x{ t.Text() }; if (x.empty()) continue; if (a.titre.empty()) a.titre = x; else a.texte += (a.texte.empty() ? L"" : L" ") + x; }
            if (a.titre.empty()) a.titre = a.app; if (a.titre.empty()) continue;
            FILETIME f = winrt::clock::to_file_time(n.CreationTime()), lo; SYSTEMTIME t; FileTimeToLocalFileTime(&f, &lo); FileTimeToSystemTime(&lo, &t); a.quand = Format(L"%02d:%02d", t.wHour, t.wMinute); v.push_back(a);
        } catch (...) {}
        std::reverse(v.begin(), v.end());
        DansInterface([v] {
            for (auto& a : v) if (!g_vus.count(a.id)) { g_vus[a.id] = true; if (!g_premier) { UnAvis q = a; Avis_(a.app, a.titre, a.texte, a.source, [q] { AvisRetirer(q.id); if (q.source.size() > 4) LancerApp(q.source.substr(4)); }); } }
            g_premier = false; bool c = g_avis.size() != v.size(); g_avis = v; if (c) BarresRedessiner();
        });
    });
}
void AvisRetirer(unsigned id) {
    if (id) g_avis.erase(std::remove_if(g_avis.begin(), g_avis.end(), [id](auto& a) { return a.id == id; }), g_avis.end());
    if (!g_essai) AuFond([id] { auto l = UserNotificationListener::Current(); if (id) l.RemoveNotification(id); else l.ClearNotifications(); });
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
