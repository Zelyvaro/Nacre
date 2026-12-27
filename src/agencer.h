// Disposition des écrans : où se pose celui qu'on déplace, et comment les autres lui font de la place. Sans dépendance, pour être essayé seul.
#pragma once
#include <windows.h>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace Agence {
using V = std::vector<RECT>;
inline int Lg(const RECT& r) { return r.right - r.left; }
inline int Ht(const RECT& r) { return r.bottom - r.top; }
inline RECT De(const RECT& r, int dx, int dy) { return { r.left + dx, r.top + dy, r.right + dx, r.bottom + dy }; }
inline bool Croise(const RECT& a, const RECT& b) { return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom; }
// bord contre bord : la souris peut passer de l'un à l'autre
inline bool Contre(const RECT& a, const RECT& b) {
    return ((a.right == b.left || b.right == a.left) && a.top < b.bottom && b.top < a.bottom) || ((a.bottom == b.top || b.bottom == a.top) && a.left < b.right && b.left < a.right);
}
inline std::vector<int> Ensemble(const V& v, int de, int sauf = -1) {      // ceux qu'on atteint depuis « de »
    std::vector<int> e{ de }; std::vector<char> vu(v.size()); vu[de] = 1;
    for (size_t k = 0; k < e.size(); k++) for (int j = 0; j < (int)v.size(); j++) if (!vu[j] && j != sauf && Contre(v[e[k]], v[j])) { vu[j] = 1; e.push_back(j); }
    return e;
}
inline bool Valide(const V& v) {
    for (size_t a = 0; a < v.size(); a++) for (size_t b = a + 1; b < v.size(); b++) if (Croise(v[a], v[b])) return false;
    return v.empty() || Ensemble(v, 0).size() == v.size();
}
// l'écran « sauf » retiré, les autres se resserrent autour de « ancre »
inline bool Serrer(V& v, int ancre, int sauf) {
    for (size_t tour = 0; tour < v.size(); tour++) {
        auto e = Ensemble(v, ancre, sauf); if (e.size() + 1 >= v.size()) return true;
        std::vector<char> la(v.size()); for (int j : e) la[j] = 1;
        double mieux = 1e18; V garde;
        for (int j = 0; j < (int)v.size(); j++) if (!la[j] && j != sauf) for (int s : e) {
            const RECT &a = v[s], &b = v[j]; int dx = b.left >= a.right ? a.right - b.left : b.right <= a.left ? a.left - b.right : 0, dy = b.top >= a.bottom ? a.bottom - b.top : b.bottom <= a.top ? a.top - b.bottom : 0;
            if (dx && dy) { if (std::abs(dx) >= std::abs(dy)) dy = a.top - b.top; else dx = a.left - b.left; }
            V t = v; auto g = Ensemble(v, j, sauf); for (int q : g) t[q] = De(v[q], dx, dy);
            bool bon = true; for (int q : g) for (int z = 0; z < (int)t.size(); z++) if (z != sauf && z != q && Croise(t[q], t[z])) bon = false;
            double c = std::abs(dx) + std::abs(dy); if (bon && c < mieux) { mieux = c; garde = t; }
        }
        if (garde.empty()) return false; v = garde;
    }
    return false;
}
// v : écrans actuels ; i : celui qu'on tient ; cx, cy : là où on tient son centre. Rend la disposition la plus proche de ce geste.
inline V Poser(const V& v, int i, double cx, double cy) {
    int n = (int)v.size(); if (n < 2) return v; int w = Lg(v[i]), h = Ht(v[i]); double dx = cx - w / 2., dy = cy - h / 2.;
    std::vector<V> bases{ v }; for (int a = 0; a < n; a++) if (a != i) { V b = v; if (Serrer(b, a, i)) bases.push_back(b); }
    V res = v; double mieux = 1e18;
    auto cale = [](double p, int t, int a, int b) {      // le long du bord : aimanté aux deux coins et au milieu, sinon libre
        int s[] = { a, b - t, (a + b - t) / 2 }; int k = s[0]; for (int q : s) if (fabs(p - q) < fabs(p - k)) k = q; if (fabs(p - k) < t * .2) return k;
        int m = std::min(t, b - a) / 4; return (int)std::lround(std::min(std::max(p, (double)a - t + m), (double)b - m));
    };
    for (auto& b : bases) for (int t = 0; t < n; t++) if (t != i) for (int cote = 0; cote < 4; cote++) for (int pousse = 0; pousse < 2; pousse++) {
        V e = b; const RECT T = b[t]; int px, py;
        if (cote < 2) { px = cote ? T.right : T.left - w; py = cale(dy, h, T.top, T.bottom); } else { py = cote == 3 ? T.bottom : T.top - h; px = cale(dx, w, T.left, T.right); }
        if (pousse) for (int j = 0; j < n; j++) if (j != i && j != t) {
            double mx = (b[j].left + b[j].right) / 2., my = (b[j].top + b[j].bottom) / 2.;
            if (cote == 0 && mx < T.left) e[j] = De(b[j], -w, 0); else if (cote == 1 && mx > T.right) e[j] = De(b[j], w, 0);
            else if (cote == 2 && my < T.top) e[j] = De(b[j], 0, -h); else if (cote == 3 && my > T.bottom) e[j] = De(b[j], 0, h);
        }
        e[i] = { px, py, px + w, py + h }; if (!Valide(e)) continue;
        double c = hypot(px - dx, py - dy); for (int j = 0; j < n; j++) if (j != i) c += .25 * hypot(e[j].left - v[j].left, e[j].top - v[j].top);
        if (c < mieux - .5) { mieux = c; res = e; }
    }
    return res;
}
}
