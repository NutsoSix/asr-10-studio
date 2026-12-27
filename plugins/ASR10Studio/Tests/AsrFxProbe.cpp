// Lists ASR-10 effect files as the engine sees them: AsrFxProbe <file>...
#include "../Source/Esp.h"
#include <cstdio>
#include <fstream>
#include <iterator>
int main (int c, char** v)
{
    for (int i = 1; i < c; ++i)
    {
        std::ifstream s (v[i], std::ios::binary); std::vector<uint8_t> d { std::istreambuf_iterator<char> (s), {} };
        eps::EffectRom rom; if (! rom.addFile (d)) { printf ("BAD %s\n", v[i]); continue; }
        const auto& p = rom.programs[0]; int n = 0, g = 0; for (auto x : p.instr) n += x != 0; for (auto x : p.gpr) g += x != 0;
        printf ("%-14s instr %3d gpr %3d table %d rate %.0f params %d\n", p.name.c_str(), n, g, (int) p.table.size(), p.rate, (int) p.params.size());
        for (size_t k = 0; k < p.params.size(); ++k) { auto& f = p.params[k]; printf ("   %-24s %4d..%-5d pos %02x type?%s  vals", f.name.c_str(), f.lo, f.hi, f.pos, f.wide ? " wide" : ""); for (auto& w : p.variations) printf (" %d", w[k]); printf ("   map"); for (size_t j = 0; j < f.map.size() && j < 14; ++j) printf (" %02x", f.map[j]); puts (""); }
        for (auto& w : p.variationNames) printf ("   var %s\n", w.c_str());
    }
}
