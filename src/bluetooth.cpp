// Bluetooth par WinRT : la seule voie qui voit aussi bien les anciens appareils que les récents. Chargé à l'ouverture de la page.
#include "systeme.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Radios.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Devices.Bluetooth.h>
using namespace winrt::Windows::Devices::Radios;
using namespace winrt::Windows::Devices::Enumeration;
using namespace winrt::Windows::Devices::Bluetooth;

static void AuFond(std::function<void()> f, Fn rate) { std::thread([f, rate] { winrt::init_apartment(); try { f(); } catch (winrt::hresult_error const& e) { Journal(L"bluetooth : %s", e.message().c_str()); if (rate) rate(); } catch (...) { if (rate) rate(); } winrt::uninit_apartment(); }).detach(); }
static Radio LaRadio() { for (auto r : Radio::GetRadiosAsync().get()) if (r.Kind() == RadioKind::Bluetooth) return r; return nullptr; }
void BtLire(bool chercher, std::function<void(int, vector<Bt>)> fini) {
    AuFond([=] {
        vector<Bt> v; auto r = LaRadio(); int e = !r ? -1 : r.State() == RadioState::On; if (e == 1) for (bool lie : { true, false }) {
            if (!lie && !chercher) continue; auto pr = winrt::single_threaded_vector<winrt::hstring>({ L"System.Devices.Aep.IsConnected" });
            for (auto s : { BluetoothDevice::GetDeviceSelectorFromPairingState(lie), BluetoothLEDevice::GetDeviceSelectorFromPairingState(lie) }) for (auto d : DeviceInformation::FindAllAsync(s, pr, DeviceInformationKind::AssociationEndpoint).get()) { Bt b{ wstring(d.Id()), wstring(d.Name()), lie, false }; if (b.nom.empty()) continue; if (auto c = d.Properties().TryLookup(L"System.Devices.Aep.IsConnected")) b.connecte = winrt::unbox_value_or<bool>(c, false); bool la = false; for (auto& x : v) if (x.nom == b.nom && x.lie == b.lie) { la = true; x.connecte |= b.connecte; } if (!la) v.push_back(b); }
        } DansInterface([=] { fini(e, v); });
    }, [=] { DansInterface([=] { fini(-1, {}); }); });
}
void BtRadio(bool on, Fn fini) { AuFond([=] { if (auto r = LaRadio()) { Radio::RequestAccessAsync().get(); r.SetStateAsync(on ? RadioState::On : RadioState::Off).get(); } DansInterface(fini); }, [=] { DansInterface(fini); }); }
void BtLier(const wstring& id, std::function<bool(wstring)> code, std::function<void(bool)> fini) {
    AuFond([=] {
        auto d = DeviceInformation::CreateFromIdAsync(id, winrt::single_threaded_vector<winrt::hstring>(), DeviceInformationKind::AssociationEndpoint).get(); auto p = d.Pairing().Custom();
        p.PairingRequested([=](auto&&, DevicePairingRequestedEventArgs const& a) { if (a.PairingKind() == DevicePairingKinds::ConfirmOnly) { a.Accept(); return; } auto q = a.GetDeferral(); if (code(wstring(a.Pin()))) a.Accept(); q.Complete(); });
        auto r = p.PairAsync(DevicePairingKinds::ConfirmOnly | DevicePairingKinds::DisplayPin | DevicePairingKinds::ConfirmPinMatch).get(); bool ok = r.Status() == DevicePairingResultStatus::Paired || r.Status() == DevicePairingResultStatus::AlreadyPaired; DansInterface([=] { fini(ok); });
    }, [=] { DansInterface([=] { fini(false); }); });
}
void BtOter(const wstring& id, Fn fini) { AuFond([=] { DeviceInformation::CreateFromIdAsync(id).get().Pairing().UnpairAsync().get(); DansInterface(fini); }, [=] { DansInterface(fini); }); }
