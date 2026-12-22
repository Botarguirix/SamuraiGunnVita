// Funciones integradas de GameMaker Studio 1.x que pide el data.win de Samurai Gunn y que el motor no tenia.
// Son la API publica de GameMaker: aqui no hay logica ni datos del juego (eso se lee siempre de los archivos originales).
#include "runtime.h"
#include "gfx.h"
#include "audio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace vs {
extern int gGuiW, gGuiH;
Tile* tileFind(Game& g, int id);                        // fn_core.cpp
Value* gridCell(int id, int x, int y);                  // fn_momo.cpp
bool gridDims(int id, int& w, int& h);                  // fn_momo.cpp
void textWrite(int file, const std::string& s);         // fn_momo.cpp
bool textReadReal(int file, double& v);                 // fn_momo.cpp
#define ALIAS(nuevo, viejo) VS_FN(nuevo) { static BuiltinFn f = builtinRegistry()[#viejo]; return f ? f(g, c, a, n) : Value(); }
#define NADA(f) VS_FN(f) { return Value(); }

ALIAS(merge_color, merge_colour)
VS_FN(sqr) { double v = a[0].num(); return Value(v * v); }
VS_FN(make_color_hsv) {
    double h = std::clamp(a[0].num(), 0.0, 255.0) / 255 * 6, s = std::clamp(a[1].num(), 0.0, 255.0) / 255, v = std::clamp(a[2].num(), 0.0, 255.0);
    int i = (int)std::floor(h); double f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f)), r, gr, b;
    switch (i % 6) { case 0: r = v; gr = t; b = p; break; case 1: r = q; gr = v; b = p; break; case 2: r = p; gr = v; b = t; break;
                     case 3: r = p; gr = q; b = v; break; case 4: r = t; gr = p; b = v; break; default: r = v; gr = p; b = q; }
    return Value((double)((int)std::lround(r) | (int)std::lround(gr) << 8 | (int)std::lround(b) << 16));
}

// ---- ventana y mando (en la consola la ventana es siempre la pantalla)
NADA(window_set_position) NADA(window_set_min_width) NADA(window_set_min_height) NADA(clipboard_set_text) NADA(gamepad_set_color)
VS_FN(display_set_gui_maximise) { gGuiW = gGuiH = 0; return Value(); }
VS_FN(gamepad_button_count) { return Value(16.0); }
VS_FN(gamepad_axis_count) { return Value(4.0); }

// ---- texto y archivos
VS_FN(file_text_write_real) { char b[64]; double v = a[1].num(); if (v == std::floor(v) && std::fabs(v) < 1e15) std::snprintf(b, sizeof b, " %.0f", v); else std::snprintf(b, sizeof b, " %.6f", v); textWrite(a[0].ival(), b); return Value(); }
VS_FN(file_text_read_real) { double v = 0; textReadReal(a[0].ival(), v); return Value(v); }
VS_FN(file_text_writeln) { textWrite(a[0].ival(), "\r\n"); return Value(); }
VS_FN(get_save_filename) { return Value::str(""); }   // cuadro de dialogo de Windows: como si se cancelara
VS_FN(background_get_name) { int b = a[0].ival(); return Value::str(b >= 0 && b < (int)g.d.backgrounds.size() ? g.d.backgrounds[b].name : ""); }

// ---- estadisticas con decimales (sin Steam): solo durante la sesion
static std::map<std::string, double> gStatF;
VS_FN(steam_get_stat_float) { auto it = gStatF.find(a[0].toString()); return Value(it == gStatF.end() ? 0.0 : it->second); }
VS_FN(steam_set_stat_float) { gStatF[a[0].toString()] = a[1].num(); return Value(); }
NADA(steam_clear_achievement)

// ---- sonido antiguo
VS_FN(sound_stop) { static BuiltinFn f = builtinRegistry()["audio_stop_sound"]; return f ? f(g, c, a, n) : Value(); }
VS_FN(sound_loop) { static BuiltinFn f = builtinRegistry()["audio_play_sound"]; Value v[3] = {a[0], Value(10.0), Value(1.0)}; return f ? f(g, c, v, 3) : Value(); }
VS_FN(sound_global_volume) { static BuiltinFn f = builtinRegistry()["audio_master_gain"]; return f ? f(g, c, a, n) : Value(); }
NADA(audio_emitter_pitch)

// ---- tiles
#define TILE_GET(nom, campo) VS_FN(nom) { Tile* t = tileFind(g, a[0].ival()); return Value(t ? (double)t->campo : 0.0); }
TILE_GET(tile_get_x, x) TILE_GET(tile_get_y, y) TILE_GET(tile_get_left, sx) TILE_GET(tile_get_top, sy)
TILE_GET(tile_get_width, w) TILE_GET(tile_get_height, h) TILE_GET(tile_get_depth, depth) TILE_GET(tile_get_background, bg)

