// Prepara en PC las letras de font_add: vsfont <fuente.otf> <localization.csv> <salida fuente.bin> [px] [cjk]
// Con "cjk": solo las letras chinas del csv (fuente_cjk.bin, el motor la carga cuando hace falta una).
// Incluye las letras que salen en el csv (menos las chinas, salvo las del nombre del idioma) y las basicas latinas y cirilicas.
#define STB_TRUETYPE_IMPLEMENTATION
#include "../third_party/stb_truetype.h"
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <set>
#include <string>
#include <vector>
static std::string lee(const char* p) { std::string s; if (FILE* f = std::fopen(p, "rb")) { char b[65536]; size_t n; while ((n = std::fread(b, 1, sizeof b, f)) > 0) s.append(b, n); std::fclose(f); } return s; }
int main(int c, char** v) {
    if (c < 4) { std::printf("uso: vsfont fuente.otf localization.csv fuente.bin [px]\n"); return 1; }
    std::string otf = lee(v[1]), t = lee(v[2]); float px = c > 4 ? (float)std::atof(v[4]) : 24; const bool cjk = c > 5 && std::string(v[5]) == "cjk"; stbtt_fontinfo fi;
    if (otf.empty() || !stbtt_InitFont(&fi, (const unsigned char*)otf.data(), stbtt_GetFontOffsetForIndex((const unsigned char*)otf.data(), 0))) { std::printf("fuente no valida\n"); return 1; }
    std::set<uint32_t> cps; if (!cjk) for (uint32_t k = 32; k < 127; k++) cps.insert(k); for (uint32_t k = 160; k < 384; k++) cps.insert(k); for (uint32_t k = 0x400; k < 0x460; k++) cps.insert(k);
    if (!cjk) for (uint32_t k : {0x490u, 0x491u, 0x8BEDu, 0x8A00u}) cps.insert(k);
    for (size_t i = 0; i < t.size();) { unsigned char b = t[i]; int n = b < 0x80 ? 0 : b >> 5 == 6 ? 1 : b >> 4 == 14 ? 2 : b >> 3 == 30 ? 3 : 0; uint32_t k = n ? b & (0x3F >> n) : b; for (int q = 1; q <= n && i + q < t.size(); q++) k = k << 6 | (t[i + q] & 0x3F); i += n + 1; if (cjk ? k >= 0x2E80 : k >= 32 && k < 0x2E80) cps.insert(k); }
    float e = stbtt_ScaleForMappingEmToPixels(&fi, px); int as, de, lg; stbtt_GetFontVMetrics(&fi, &as, &de, &lg);
    struct G { uint32_t cp; int32_t x, y, w, h, xo, yo; float adv; }; std::vector<G> gl; std::vector<std::vector<uint8_t>> im; const int W = cjk ? 1024 : 512; int x = 1, y = 1, fila = 0;
    for (uint32_t cp : cps) {
        int q = stbtt_FindGlyphIndex(&fi, (int)cp); if (!q) continue;
        G g{}; g.cp = cp; int adv, lsb, w = 0, h = 0, xo = 0, yo = 0; stbtt_GetGlyphHMetrics(&fi, q, &adv, &lsb); g.adv = adv * e; unsigned char* b = stbtt_GetGlyphBitmap(&fi, e, e, q, &w, &h, &xo, &yo);
        if (x + w + 1 > W) { x = 1; y += fila + 1; fila = 0; }
        g.x = x; g.y = y; g.w = w; g.h = h; g.xo = xo; g.yo = yo; x += w + 1; if (h > fila) fila = h; gl.push_back(g); im.emplace_back(b, b + (size_t)w * h);
    }
    int H = 1; while (H < y + fila + 1) H *= 2; std::vector<uint8_t> al((size_t)W * H);
    for (size_t k = 0; k < gl.size(); k++) for (int j = 0; j < gl[k].h; j++) for (int i = 0; i < gl[k].w; i++) al[(size_t)(gl[k].y + j) * W + gl[k].x + i] = im[k][(size_t)j * gl[k].w + i];
    FILE* f = std::fopen(v[3], "wb"); if (!f) return 1; float h[3] = {px, as * e, (as - de) * e}; int32_t d[3] = {W, H, (int32_t)gl.size()};
    std::fwrite("VSF1", 1, 4, f); std::fwrite(h, 4, 3, f); std::fwrite(d, 4, 3, f); std::fwrite(gl.data(), sizeof(G), gl.size(), f); std::fwrite(al.data(), 1, al.size(), f); std::fclose(f);
    std::printf("%d letras, atlas %dx%d, ascenso %.1f, linea %.1f\n", d[2], W, H, h[1], h[2]); return 0;
}
