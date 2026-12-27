#pragma once
// A small 68000, enough to run the parameter code stored inside an Ensoniq effect file.
// The code turns a front-panel value into signal-processor registers and calls the OS only to write one.
// No timing, no exceptions: anything unknown stops the run and is reported in `fault`.
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace eps
{
class M68k
{
public:
    static constexpr uint32_t kBase = 0x100000, kRam = 0x200000, kRamSize = 0x1000, kStop = 0xdead0;
    std::array<uint32_t, 8> d {}, a {};
    uint32_t pc = 0; bool X = false, N = false, Z = false, V = false, C = false;
    uint32_t fault = 0; uint16_t faultOp = 0;
    std::vector<uint8_t> image;                               // the effect file, writable (some code keeps state in it)
    std::array<uint8_t, kRamSize> ram {};                     // values, stack
    std::array<uint8_t, 0x100> low {};                        // the OS's scratch words at $8000
    std::function<bool (uint32_t)> osCall;                    // absolute calls below 64 K; false = unknown

    // Runs a subroutine until its RTS. Returns false on a fault or a runaway.
    bool call (uint32_t address, int limit = 20000)
    {
        a[7] = kRam + kRamSize - 16; fault = 0; push32 (kStop); pc = address;
        for (int i = 0; i < limit; ++i) { if (pc == kStop) return true; step(); if (fault != 0) return false; }
        fault = pc; faultOp = 0xffff; return false;
    }

    uint32_t rd (uint32_t ad, int n)
    {
        ad &= 0xffffff; uint32_t v = 0;
        for (int i = 0; i < n; ++i, ++ad) v = v << 8 | (ad >= kBase && ad - kBase < image.size() ? image[ad - kBase] : ad >= kRam && ad - kRam < kRamSize ? ram[ad - kRam] : (ad & 0xffff) >= 0x8000 && (ad & 0xffff) < 0x8100 && (ad < 0x10000 || ad >= 0xff0000) ? low[ad & 0xff] : uint8_t (0));
        return v;
    }
    void wr (uint32_t ad, uint32_t v, int n)
    {
        ad &= 0xffffff;
        for (int i = n - 1; i >= 0; --i, ++ad)
        {
            const auto b = (uint8_t) (v >> (8 * i));
            if (ad >= kBase && ad - kBase < image.size()) image[ad - kBase] = b; else if (ad >= kRam && ad - kRam < kRamSize) ram[ad - kRam] = b; else if ((ad & 0xffff) >= 0x8000 && (ad & 0xffff) < 0x8100 && (ad < 0x10000 || ad >= 0xff0000)) low[ad & 0xff] = b;
        }
    }

private:
    uint32_t start = 0; uint16_t op = 0;
    struct Ea { int kind; uint32_t at; };                     // 0 Dn, 1 An, 2 memory, 3 immediate
    static uint32_t mask (int n) { return n == 4 ? 0xffffffffu : n == 2 ? 0xffffu : 0xffu; }
    static uint32_t top (int n) { return n == 4 ? 0x80000000u : n == 2 ? 0x8000u : 0x80u; }
    static uint32_t sx (uint32_t v, int n) { return n == 1 ? (uint32_t) (int32_t) (int8_t) v : n == 2 ? (uint32_t) (int32_t) (int16_t) v : v; }
    uint32_t fetch (int n) { const auto v = rd (pc, n); pc += (uint32_t) n; return v; }
    void push32 (uint32_t v) { a[7] -= 4; wr (a[7], v, 4); }
    uint32_t pop32() { const auto v = rd (a[7], 4); a[7] += 4; return v; }
    void bad() { if (fault == 0) { fault = start; faultOp = op; } }
    void nz (uint32_t v, int n) { N = (v & top (n)) != 0; Z = (v & mask (n)) == 0; }
    void logic (uint32_t v, int n) { nz (v, n); V = C = false; }

    uint32_t indexed (uint32_t base)
    {
        const auto e = fetch (2); const auto r = (e >> 12) & 7; uint32_t x = e & 0x8000 ? a[r] : d[r];
        if (! (e & 0x800)) x = sx (x, 2);
        if (e & 0x700) bad();                                 // scaled modes belong to later processors
        return base + x + sx (e & 0xff, 1);
    }
    Ea ea (int mode, int r, int n)
    {
        const uint32_t s = n == 1 && r == 7 ? 2u : (uint32_t) n; const auto R = (size_t) r;
        switch (mode)
        {
            case 0: return { 0, (uint32_t) r };
            case 1: return { 1, (uint32_t) r };
            case 2: return { 2, a[R] };
            case 3: { const auto t = a[R]; a[R] += s; return { 2, t }; }
            case 4: a[R] -= s; return { 2, a[R] };
            case 5: { const auto o = sx (fetch (2), 2); return { 2, a[R] + o }; }
            case 6: return { 2, indexed (a[R]) };
            default: break;
        }
        const auto here = pc;
        switch (r)
        {
            case 0: return { 2, sx (fetch (2), 2) & 0xffffff };
            case 1: return { 2, fetch (4) };
            case 2: return { 2, here + sx (fetch (2), 2) };
            case 3: return { 2, indexed (here) };
            case 4: { const auto v = n == 4 ? fetch (4) : fetch (2) & mask (n); return { 3, v }; }
            default: bad(); return { 3, 0 };
        }
    }
    uint32_t get (const Ea& e, int n)
    {
        switch (e.kind) { case 0: return d[e.at] & mask (n); case 1: return a[e.at] & mask (n); case 2: return rd (e.at, n); default: return e.at & mask (n); }
    }
    void put (const Ea& e, uint32_t v, int n)
    {
        if (e.kind == 0) d[e.at] = (d[e.at] & ~mask (n)) | (v & mask (n));
        else if (e.kind == 1) a[e.at] = sx (v & mask (n), n);
        else if (e.kind == 2) wr (e.at, v, n); else bad();
    }
    uint32_t add (uint32_t x, uint32_t y, int n, uint32_t c = 0)
    {
        x &= mask (n); y &= mask (n); const uint64_t t = (uint64_t) x + y + c; const auto r = (uint32_t) t & mask (n);
        C = X = t > mask (n); V = ((x ^ r) & (y ^ r) & top (n)) != 0; nz (r, n); return r;
    }
    uint32_t sub (uint32_t x, uint32_t y, int n, bool keepX = false, uint32_t c = 0)      // x - y
    {
        x &= mask (n); y &= mask (n); const auto r = (x - y - c) & mask (n);
        C = (uint64_t) y + c > x; if (! keepX) X = C; V = ((x ^ y) & (x ^ r) & top (n)) != 0; nz (r, n); return r;
    }
    bool cond (int c) const
    {
        switch (c)
        {
            case 0: return true; case 1: return false; case 2: return ! C && ! Z; case 3: return C || Z; case 4: return ! C; case 5: return C;
            case 6: return ! Z; case 7: return Z; case 8: return ! V; case 9: return V; case 10: return ! N; case 11: return N;
            case 12: return N == V; case 13: return N != V; case 14: return N == V && ! Z; default: return Z || N != V;
        }
    }
    uint32_t shift (uint32_t v, int cnt, int type, bool left, int n)
    {
        const auto m = mask (n), t = top (n); v &= m; V = false; C = type == 2 && cnt > 0 ? X : false; const auto sign = v & t;
        for (int i = 0; i < cnt; ++i)
        {
            const bool out = (v & (left ? t : 1u)) != 0; const bool x = X;
            v = left ? (v << 1) & m : v >> 1;
            if (type == 0) { if (! left) v |= sign; else if ((v & t) != sign) V = true; }
            if (type == 2 && x) v |= left ? 1u : t;
            if (type == 3 && out) v |= left ? 1u : t;
            C = out; if (type != 3) X = out;
        }
        nz (v, n); return v;
    }
    void jump (uint32_t to, bool sub_)
    {
        if (sub_) push32 (pc);
        if ((to & 0xffffff) < 0x10000 || (to & 0xff0000) == 0xff0000)
        {
            if (! osCall || ! osCall (to & 0xffff)) { bad(); return; }
            pc = pop32();                                      // the OS routine returns to whoever is on the stack
        }
        else pc = to;
    }

    void step()
    {
        start = pc; if (pc & 1 || pc - kBase >= image.size()) { bad(); return; }
        op = (uint16_t) fetch (2); const int mode = (op >> 3) & 7, r = op & 7, x = (op >> 9) & 7; const auto R = (size_t) r, X9 = (size_t) x;
        const int sz = (op >> 6) & 3, n = sz == 0 ? 1 : sz == 1 ? 2 : 4;
        switch (op >> 12)
        {
            case 0:
            {
                if (op & 0x100 || (op & 0xf00) == 0x800)       // bit operations
                {
                    if (mode == 1) { bad(); return; }
                    const auto b = op & 0x100 ? d[X9] : fetch (2) & 0xff; const int w = mode == 0 ? 4 : 1; const auto e = ea (mode, r, w); auto v = get (e, w); const auto m = 1u << (b & (w == 4 ? 31u : 7u));
                    Z = (v & m) == 0; if (sz == 1) v ^= m; else if (sz == 2) v &= ~m; else if (sz == 3) v |= m; if (sz != 0) put (e, v, w); return;
                }
                if (sz == 3) { bad(); return; }
                const auto im = n == 4 ? fetch (4) : fetch (2) & mask (n); if (mode == 7 && r == 4) { bad(); return; }
                const auto e = ea (mode, r, n); const auto v = get (e, n); uint32_t o = 0;
                switch (x) { case 0: logic (o = v | im, n); break; case 1: logic (o = v & im, n); break; case 2: o = sub (v, im, n); break; case 3: o = add (v, im, n); break; case 5: logic (o = v ^ im, n); break; case 6: sub (v, im, n, true); return; default: bad(); return; }
                put (e, o, n); return;
            }
            case 1: case 2: case 3:
            {
                const int w = (op >> 12) == 1 ? 1 : (op >> 12) == 3 ? 2 : 4; const auto v = get (ea (mode, r, w), w); const auto e = ea ((op >> 6) & 7, x, w); put (e, v, w); if (e.kind != 1) logic (v, w); return;
            }
            case 4:
            {
                if ((op & 0x1c0) == 0x1c0) { const auto e = ea (mode, r, 4); if (e.kind != 2) bad(); else a[X9] = e.at; return; }
                if (op == 0x4e75) { pc = pop32(); return; }
                if (op == 0x4e71) return;
                if ((op & 0xff80) == 0x4e80) { const auto e = ea (mode, r, 4); if (e.kind != 2) bad(); else jump (e.at, (op & 0x40) == 0); return; }
                if ((op & 0xfff8) == 0x4e50) { push32 (a[R]); a[R] = a[7]; a[7] += sx (fetch (2), 2); return; }      // LINK
                if ((op & 0xfff8) == 0x4e58) { a[7] = a[R]; a[R] = pop32(); return; }                                   // UNLK
                if ((op & 0xfff8) == 0x4840) { d[R] = d[R] >> 16 | d[R] << 16; logic (d[R], 4); return; }
                if ((op & 0xfff8) == 0x4880) { put ({ 0, (uint32_t) r }, sx (d[R], 1), 2); logic (d[R], 2); return; }
                if ((op & 0xfff8) == 0x48c0) { d[R] = sx (d[R], 2); logic (d[R], 4); return; }
                if ((op & 0xfb80) == 0x4880) { movem (mode, r); return; }
                if (sz == 3) { bad(); return; }
                const auto e = ea (mode, r, n); const auto v = get (e, n);
                switch (op & 0xf00)
                {
                    case 0x000: { const bool z = Z; const auto o = sub (0, v, n, false, X ? 1u : 0u); Z = o == 0 && z; put (e, o, n); return; }
                    case 0x200: put (e, 0, n); logic (0, n); return;
                    case 0x400: put (e, sub (0, v, n), n); return;
                    case 0x600: put (e, ~v, n); logic (~v, n); return;
                    case 0xa00: logic (v, n); return;
                    default: bad(); return;
                }
            }
            case 5:
            {
                if (sz == 3)
                {
                    const bool c = cond ((op >> 8) & 15);
                    if (mode == 1) { const auto here = pc; const auto o = sx (fetch (2), 2); if (! c) { const auto k = (d[R] - 1) & 0xffff; d[R] = (d[R] & 0xffff0000u) | k; if (k != 0xffff) pc = here + o; } return; }
                    put (ea (mode, r, 1), c ? 0xff : 0, 1); return;
                }
                const uint32_t q = x == 0 ? 8u : (uint32_t) x;
                if (mode == 1) { a[R] += op & 0x100 ? 0u - q : q; return; }
                const auto e = ea (mode, r, n); const auto v = get (e, n); put (e, op & 0x100 ? sub (v, q, n) : add (v, q, n), n); return;
            }
            case 6:
            {
                const auto here = pc; const int c = (op >> 8) & 15; uint32_t o = sx (op & 0xff, 1); if ((op & 0xff) == 0) o = sx (fetch (2), 2);
                if (c == 1) jump (here + o, true); else if (cond (c)) pc = here + o; return;
            }
            case 7: if (op & 0x100) { bad(); return; } d[X9] = sx (op & 0xff, 1); logic (d[X9], 4); return;
            case 8: case 12:
            {
                if (sz == 3)
                {
                    const auto v = get (ea (mode, r, 2), 2); const bool s = (op & 0x100) != 0;
                    if ((op >> 12) == 12) { d[X9] = s ? (uint32_t) ((int32_t) (int16_t) d[X9] * (int32_t) (int16_t) v) : (d[X9] & 0xffff) * v; logic (d[X9], 4); return; }
                    if (v == 0) { bad(); return; }
                    if (s) { const auto y = (int64_t) (int32_t) d[X9], w = (int64_t) (int16_t) v, q = y / w; if (q > 32767 || q < -32768) { V = true; C = false; return; } d[X9] = (uint32_t) (y % w) << 16 | ((uint32_t) q & 0xffff); }
                    else { const auto q = d[X9] / v; if (q > 0xffff) { V = true; C = false; return; } d[X9] = (d[X9] % v) << 16 | q; }
                    logic (d[X9], 2); return;
                }
                if ((op & 0x100) && mode < 2)
                {
                    if ((op >> 12) == 12 && ((op & 0x1f8) == 0x140)) { std::swap (d[X9], d[R]); return; }
                    if ((op >> 12) == 12 && ((op & 0x1f8) == 0x148)) { std::swap (a[X9], a[R]); return; }
                    if ((op >> 12) == 12 && ((op & 0x1f8) == 0x188)) { std::swap (d[X9], a[R]); return; }
                    bad(); return;                             // BCD
                }
                const auto e = ea (mode, r, n); const auto v = get (e, n), w = d[X9] & mask (n), o = (op >> 12) == 8 ? v | w : v & w; logic (o, n);
                if (op & 0x100) put (e, o, n); else put ({ 0, (uint32_t) x }, o, n); return;
            }
            case 9: case 13:
            {
                const bool plus = (op >> 12) == 13;
                if (sz == 3) { const int w = op & 0x100 ? 4 : 2; const auto v = sx (get (ea (mode, r, w), w), w); a[X9] += plus ? v : 0u - v; return; }
                if ((op & 0x100) && mode < 2)
                {
                    const bool z = Z; const auto s = ea (mode == 0 ? 0 : 4, r, n), t = ea (mode == 0 ? 0 : 4, x, n); const auto v = get (s, n), w = get (t, n); const auto o = plus ? add (w, v, n, X ? 1u : 0u) : sub (w, v, n, false, X ? 1u : 0u);
                    Z = o == 0 && z; put (t, o, n); return;
                }
                const auto e = ea (mode, r, n); const auto v = get (e, n), w = d[X9] & mask (n);
                if (op & 0x100) put (e, plus ? add (v, w, n) : sub (v, w, n), n); else put ({ 0, (uint32_t) x }, plus ? add (w, v, n) : sub (w, v, n), n); return;
            }
            case 11:
            {
                if (sz == 3) { const int w = op & 0x100 ? 4 : 2; const auto v = sx (get (ea (mode, r, w), w), w); sub (a[X9], v, 4, true); return; }
                if (op & 0x100)
                {
                    if (mode == 1) { const auto s = get (ea (3, r, n), n), t = get (ea (3, x, n), n); sub (t, s, n, true); return; }
                    const auto e = ea (mode, r, n); const auto o = get (e, n) ^ (d[X9] & mask (n)); logic (o, n); put (e, o, n); return;
                }
                const auto v = get (ea (mode, r, n), n); sub (d[X9], v, n, true); return;
            }
            case 14:
            {
                if (sz == 3) { const auto e = ea (mode, r, 2); put (e, shift (get (e, 2), 1, (op >> 9) & 3, (op & 0x100) != 0, 2), 2); return; }
                const int cnt = op & 0x20 ? (int) (d[X9] & 63) : x == 0 ? 8 : x; put ({ 0, (uint32_t) r }, shift (d[R], cnt, (op >> 3) & 3, (op & 0x100) != 0, n), n); return;
            }
            default: bad(); return;
        }
    }
    void movem (int mode, int r)
    {
        const auto list = fetch (2); const int n = op & 0x40 ? 4 : 2; const bool load = (op & 0x400) != 0; const auto R = (size_t) r;
        const auto reg = [&] (int i) -> uint32_t& { return i < 8 ? d[(size_t) i] : a[(size_t) i - 8]; };
        if (mode == 4) { if (load) { bad(); return; } auto ad = a[R]; for (int i = 0; i < 16; ++i) if (list & (1u << i)) { ad -= (uint32_t) n; wr (ad, reg (15 - i), n); } a[R] = ad; return; }
        uint32_t ad = 0; if (mode == 3) ad = a[R]; else { const auto e = ea (mode, r, n); if (e.kind != 2) { bad(); return; } ad = e.at; }
        for (int i = 0; i < 16; ++i) if (list & (1u << i)) { if (load) reg (i) = sx (rd (ad, n), n); else wr (ad, reg (i), n); ad += (uint32_t) n; }
        if (mode == 3) a[R] = ad;
    }
};
}