// ---- salas creadas por codigo (editor de niveles del juego)
static Room* sala(Game& g, const Value& v) { int r = v.ival(); return r >= 0 && r < (int)g.d.rooms.size() ? &g.d.rooms[r] : nullptr; }
VS_FN(room_add) { Room r = g.d.rooms.empty() ? Room{} : g.d.rooms[0]; r.name = "__newroom" + std::to_string(g.d.rooms.size()); r.insts.clear(); r.tiles.clear(); g.d.rooms.push_back(r); return Value((double)(g.d.rooms.size() - 1)); }
VS_FN(room_set_width) { if (auto* r = sala(g, a[0])) r->w = a[1].ival(); return Value(); }
VS_FN(room_set_height) { if (auto* r = sala(g, a[0])) r->h = a[1].ival(); return Value(); }
NADA(room_set_background)

// ---- estructuras de datos
VS_FN(ds_list_shuffle) { int i = a[0].ival(); if (i >= 0 && i < (int)g.dsLists.size() && g.dsLists[i]) { auto& l = *g.dsLists[i]; for (size_t k = l.size(); k > 1; k--) std::swap(l[k - 1], l[std::min(k - 1, (size_t)g.random((double)k))]); } return Value(); }
VS_FN(ds_grid_add) { if (Value* q = gridCell(a[0].ival(), a[1].ival(), a[2].ival())) { if (q->isStr() && a[3].isStr()) *q = Value::str(q->toString() + a[3].toString()); else *q = Value(q->num() + a[3].num()); } return Value(); }
VS_FN(ds_grid_set_disk) {
    int w, h; if (!gridDims(a[0].ival(), w, h)) return Value(); double x = a[1].num(), y = a[2].num(), r = a[3].num();
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if ((i - x) * (i - x) + (j - y) * (j - y) <= r * r) *gridCell(a[0].ival(), i, j) = a[4];
    return Value();
}
VS_FN(ds_grid_sort) {   // rejilla, columna, ascendente: ordena filas enteras
    int id = a[0].ival(), col = a[1].ival(), w, h; const bool asc = a[2].truthy(); if (!gridDims(id, w, h) || col < 0 || col >= w) return Value();
    std::vector<std::vector<Value>> f(h); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) f[y].push_back(*gridCell(id, x, y));
    auto menor = [&](const Value& p, const Value& q) { if (p.isStr() && q.isStr()) return p.toString() < q.toString(); if (p.isStr() != q.isStr()) return q.isStr(); return p.num() < q.num(); };
    std::stable_sort(f.begin(), f.end(), [&](const std::vector<Value>& p, const std::vector<Value>& q) { return asc ? menor(p[col], q[col]) : menor(q[col], p[col]); });
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) *gridCell(id, x, y) = f[y][x];
    return Value();
}

// ---- dibujo
VS_FN(d3d_set_fog) { gfx::setFlatColour(a[0].truthy(), (uint32_t)a[1].num() & 0xFFFFFF); return Value(); }   // niebla 0..0 = silueta de un color
VS_FN(draw_point) { float x = (float)a[0].num(), y = (float)a[1].num(), xy[8] = {x, y, x + 1, y, x + 1, y + 1, x, y + 1}, uv[8] = {0}; uint32_t k = g.drawColour, cc[4] = {k, k, k, k}; gfx::quad(-1, xy, uv, cc, (float)g.drawAlpha); return Value(); }
VS_FN(draw_arrow) {
    double x1 = a[0].num(), y1 = a[1].num(), x2 = a[2].num(), y2 = a[3].num(), L = std::hypot(x2 - x1, y2 - y1), s = std::min(a[4].num(), L); if (L <= 0) return Value();
    double ux = (x2 - x1) / L, uy = (y2 - y1) / L, bx = x2 - ux * s, by = y2 - uy * s, h = s / 3; uint32_t k = g.drawColour; float al = (float)g.drawAlpha;
    gfx::line((float)x1, (float)y1, (float)x2, (float)y2, k, k, al, 1);
    float xy[6] = {(float)x2, (float)y2, (float)(bx - uy * h), (float)(by + ux * h), (float)(bx + uy * h), (float)(by - ux * h)}, aa[3] = {al, al, al}; uint32_t cc[3] = {k, k, k};
    gfx::tris(-1, 3, xy, nullptr, cc, aa); return Value();
}
VS_FN(sprite_add_from_surface) {   // sprite, superficie, x, y, ancho, alto, quitar fondo, suavizar: otro fotograma
    int s = a[0].ival(); if (s < 0 || s >= (int)g.sprites.size()) return Value();
    static BuiltinFn f = builtinRegistry()["sprite_create_from_surface"]; Value v[9] = {a[1], a[2], a[3], a[4], a[5], a[6], a[7], Value(0.0), Value(0.0)};
    int t = f ? f(g, c, v, 9).ival() : -1; if (t < 0 || t != (int)g.sprites.size() - 1) return Value();
    SFrame q = g.sprites[t].frames[0]; g.sprites.pop_back(); g.sprites[s].frames.push_back(q); return Value();
}

