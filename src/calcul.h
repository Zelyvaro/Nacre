// Calculs écrits en toutes lettres : la recherche du menu et la calculatrice.
#pragma once
#include "base.h"
struct Calcul {
    const wchar_t* p; bool ok = true;
    void sp() { while (*p == L' ') p++; }
    double fact() {
        sp();
        if (*p == L'(') { p++; double v = som(); sp(); if (*p == L')') p++; else ok = false; return v; }
        if (*p == L'-') { p++; return -fact(); }
        wstring n; while (iswdigit(*p) || *p == L'.' || *p == L',') { n += *p == L',' ? L'.' : *p; p++; }
        if (n.empty()) { ok = false; return 0; }
        double v = _wtof(n.c_str()); sp(); if (*p == L'%') { p++; v /= 100; }
        return v;
    }
    double puis() { double v = fact(); sp(); if (*p == L'^') { p++; v = pow(v, puis()); } return v; }
    double prod() { double v = puis(); for (;;) { sp(); if (*p == L'*' || *p == L'x' || *p == L'×') { p++; v *= puis(); } else if (*p == L'/' || *p == L':') { p++; double d = puis(); if (d == 0) ok = false; else v /= d; } else return v; } }
    double som() { double v = prod(); for (;;) { sp(); if (*p == L'+') { p++; v += prod(); } else if (*p == L'-') { p++; v -= prod(); } else return v; } }
};
inline bool Calculer(const wstring& s, wstring& r) {
    if (s.find_first_of(L"+-*/x×:^%") == wstring::npos || s.find_first_of(L"0123456789") == wstring::npos) return false;
    Calcul c{ s.c_str() }; double v = c.som(); c.sp();
    if (!c.ok || *c.p) return false;
    r = Format(L"%.10g", v); for (auto& x : r) if (x == L'.') x = L',';
    return true;
}