// ---- mp_linear_path_object(path, xg, yg, paso, obj): camino recto hasta el destino o el primer choque
VS_FN(mp_linear_path_object) {
    Instance* s = c.self; if (!s) return Value(0.0);
    auto fn = [](const char* k) { return builtinRegistry()[k]; };
    static BuiltinFn pm = fn("place_meeting"), cl = fn("path_clear_points"), ad = fn("path_add_point");
    double x = s->x, y = s->y, xg = a[1].num(), yg = a[2].num(), st = std::max(0.1, a[3].num()), L = std::hypot(xg - x, yg - y); bool ok = true;
    { Value v[1] = {a[0]}; cl(g, c, v, 1); } auto pon = [&](double px, double py) { Value v[4] = {a[0], Value(px), Value(py), Value(100.0)}; ad(g, c, v, 4); };
    pon(x, y); double lx = x, ly = y;
    for (int k = 1, m = (int)std::ceil(L / st); k <= m; k++) { double t = std::min(1.0, k * st / L), px = x + (xg - x) * t, py = y + (yg - y) * t; Value v[3] = {Value(px), Value(py), a[4]}; if (pm(g, c, v, 3).truthy()) { ok = false; break; } lx = px; ly = py; }
    pon(lx, ly); return Value(ok ? 1.0 : 0.0);
}

// Las opciones guardadas dicen con que juega cada jugador. Si se guardaron con un solo mando, los jugadores 2 a 4 quedan con el teclado y
// no pueden unirse aunque otro dia se abra el juego con 4 mandos. En el titulo, si a un mando conectado no le toca jugador, se mantiene
// F12 (la autoconfiguracion del propio juego). Una vez por combinacion de mandos: si no falta nada, no se tocan los controles del usuario.
void mandosConfigura(Game& g) {
    static int var = -2, visto = -1, quedan = 0, espera = 0;
    if (var == -2) { var = -1; for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == "usejoystick") var = (int)k; }
    if (var < 0 || g.room < 0 || g.d.rooms[g.room].name != "rm_title") { if (quedan) { quedan = 0; g.in.phys[123] = false; } espera = 0; return; }
    if (quedan) { g.in.phys[123] = --quedan > 0; return; }
    if (++espera < 5) return;   // que el titulo haya leido ya las opciones
    int con = 0, falta = 0; const Value& u = g.globals[var];
    for (int p = 1; p < 4; p++) if (g.in.extra[p - 1].con) { con |= 1 << p; if (u.t == VT::Arr && !u.get(0, p).truthy()) falta |= 1 << p; }
    if (falta && con != visto) { quedan = 40; logf("[mando] mandos sin jugador (0x%X): autoconfiguracion\n", falta); }
    visto = con;
}

// Pruebas: n mandos simulados (1-4) que pulsan al azar, siempre la misma secuencia. En PC VS_PADS=N (y VS_PADDESDE=FRAME); en la
// Vita save/pads.txt con "N FRAME". En los menus (salas rm_*) solo X: triangulo o subir acabarian en salir del juego.
void mandosAzar(Game& g, int n, int desde) {
    static uint32_t r = std::getenv("VS_PADSEMILLA") ? (uint32_t)std::atoi(std::getenv("VS_PADSEMILLA")) : 12345u; static int hasta[4]; const bool menu = g.d.rooms[g.room].name.compare(0, 3, "rm_") == 0;
    for (int p = 0; p < n && p < 4; p++) {
        bool* b = p ? g.in.extra[p - 1].btn : g.in.gpBtn; float* ax = p ? g.in.extra[p - 1].ax : g.in.gpAxis;
        if (p) g.in.extra[p - 1].con = true;
        static bool ult[4]; static float ultAx[2];   // la Vita relee el mando 1 en cada paso: repetir lo ultimo mientras dure la pulsacion
        if (g.frame < hasta[p] || g.frame < desde) { if (!p && g.frame >= desde) { for (int k = 0; k < 4; k++) b[k] = ult[k]; ax[0] = ultAx[0]; ax[1] = ultAx[1]; } continue; }
        r = r * 1103515245u + 12345u; const uint32_t q = r >> 8; hasta[p] = g.frame + 4 + (int)(q >> 14 & 7);
        for (int k = 0; k < 4; k++) b[k] = (q >> k & 3) == 3 && (!menu || k == 0);
        ax[0] = (float)((int)(q >> 6 & 3) % 3 - 1); ax[1] = !menu && (q >> 9 & 7) == 0 ? -1.f : 0.f;
        if (!p) { for (int k = 0; k < 4; k++) ult[k] = b[k]; ultAx[0] = ax[0]; ultAx[1] = ax[1]; }
    }
}
} // namespace vs
