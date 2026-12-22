// 12 is Better Than 6: funciones de GMS 1.4 que el motor no tenia (raton, instance_change, move_*, acciones antiguas...).
#include "runtime.h"
#include "gfx.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <unordered_map>
#include <cmath>
namespace vs {
extern bool gAtajos; const void* placeGridGet(Game& g, int target); void placeGridQuery(const void* G, double l, double t, double r, double b, std::vector<int>& out);
extern uint64_t gGeomEpoch; void geomTouchObj(int obj); extern bool gObjCambio; int momoSurfHandle(int id);
static const double NOONE = -4;
static inline uint32_t col(const Value& v) { return (uint32_t)v.num() & 0xFFFFFF; }
#define ALIAS(nuevo, viejo) VS_FN(nuevo) { static BuiltinFn f = builtinRegistry()[#viejo]; return f ? f(g, c, a, n) : Value(); }
ALIAS(draw_text_colour, draw_text_color)
ALIAS(draw_text_transformed_colour, draw_text_transformed_color)
ALIAS(colour_get_blue, color_get_blue)
ALIAS(action_color, draw_set_colour)
VS_FN(draw_get_color) { return Value((double)g.drawColour); }

// ---- raton. mb_left 1, mb_right 2, mb_middle 3, mb_any -1
static bool boton(const bool* b, int k) { return k == -1 ? b[0] || b[1] || b[2] : k >= 1 && k <= 3 && b[k - 1]; }
VS_FN(mouse_check_button) { return Value(boton(g.in.mb, a[0].ival()) ? 1.0 : 0.0); }
VS_FN(mouse_check_button_pressed) { return Value(boton(g.in.mbPressed, a[0].ival()) ? 1.0 : 0.0); }
VS_FN(mouse_check_button_released) { return Value(boton(g.in.mbReleased, a[0].ival()) ? 1.0 : 0.0); }
void Game::mouseEvents(std::vector<Instance*>& list) {
    static std::vector<uint8_t> tiene; static std::vector<int> dentro;   // dentro: instancias bajo el raton en el paso anterior
    if (tiene.size() != evList.size()) { tiene.assign(evList.size(), 0); for (size_t o = 0; o < evList.size(); o++) for (auto& e : evList[o]) if ((int)(e.first >> 32) == EV_MOUSE) tiene[o] = 1; }
    const bool *d = in.mb, *p = in.mbPressed, *r = in.mbReleased; const int rueda = in.wheel; in.wheel = 0; std::vector<int> ahora;
    Value vx, vy; getBuiltin(BV_MOUSE_X, nullptr, -1, vx); getBuiltin(BV_MOUSE_Y, nullptr, -1, vy); const double mx = vx.num(), my = vy.num();
    for (Instance* i : list) {
        if (!i->alive || !i->active || i->obj < 0 || !tiene[i->obj]) continue;
        const bool en = maskOf(i) >= 0 && pointInInstance(i, mx, my), antes = std::find(dentro.begin(), dentro.end(), i->id) != dentro.end();
        if (en) ahora.push_back(i->id);
        const auto& evs = evList[i->obj];
        for (size_t k = 0; k < evs.size() && i->alive; k++) {
            if ((int)(evs[k].first >> 32) != EV_MOUSE) continue;
            const int s = (int)(evs[k].first & 0xffffffff); bool si = false;
            if (s <= 2) si = en && d[s]; else if (s == 3) si = en && !d[0] && !d[1] && !d[2]; else if (s <= 6) si = en && p[s - 4]; else if (s <= 9) si = en && r[s - 7];
            else if (s == 10) si = en && !antes; else if (s == 11) si = !en && antes;
            else if (s >= 50 && s <= 52) si = d[s - 50]; else if (s >= 53 && s <= 55) si = p[s - 53]; else if (s >= 56 && s <= 58) si = r[s - 56];
            else if (s == 60) si = rueda > 0; else if (s == 61) si = rueda < 0;
            if (si) { const int o = i->obj; fireEvent(i, EV_MOUSE, (uint32_t)s); if (i->obj != o) break; }   // instance_change: la lista ya no es la suya
        }
    }
    dentro.swap(ahora);
}

// ---- instancias
void Game::changeObject(Instance* i, int o, bool ev) {
    if (!i || !i->alive || o < 0 || o >= (int)d.objects.size()) return;
    if (ev) { fireEvent(i, EV_DESTROY, 0); if (!i->alive) return; }
    geomTouchObj(i->obj); const Object& q = d.objects[o];
    i->obj = o; i->vars.rebind(o); i->sprite = q.sprite; i->mask = q.mask; i->depth = q.depth; i->visible = q.visible; i->solid = q.solid; i->persistent = q.persistent; i->bbc.m = -2;
    byObjDirty = true; gObjCambio = true; gGeomEpoch++; geomTouchObj(o);
    if (ev) fireEvent(i, EV_CREATE, 0);
}
VS_FN(instance_change) { g.changeObject(c.self, a[0].ival(), a[1].truthy()); return Value(); }

// move_outside_all(direccion, maximo): sale de lo que toca, de pixel en pixel. Solo se prueban las instancias que puede rozar en el trayecto
VS_FN(move_outside_all) {
    Instance* s = c.self; if (!s || g.maskOf(s) < 0) return Value();
    const double r = a[0].num() * M_PI / 180, dx = std::cos(r), dy = -std::sin(r); int m = (int)std::lround(a[1].num()); if (m <= 0) m = 1000;
    double l, t, R, b; g.bbox(s, l, t, R, b); const double ex = dx * m, ey = dy * m; l += std::min(0.0, ex) - 2; R += std::max(0.0, ex) + 2; t += std::min(0.0, ey) - 2; b += std::max(0.0, ey) + 2;
    static std::vector<Instance*> cerca; cerca.clear();
    for (auto& p : g.insts) { Instance* i = p.get(); if (i == s || !i->alive || !i->active || g.maskOf(i) < 0) continue; double l2, t2, r2, b2; g.bbox(i, l2, t2, r2, b2); if (l2 <= R && r2 >= l && t2 <= b && b2 >= t) cerca.push_back(i); }
    const double x0 = s->x, y0 = s->y; size_t ult = 0;
    for (int k = 0; k <= m; k++) {
        s->x = (float)(x0 + dx * k); s->y = (float)(y0 + dy * k); s->bbc.m = -2; bool choca = false;
        for (size_t q = 0; q < cerca.size() && !choca; q++) { size_t w = (q + ult) % cerca.size(); if (g.instancesCollide(s, cerca[w])) { choca = true; ult = w; } }
        if (!choca) break;
    }
    gGeomEpoch++; geomTouchObj(s->obj); return Value();
}
VS_FN(collision_point) {
    const double x = a[0].num(), y = a[1].num(); const bool prec = a[3].truthy(), notme = a[4].truthy(); int f = -1;
    auto mira = [&](Instance* i) {
        if ((notme && i == c.self) || !i->active || g.maskOf(i) < 0) return false;
        if (prec) { if (!g.pointInInstance(i, x, y)) return false; }
        else { double l, t, r, b; g.bbox(i, l, t, r, b); if (x < l || x >= r + 1 || y < t || y >= b + 1) return false; }
        f = i->id; return true;
    };
    // Con muchas instancias (paredes) solo se prueban las de la rejilla por zonas que puede tocar el punto, en el mismo orden
    static const bool sinRej = std::getenv("VS_SINREJPUNTO") != nullptr; const double tg = a[2].num();
    const void* G = !sinRej && gAtajos && tg >= 0 && tg < 100000 && tg < (double)g.d.objects.size() && g.instancesOf((int)tg).size() >= 32 ? placeGridGet(g, (int)tg) : nullptr; static std::vector<int> cand;
    if (G) { placeGridQuery(G, x, y, x, y, cand); const auto& li = g.instancesOf((int)tg); for (int k : cand) { Instance* p = li[k]; if (p->alive && mira(p)) break; } }
    else g.eachTarget(tg, c, mira);
    return Value(f >= 0 ? (double)f : NOONE);
}
VS_FN(collision_ellipse) {   // caja contra elipse; con "prec" ademas la mascara en el rectangulo de la elipse
    double x1 = a[0].num(), y1 = a[1].num(), x2 = a[2].num(), y2 = a[3].num(); if (x1 > x2) std::swap(x1, x2); if (y1 > y2) std::swap(y1, y2);
    const double cx = (x1 + x2) / 2, cy = (y1 + y2) / 2, rx = std::max(0.5, (x2 - x1) / 2), ry = std::max(0.5, (y2 - y1) / 2); const bool prec = a[5].truthy(), notme = a[6].truthy(); int f = -1;
    g.eachTarget(a[4].num(), c, [&](Instance* i) {
        if ((notme && i == c.self) || !i->active || g.maskOf(i) < 0) return false;
        double l, t, r, b; g.bbox(i, l, t, r, b); const double dx = (std::clamp(cx, l, std::max(l, r)) - cx) / rx, dy = (std::clamp(cy, t, std::max(t, b)) - cy) / ry;
        if (dx * dx + dy * dy > 1 || (prec && !g.rectInInstance(i, x1, y1, x2, y2, true))) return false;
        f = i->id; return true;
    });
    return Value(f >= 0 ? (double)f : NOONE);
}
VS_FN(point_in_triangle) {
    const double x = a[0].num(), y = a[1].num(); double q[3];
    for (int k = 0; k < 3; k++) { double ax = a[2 + k * 2].num(), ay = a[3 + k * 2].num(), bx = a[2 + (k + 1) % 3 * 2].num(), by = a[3 + (k + 1) % 3 * 2].num(); q[k] = (bx - ax) * (y - ay) - (by - ay) * (x - ax); }
    return Value((q[0] >= 0 && q[1] >= 0 && q[2] >= 0) || (q[0] <= 0 && q[1] <= 0 && q[2] <= 0) ? 1.0 : 0.0);
}

// ---- acciones de arrastrar y soltar (aqui nunca van en modo relativo)
VS_FN(action_set_alarm) { int k = a[1].ival(); if (c.self && k >= 0 && k < 12) c.self->alarm[k] = (double)std::lrint((double)(float)a[0].num()); return Value(); }
VS_FN(action_if) { return Value(a[0].truthy() ? 1.0 : 0.0); }
VS_FN(action_if_variable) {
    int op = a[2].ival(); if (a[0].isStr() || a[1].isStr()) return Value(a[0].toString() == a[1].toString() ? 1.0 : 0.0);
    double p = a[0].num(), q = a[1].num(); return Value((op == 1 ? p < q : op == 2 ? p > q : op == 3 ? p <= q : op == 4 ? p >= q : p == q) ? 1.0 : 0.0);
}
VS_FN(action_set_gravity) { if (c.self) { c.self->gravityDir = (float)a[0].num(); c.self->gravity = (float)a[1].num(); } return Value(); }
VS_FN(action_bounce) {   // precision, contra (0 solidos, 1 todo): invierte la componente que choca
    Instance* s = c.self; if (!s) return Value(); static BuiltinFn pm = builtinRegistry()["place_meeting"], pf = builtinRegistry()["place_free"]; const bool todo = a[1].truthy();
    auto choca = [&](double x, double y) { Value v[3] = {Value(x), Value(y), Value(-3.0)}; return todo ? pm && pm(g, c, v, 3).truthy() : pf && !pf(g, c, v, 2).truthy(); };
    if (choca(s->x, s->y)) { s->x = s->xprev; s->y = s->yprev; gGeomEpoch++; geomTouchObj(s->obj); }
    bool h = choca(s->x + s->hspeed, s->y), v = choca(s->x, s->y + s->vspeed); if (!h && !v && choca(s->x + s->hspeed, s->y + s->vspeed)) h = v = true;
    if (h) s->hspeed = -s->hspeed; if (v) s->vspeed = -s->vspeed; s->setHV(); return Value();
}

// ---- varios
// Primer arranque: el juego empieza con teclado y raton; en el port, con mando. Se puede cambiar en sus opciones
void ajustesIniciales(Game& g) {
    const std::string p = g.savePath("settings.ini"); if (FILE* f = std::fopen(p.c_str(), "rb")) { std::fclose(f); return; }
    if (FILE* f = std::fopen(p.c_str(), "wb")) { std::fputs("[controls]\r\ncontrols=1\r\n", f); std::fclose(f); }
}
VS_FN(is_real) { return Value(a[0].isReal() ? 1.0 : 0.0); }
VS_FN(frac) { double d = a[0].num(); return Value(d - std::trunc(d)); }
VS_FN(arctan) { return Value(std::atan(a[0].num())); }
VS_FN(array_height_2d) { return Value(a[0].isArr() ? (double)a[0].a->rows.size() : 0.0); }
VS_FN(array_length_2d) { int k = a[1].ival(); return Value(a[0].isArr() && k >= 0 && k < (int)a[0].a->rows.size() ? (double)a[0].a->rows[k].size() : 0.0); }
VS_FN(script_exists) { int s = a[0].ival(); return Value(s >= 0 && s < (int)g.d.scripts.size() ? 1.0 : 0.0); }
// Textos por letras y no por bytes (UTF-8), como GMS 1.4: los globos se miden con string_length
static bool ascii(const std::string& s) { for (unsigned char c : s) if (c >= 128) return false; return true; }
static size_t letra(const std::string& s, int n) { size_t p = 0; while (n > 0 && p < s.size()) { p++; while (p < s.size() && ((unsigned char)s[p] & 0xC0) == 0x80) p++; n--; } return p; }   // byte donde empieza la letra n (desde 0)
static int letras(const std::string& s, size_t fin) { int k = 0; for (size_t p = 0; p < fin && p < s.size(); p++) k += ((unsigned char)s[p] & 0xC0) != 0x80; return k; }
VS_FN(string_length) { if (a[0].isStr()) return Value((double)letras(a[0].sref(), a[0].sref().size())); return Value((double)a[0].toString().size()); }
VS_FN(string_copy) {
    const std::string s = a[0].toString(); int i = std::max(0, a[1].ival() - 1), k = a[2].ival(); if (k <= 0) return Value::str("");
    if (ascii(s)) return Value::str(i >= (int)s.size() ? std::string() : s.substr(i, k));
    const size_t p = letra(s, i); const std::string q = s.substr(p); return Value::str(q.substr(0, letra(q, k)));
}
VS_FN(string_char_at) { const std::string s = a[0].toString(); const int i = a[1].ival(); if (i < 1) return Value::str(""); const size_t p = letra(s, i - 1), e = letra(s, i); return Value::str(s.substr(p, e - p)); }
VS_FN(string_pos) { const std::string b = a[0].toString(), s = a[1].toString(); const size_t p = s.find(b); return Value(p == std::string::npos || b.empty() ? 0.0 : (double)letras(s, p) + 1); }
VS_FN(string_delete) { std::string s = a[0].toString(); const int i = a[1].ival() - 1, k = a[2].ival(); if (i < 0 || k <= 0) return Value::str(s); const size_t p = letra(s, i), e = letra(s, i + k); s.erase(p, e - p); return Value::str(s); }
VS_FN(string_replace_all) {
    std::string s = a[0].toString(), f = a[1].toString(), r = a[2].toString(); if (f.empty()) return Value::str(s);
    if (f[0] == '{') {   // nombres de boton de scr_translate: con mando, los iconos de la Vita (codigos de fn_draw.cpp)
        static int gp = -1; if (gp < 0) { gp = 0; for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == "gp") gp = (int)k; }
        static const std::pair<const char*, const char*> t[] = {{"{E}", "\x11"}, {"{Q}", "\x12"}, {"{R}", "\x13"}, {"{space}", "\x14"}, {"{RMB}", "\x15"}, {"{LMB}", "\x16"}, {"{F}", "\x1A"}};
        if (g.globals[gp].truthy()) for (auto& q : t) if (f == q.first) r = q.second;
    }
    for (size_t p = s.find(f); p != std::string::npos; p = s.find(f, p + r.size())) s.replace(p, f.size(), r); return Value::str(s);
}
VS_FN(ds_list_empty) { int i = a[0].ival(); return Value(i < 0 || i >= (int)g.dsLists.size() || !g.dsLists[i] || g.dsLists[i]->empty() ? 1.0 : 0.0); }
VS_FN(ini_section_exists) { return Value(g.ini.count(a[0].toString()) ? 1.0 : 0.0); }
VS_FN(ini_key_exists) { auto it = g.ini.find(a[0].toString()); return Value(it != g.ini.end() && it->second.count(a[1].toString()) ? 1.0 : 0.0); }
VS_FN(gamepad_is_supported) { return Value(1.0); }
VS_FN(clipboard_get_text) { return Value::str(""); }
VS_FN(display_set_windows_alternate_sync) { return Value(); }
VS_FN(steam_user_owns_dlc) { return Value(0.0); }   // falta saber que partes son del DLC: de momento, sin el
VS_FN(steam_activate_overlay_store) { return Value(); }
VS_FN(surface_save) { return Value(); }        // solo lo usan herramientas de los autores
// file_text_writeln: fn_samurai.cpp //   // csv_save: idem

// ---- dibujo
VS_FN(draw_line_width) { gfx::line((float)a[0].num(), (float)a[1].num(), (float)a[2].num(), (float)a[3].num(), g.drawColour, g.drawColour, (float)g.drawAlpha, (float)a[4].num()); return Value(); }
static void cuad(const double* p, uint32_t k, double al) { float xy[8], uv[8] = {}; for (int q = 0; q < 8; q++) xy[q] = (float)p[q]; uint32_t cc[4] = {k, k, k, k}; gfx::quad(-1, xy, uv, cc, (float)al); }
VS_FN(draw_roundrect) {   // relleno: cruz de rectangulos y cuatro esquinas de radio 5
    double x1 = a[0].num(), y1 = a[1].num(), x2 = a[2].num(), y2 = a[3].num(); if (x1 > x2) std::swap(x1, x2); if (y1 > y2) std::swap(y1, y2);
    const double r = std::min({5.0, (x2 - x1) / 2, (y2 - y1) / 2}); const uint32_t k = g.drawColour; const double al = g.drawAlpha;
    if (a[4].truthy()) { const double q[5][2] = {{x1, y1}, {x2, y1}, {x2, y2}, {x1, y2}, {x1, y1}}; for (int i = 0; i < 4; i++) gfx::line((float)q[i][0], (float)q[i][1], (float)q[i + 1][0], (float)q[i + 1][1], k, k, (float)al, 1); return Value(); }
    const double A[8] = {x1 + r, y1, x2 - r, y1, x2 - r, y2, x1 + r, y2}, B[8] = {x1, y1 + r, x1 + r, y1 + r, x1 + r, y2 - r, x1, y2 - r}, C[8] = {x2 - r, y1 + r, x2, y1 + r, x2, y2 - r, x2 - r, y2 - r};
    cuad(A, k, al); cuad(B, k, al); cuad(C, k, al);
    for (int e = 0; e < 4; e++) { double ox = e == 0 || e == 3 ? x2 - r : x1 + r, oy = e < 2 ? y1 + r : y2 - r;
        for (int s = 0; s < 2; s++) { double p0 = (e + s * 0.5) * M_PI / 2, p1 = p0 + M_PI / 8, p2 = p0 + M_PI / 4; const double q[8] = {ox, oy, ox + r * std::cos(p0), oy - r * std::sin(p0), ox + r * std::cos(p1), oy - r * std::sin(p1), ox + r * std::cos(p2), oy - r * std::sin(p2)}; cuad(q, k, al); } }
    return Value();
}
VS_FN(draw_sprite_pos) {   // sprite, imagen, 4 esquinas, alfa
    int s = a[0].ival(); if (s < 0 || s >= (int)g.sprites.size() || g.sprites[s].frames.empty()) return Value();
    int nf = (int)g.sprites[s].frames.size(); const SFrame& f = g.sprites[s].frames[(a[1].ival() % nf + nf) % nf]; float xy[8]; for (int k = 0; k < 8; k++) xy[k] = (float)a[2 + k].num();
    const float u1 = f.sx + f.sw * f.us, v1 = f.sy + f.sh * f.vs, uv[8] = {(float)f.sx, (float)f.sy, u1, (float)f.sy, u1, v1, (float)f.sx, v1}; const uint32_t cc[4] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF};
    gfx::quad(f.tex, xy, uv, cc, (float)a[10].num()); return Value();
}
VS_FN(surface_copy) {   // destino, x, y, origen
    int d = momoSurfHandle(a[0].ival()), s = momoSurfHandle(a[3].ival()), w, h; if (!d || !s || !gfx::surfaceSize(s, w, h)) return Value();
    const float x = (float)a[1].num(), y = (float)a[2].num(), W = (float)w, H = (float)h, xy[8] = {x, y, x + W, y, x + W, y + H, x, y + H}, uv[8] = {0, 0, W, 0, W, H, 0, H}; const uint32_t cc[4] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF};
    gfx::surfaceSetTarget(d); gfx::setBlendExt(2, 1); gfx::quad(s, xy, uv, cc, 1); gfx::surfaceResetTarget(); gfx::setBlend(g.blendMode); return Value();
}
} // namespace vs

// ---- scripts del juego rehechos en C++ (mismo resultado; VS_SINNATIVO o save/sinnativo: los originales). runtime.cpp los pone en init
namespace vs {
bool testFileExists(const std::string& dir, const std::string& base);
int gSombraPaso = 1;   // 1: todas las capas de sombra, como el original. 2 o 3: junta capas vecinas (misma oscuridad total, menos dibujo)
// scr_mb: sombra alargada del sprite de la instancia y la propia instancia encima. Era el script mas caro (220 llamadas y ~1800 sprites por frame)
void drawSombra(Game& g, int spr, double sub, double x, double y, double xs, double ys, double rot, uint32_t col, double sx, double sy, const std::pair<int, double>* capas, int n);   // fn_draw.cpp
static Value natMb(Game& g, Ctx& c, Value*, int n) {
    Instance* s = c.self; if (!s || s->sprite < 0 || s->sprite >= (int)g.sprites.size() || !g.sprites[s->sprite].valid) return Value(0.0);
    static int vX = -1, vY, vCol, vQ, vLen, techo;
    if (vX < 0) { auto q = [&](const char* t) { for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == t) return (int)k; return 0; }; vY = q("shady"); vCol = q("col"); vQ = q("quality"); vLen = q("len"); auto it = g.d.objByName.find("o_roof"); techo = it == g.d.objByName.end() ? -1 : it->second; vX = q("shadx"); }
    const ViewState& v = g.views[g.viewCurrent]; const ViewState& v0 = g.views[0]; (void)v;
    if (n <= 0 && (s->x < v0.xview - 600 || s->x > v0.xview + v0.wview + 600 || s->y < v0.yview - 600 || s->y > v0.yview + v0.hview + 600)) return Value();
    if (gfx::discarding()) return Value();
    const double sx = g.globals[vX].num(), sy = g.globals[vY].num(); const uint32_t k = (uint32_t)g.globals[vCol].num() & 0xFFFFFF; double al = s->alpha;
    if (techo >= 0) {   // cajas de los tejados: se apuntan una vez mientras nada se mueva
        static std::vector<std::array<double, 4>> cajas; static uint64_t ep = ~0ull; static int fr = -1, id = -1; static size_t n0 = 0; const auto& lt = g.instancesOf(techo);
        if (ep != gGeomEpoch || fr != g.frame || id != g.nextId || n0 != lt.size()) { ep = gGeomEpoch; fr = g.frame; id = g.nextId; n0 = lt.size(); cajas.clear(); for (Instance* t : lt) if (t->alive && t->active && g.maskOf(t) >= 0) { double l, u, r, b; g.bbox(t, l, u, r, b); cajas.push_back({l, u, r + 1, b + 1}); } }
        const double px = s->x + sx, py = s->y + sy; for (auto& q : cajas) if (px >= q[0] && px < q[2] && py >= q[1] && py < q[3]) { al *= 0.7; break; }
    }
    if (g.globals[vQ].num() == 1) {
        const Value* pl = s->vars.get(vLen); const int len = pl ? (int)std::floor(pl->num()) : 0; double libre = 1; int junta = 0, nc = 0; std::pair<int, double> capas[64];
        auto pinta = [&] { drawSombra(g, s->sprite, s->image_index, s->x, s->y, s->xscale, s->yscale, s->angle, k, sx, sy, capas, nc); };
        for (int i = 0; i <= len; i++) {
            libre *= 1 - std::clamp(0.4 * al / (1 + i), 0.0, 1.0);
            if (i < 4 || ++junta >= gSombraPaso || i == len) { if (nc == 64) { pinta(); nc = 0; } capas[nc++] = {i, 1 - libre}; libre = 1; junta = 0; }
        }
        pinta();
    } else g.drawSpriteFrame(s->sprite, s->image_index, s->x - 6, s->y - 9, s->xscale, s->yscale, s->angle, k, 0.2 * al);
    g.drawInstanceDefault(s); return Value();
}
// o_staff_drawner, Draw Begin: piedras y sangre del suelo (listas de cientos de arrays recorridas en cada frame)
static Value natSuelo(Game& g, Ctx& c, Value*, int) {
    Instance* s = c.self; if (!s) return Value(); static int vd = -1, vs1, vb, vi, sp[2];
    if (vd < 0) { auto q = [&](const char* t) { for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == t) return (int)k; return 0; }; auto z = [&](const char* t) { auto it = g.d.spriteByName.find(t); return it == g.d.spriteByName.end() ? -1 : it->second; };
        vs1 = q("stafflist"); vb = q("bloodlist"); vi = q("i"); sp[0] = z("s_rocks"); sp[1] = z("s_blooo"); vd = q("draw"); }
    const Value* d = s->vars.get(vd); if (!d || d->num() != 1) return Value();
    const ViewState& v = g.views[0]; const double l = v.xview - 200, t = v.yview - 200, r = v.xview + v.wview + 200, b = v.yview + v.hview + 200;
    for (int e = 0; e < 2; e++) {
        const Value* q = s->vars.get(e ? vb : vs1); const int k = q ? q->ival() : -1; const std::vector<Value>* L = k >= 0 && k < (int)g.dsLists.size() ? g.dsLists[k].get() : nullptr; const size_t n = L ? L->size() : 0;
        if (!gfx::discarding()) for (size_t i = 0; i < n; i++) {
            const Value& m = (*L)[i]; if (!m.isArr() || m.a->rows.empty() || m.a->rows[0].size() < 6) continue; const auto& w = m.a->rows[0]; const double x = w[1].num(), y = w[2].num();
            if (x >= l && x <= r && y >= t && y <= b) { double sub = w[5].num(); if (sub < 0) sub = s->image_index; g.drawSpriteFrame(sp[e], sub, x, y, w[3].num(), w[3].num(), w[4].num(), s->blend, 1); }
        }
        s->vars[vi] = Value((double)n);   // el original deja aqui el contador
    }
    return Value();
}
// o_blood_part, Draw: la gota deja una estela de sprites (uno cada 4 px). Mismo dibujo que el original, sin pasar cada sprite por el interprete
void drawSpriteFrameRapido(Game& g, int spr, double sub, double x, double y, double xs, double ys, double rot, uint32_t col, double alpha);   // fn_draw.cpp
static Value natSangre(Game& g, Ctx& c, Value*, int) {
    Instance* s = c.self; if (!s) return Value(); static int vShad = -1; if (vShad < 0) { vShad = 0; for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == "shad") vShad = (int)k; }
    const Value* sh = s->vars.get(vShad); bool ok = sh && sh->truthy();
    if (ok) { Value r; if (g.instancesOf(643).empty()) ok = true; else { Value av[3]; av[0] = Value((double)s->x); av[1] = Value((double)s->y); av[2] = Value(643.0); r = g.vmCallFn(116, c, av, 3); ok = !r.truthy(); } }
    if (ok) { Value av[1]; av[0] = Value(658.0); ok = !g.vmCallFn(15, c, av, 1).truthy(); }
    if (ok) { Value av[1]; av[0] = Value(672.0); ok = !g.vmCallFn(15, c, av, 1).truthy(); }
    if (!ok || !(s->speed > 0)) { g.drawInstanceDefault(s); return Value(); }
    Value av[4]; av[0] = Value((double)s->x); av[1] = Value((double)s->y); av[2] = Value((double)s->xprev); av[3] = Value((double)s->yprev);
    const double dist = g.vmCallFn(88, c, av, 4).num(); const double dire = g.vmCallFn(71, c, av, 4).num();
    s->vars[191] = Value(dist); s->vars[192] = Value(dire);   // dist y dire: variables de la instancia en el original (cuentan en la huella)
    if (gfx::discarding()) { double i = 0; while (i < dist * 2) i += 2; s->vars[56] = Value(i); return Value(); }
    const float kd = 0.017453292f, ks = 9.99999975e-05f, fd = (float)dire, cs = std::cos(fd * kd), sn = std::sin(fd * -kd); const uint32_t col = s->blend & 0xFFFFFF;   // como lengthdir_x/y
    auto snap = [&](float r) { float ip; float fr = std::modf(r, &ip); return std::fabs(fr) < ks ? ip : r; };
    double ii = 0; for (double i = 0; i < dist * 2; i += 2, ii = i) g.drawSpriteFrame(s->sprite, s->image_index, (double)s->x + (double)snap(cs * (float)(i * 2)), (double)s->y + (double)snap((float)(i * 2) * sn), s->xscale, s->yscale, s->angle, col, 0.2 * (dist - i));
    s->vars[56] = Value(ii);
    g.drawSpriteFrame(s->sprite, s->image_index, s->x, s->y, s->xscale, s->yscale, s->angle, col, 0.5 + (0.5 - dist / 100));
    return Value();
}
// Objetos cuyo Draw es solo scr_mb(): no hace falta lanzar el evento
std::vector<uint8_t> gSoloSombra;
void sombraLargo(Game& g, const Instance* i, double& dx, double& dy) {   // hasta donde llega la sombra
    static int vl = -1, vx, vy; if (vl < 0) { auto q = [&](const char* t) { for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == t) return (int)k; return 0; }; vx = q("shadx"); vy = q("shady"); vl = q("len"); }
    const Value* l = i->vars.get(vl); const double n = std::max(3.0, l ? l->num() : 0.0); dx = g.globals[vx].num() * n; dy = g.globals[vy].num() * n; if (dx == 0 && dy == 0) return; dx = dx > 0 ? dx + 9 : dx - 9; dy = dy > 0 ? dy + 9 : dy - 9;
}
void pintaSombra(Game& g, Instance* i) { Ctx c{i, i}; natMb(g, c, nullptr, 0); }
// o_trail, Step (cientos de huellas)
static Value natHuella(Game& g, Ctx& c, Value*, int) {
    Instance* s = c.self; if (!s) return Value(); static int v = -1; if (v < 0) for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == "spd") v = (int)k;
    s->image_index = 1; const double al = s->alpha; s->alpha = (float)(al / (1 + 0.001 * g.globals[v].num() / al)); if ((double)s->alpha - 0.001 <= 0.00001) g.destroyInstance(s); return Value();
}
// Choques entre huellas (o_trail): cada una pierde alfa por cada vecina que toca. No se mueven, asi que las vecinas se guardan y solo se
// buscan las de una huella nueva o cambiada. Mismo resultado que lanzar el evento por cada choque
int gObjHuella = -1;
struct Huella { float g[6]; int id; std::vector<int> v; };
static uint64_t gHuellaMarca = 0;
void choquesHuellas(Game& g, uint64_t serie) {   // serie: las creadas despues (en este mismo paso) solo cuentan como vecinas
    static std::unordered_map<int, std::pair<Huella, uint64_t>> m; static int sala = -1, spd = -1; static std::vector<Instance*> li; gHuellaMarca++;
    if (sala != g.room) { sala = g.room; m.clear(); }
    if (spd < 0) for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == "spd") spd = (int)k;
    li.clear(); for (Instance* i : g.instancesOf(gObjHuella)) if (i->alive) li.push_back(i);
    static std::vector<std::pair<Huella, uint64_t>*> rec; rec.clear();
    for (Instance* i : li) { auto& r = m[i->id]; r.second = gHuellaMarca; rec.push_back(&r); }
    for (auto it = m.begin(); it != m.end();) if (it->second.second != gHuellaMarca) it = m.erase(it); else ++it;
    for (size_t k = 0; k < li.size(); k++) {
        Instance* i = li[k]; Huella& h = rec[k]->first; const float q[6] = {i->x, i->y, i->xscale, i->yscale, i->angle, (float)(g.maskOf(i) * 64 + (int)std::floor(i->image_index))};
        if (h.id == i->id && !std::memcmp(q, h.g, sizeof q)) continue;
        std::memcpy(h.g, q, sizeof q); h.id = i->id; h.v.clear();
        for (size_t w = 0; w < li.size(); w++) if (w != k) {
            auto& o = rec[w]->first.v; o.erase(std::remove(o.begin(), o.end(), i->id), o.end());
            if (std::fabs(li[w]->x - i->x) < 400 && std::fabs(li[w]->y - i->y) < 400 && g.instancesCollide(i, li[w])) { h.v.push_back(li[w]->id); o.push_back(i->id); }
        }
    }
    if (g.pendingRoom >= 0 || g.restartRequested) return;
    const double r = 0.01 * g.globals[spd].num();
    for (size_t k = 0; k < li.size(); k++) if (li[k]->createSerial <= serie) for (int id : rec[k]->first.v) if (auto it = m.find(id); it != m.end()) li[k]->alpha = (float)((double)li[k]->alpha - r);
}
// ---- tamano del texto: el juego esta hecho para 1920x1080 y en la Vita las letras quedaban en ~10 pixeles
bool gTextoSoloParrafo = false;   // en el cuadro de dialogo, el nombre se queda como estaba (tocaba la linea roja)
double gTextoK = 1;   // letras sueltas (fn_draw.cpp)
static int gGlobo[2] = {-1, -1}, gDialogo = -1;
static Value globo(Game& g, Ctx& c, Value* a, int n, int cod) {   // globos: crecen enteros (dibujo y texto) desde la instancia
    if (!c.self) return Value(); struct R { double k; ~R() { gTextoK = k; gfx::lupa(1, 0, 0); } } r{gTextoK};
    if (gTextoK > 1) { gfx::lupa(1.4f, c.self->x, c.self->y - 40); gTextoK = 1; }
    return g.call(cod, c, a, n);
}
static Value globo0(Game& g, Ctx& c, Value* a, int n) { return globo(g, c, a, n, gGlobo[0]); }
static Value globo1(Game& g, Ctx& c, Value* a, int n) { return globo(g, c, a, n, gGlobo[1]); }
static Value dialogo(Game& g, Ctx& c, Value* a, int n) {   // las pocas frases muy largas, a su tamano: no cabrian en el cuadro
    static int v1 = -1, v2, v3, v4, og; if (v1 < 0) { auto q = [&](const char* t) { for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == t) return (int)k; return 0; }; v2 = q("dialog"); v3 = q("dialog_number"); v4 = q("dialog"); auto it = g.d.objByName.find("o_gun"); og = it == g.d.objByName.end() ? -1 : it->second; v1 = q("dialog_emitter"); }
    struct R { double k; ~R() { gTextoK = k; } } r{gTextoK}; const Value* e = c.self ? c.self->vars.get(v1) : nullptr; Instance* em = e ? (e->ival() >= 100000 ? g.findInstance(e->ival()) : e->ival() >= 0 && e->ival() < (int)g.d.objects.size() ? g.firstOf(e->ival()) : nullptr) : nullptr; Instance* gu = og >= 0 ? g.firstOf(og) : nullptr;
    if (em && gu) { const Value *l = em->vars.get(v2), *k = gu->vars.get(v3); if (l && k) { int q = l->ival(), w = k->ival(); if (q >= 0 && q < (int)g.dsLists.size() && g.dsLists[q] && w >= 0 && w < (int)g.dsLists[q]->size()) { const std::string t = (*g.dsLists[q])[w].toString(); if (letras(t, t.size()) > 280) gTextoK = 1; } } }
    (void)v4; struct S { ~S() { gTextoSoloParrafo = false; } } s; gTextoSoloParrafo = true; return g.call(gDialogo, c, a, n);
}
// ---- atajos de logica (el usuario los permite para llegar a 60). VS_SINATAJOS o save/sinatajos12: todo despierto
// Inerte: sin eventos que hagan algo estando quieto (plantas, suelos, paredes, rocas): fuera del paso siempre que no se mueva. No cambia el juego.
// Lejos: adornos que solo importan cerca (botellas, sillas, tejados, aves, moscas): duermen fuera de la vista con 500 px de margen.
bool gAtajos = false;   // atajos de 12B6: apagados en Samurai Gunn
void duerme(Game& g) {
    enum { NADA, INERTE, LEJOS, MOSCA, HUELLA, VAPOR, RESTO, ENEMIGO, SUYO }; static std::vector<uint8_t> cl; static int mueve[4] = {-1, -1, -1, -1}, vObj = 0, vHp = 0;
    { static const bool cn = std::getenv("VS_CONTEO") != nullptr; if (cn && g.frame % 300 == 0) { std::map<int, int> q; for (auto& p : g.insts) if (p->alive) q[p->obj]++; std::vector<std::pair<int, int>> o; for (auto& e : q) o.push_back({e.second, e.first}); std::sort(o.rbegin(), o.rend()); std::string t; for (size_t k = 0; k < o.size() && k < 14; k++) t += g.d.objects[o[k].second].name + " " + std::to_string(o[k].first) + ", "; logf("[conteo] f%d %s: %s\n", g.frame, g.d.rooms[g.room].name.c_str(), t.c_str()); } }
    if (!gAtajos) return;
    if (cl.size() != g.d.objects.size()) {
        cl.assign(g.d.objects.size(), NADA); int paso = -1; for (size_t i = 0; i < g.d.codes.size(); i++) if (g.d.codes[i].name == "gml_Object_o_box_Step_0") paso = (int)i;
        auto ob = [&](const char* n) { auto it = g.d.objByName.find(n); return it == g.d.objByName.end() ? -1 : it->second; };
        for (size_t o = 0; o < cl.size(); o++) {
            bool inerte = g.collisionPairs[o].empty();
            for (auto& e : g.evList[o]) { const int t = (int)(e.first >> 32), s = (int)(e.first & 0xffffffff);
                if (t == EV_STEP) inerte &= e.second.code == paso || (e.second.code >= 0 && g.d.codes[e.second.code].ins.empty());
                else if (t == EV_ALARM) inerte &= e.second.code >= 0 && g.d.codes[e.second.code].ins.empty();
                else if (t == EV_OTHER) inerte &= s >= 2 && s <= 5; else if (t != EV_CREATE && t != EV_DESTROY && t != EV_DRAW) inerte = false; }
            if (inerte) cl[o] = INERTE;
        }
        for (const char* n : {"o_table", "o_cupboard", "o_piano", "o_fireplace", "o_bottle_1", "o_bottle_2", "o_chair_1", "o_chair_3", "o_jug", "o_jug_2", "o_bag_1", "o_bag_2", "o_roof", "o_fauna", "o_kook_board", "o_cook_chan", "o_boards_1", "o_bible", "o_bar_cup", "o_pliers", "o_plate"})
            if (int b = ob(n); b >= 0) for (size_t o = 0; o < cl.size(); o++) if (g.isA[o][b] && cl[o] != INERTE) cl[o] = LEJOS;
        if (int b = ob("o_fly"); b >= 0) cl[b] = MOSCA; if (int b = ob("o_trail"); b >= 0) cl[b] = HUELLA; if (int b = ob("o_cook_steam"); b >= 0) cl[b] = VAPOR;
        for (const char* n : {"o_garbage", "o_glass_part", "o_bottle_part", "o_hylz", "o_sh_hylz", "o_iron_part", "o_rock_part", "o_senin", "o_feather"}) if (int b = ob(n); b >= 0) cl[b] = RESTO;   // escombros y casquillos: parados no hacen nada; como mucho 40
        for (const char* n : {"o_enemy_gun", "o_body", "o_legs_drawner"}) if (int b = ob(n); b >= 0) for (size_t o = 0; o < cl.size(); o++) if (g.isA[o][b]) cl[o] = SUYO;
        if (int b = ob("o_enemy"); b >= 0) for (size_t o = 0; o < cl.size(); o++) if (g.isA[o][b]) cl[o] = ENEMIGO;
        for (size_t k = 0; k < g.d.varNames.size(); k++) { if (g.d.varNames[k] == "have_target") vObj = (int)k; if (g.d.varNames[k] == "hp") vHp = (int)k; }
        mueve[0] = ob("o_level_moover"); mueve[1] = ob("o_raft"); mueve[2] = ob("o_coach_control"); mueve[3] = ob("o_raft_control");
        int n[9] = {}; for (uint8_t c : cl) n[c]++; logf("[atajos] objetos inertes %d, duermen lejos %d\n", n[INERTE], n[LEJOS]);
    }
    bool viaja = false; for (int m : mueve) if (m >= 0 && !g.instancesOf(m).empty()) viaja = true;   // trenes, balsa y diligencia mueven el escenario: nadie duerme
    const ViewState& v = g.views[0]; const double x0 = v.xview - 500, x1 = v.xview + v.wview + 500, y0 = v.yview - 500, y1 = v.yview + v.hview + 500; static int sala = -1, desde = 0; static uint64_t serie = 0; extern uint64_t gSalaSerie; if (sala != g.room || serie != gSalaSerie) { sala = g.room; serie = gSalaSerie; desde = g.frame; }   // tambien al reiniciar la misma sala: la vista aun no sigue al jugador
    const bool listo = !viaja && g.viewsEnabled && g.frame > desde + 60;
    int restos = 0; if (listo && !(g.frame & 15)) { for (auto& p : g.insts) restos += p->alive && p->obj >= 0 && cl[p->obj] == RESTO; if (restos > 40) for (auto& p : g.insts) if (restos > 40 && p->alive && p->obj >= 0 && cl[p->obj] == RESTO) { g.destroyInstance(p.get(), false); restos--; } }
    for (auto& p : g.insts) {   // cada instancia se revisa uno de cada 8 pasos
        Instance* i = p.get(); if (((i->id + g.frame) & 7) || i->obj < 0 || !cl[i->obj] || !i->alive) continue;
        const int c = cl[i->obj]; uint8_t d = 0;
        if (listo) {
            if (c == INERTE) d = i->path_index < 0 && i->gravity == 0 && (i->image_speed == 0 || g.imageNumber(i) <= 1);
            else {
                const double R = i->sprite >= 0 && i->sprite < (int)g.sprites.size() ? g.sprites[i->sprite].ext * std::max(std::fabs(i->xscale), std::fabs(i->yscale)) : 0;
                if (i->x + R < x0 || i->x - R > x1 || i->y + R < y0 || i->y - R > y1) { if (c == HUELLA || c == VAPOR || c == RESTO) { g.destroyInstance(i, false); continue; } 
                    if (c == SUYO) d = 3; else if (c == ENEMIGO) { const Value *t = i->vars.get(vObj), *h = i->vars.get(vHp); d = t && h && t->num() == 0 && h->num() > 0 ? 3 : 0; } else d = c == MOSCA ? 2 : i->path_index < 0; }
                else if (c == RESTO) { bool al = false; for (int q = 0; q < 12; q++) if (i->alarm[q] >= 0 && g.findEvent(i->obj, EV_ALARM, q).code >= 0) al = true; d = i->speed == 0 && !al; }
            }
        }
        i->dorm = d;
    }
}
// armas de los enemigos: sus choques con paredes solo las encogen al dibujarlas; lejos de la vista no hace falta
bool i_lejos(Game& g, const Instance* i) {
    static int b = -2; if (b == -2) { auto it = g.d.objByName.find("o_enemy_gun"); b = it == g.d.objByName.end() ? -1 : it->second; }
    if (!gAtajos || b < 0 || i->obj < 0 || !g.isA[i->obj][b]) return false; const ViewState& v = g.views[0]; return i->x < v.xview - 500 || i->x > v.xview + v.wview + 500 || i->y < v.yview - 500 || i->y > v.yview + v.hview + 500;
}
// scr_chance_value: el Draw del jugador la llama ~140 veces por frame y no usa el resultado
static int gAzar = -1, gJugadorDraw = -1;
static Value azar(Game& g, Ctx& c, Value* a, int n) { if (gAtajos && g.curCode == gJugadorDraw) return Value(1.0); return g.call(gAzar, c, a, n); }
// o_door, Step: sus pruebas de choque solo sirven para sonar si la puerta giro mas de 5 grados. Si no, se responden sin mirar (mismo resultado)
static BuiltinFn gChoque = nullptr; static int gPuertaStep = -1, gPrevAng = -1;
static Value choquePuerta(Game& g, Ctx& c, Value* a, int n) {
    if (gAtajos && g.curCode == gPuertaStep && c.self) { const Value* p = c.self->vars.get(gPrevAng); if (p && std::fabs(p->num() - (double)c.self->angle) <= 5) return Value(0.0); }
    return gChoque(g, c, a, n);
}
// o_garbage, Draw (escombros en vuelo): la sombra con las capas juntadas, como scr_mb
// draw_text_outline / draw_text_outline_transf (marcador de balas y textos con borde): el borde son 8 textos a 45 grados. Mismo dibujo, sin la maquina virtual
static int gNatBorde = -1, gNatBordeT = -1; static Game::AotFn gBordeOrig = nullptr, gBordeTOrig = nullptr;
static inline float snapF(float r) { float ip; float fr = std::modf(r, &ip); return std::fabs(fr) < 9.99999975e-05f ? ip : r; }
static Value bordeComun(Game& g, Ctx& c, Value* a, int n, bool tr) {
    Game::AotFn o = tr ? gBordeTOrig : gBordeOrig; if (n < (tr ? 9 : 6)) return o ? o(g, c, a, n) : Value();
    const double paso = a[5].num(); if (!(paso > 0)) return o ? o(g, c, a, n) : Value();
    const uint32_t antes = g.drawColour; g.drawColour = (uint32_t)a[4].num() & 0xFFFFFF; const std::string t = a[2].toString(); const double x = a[0].num(), y = a[1].num(), d = a[3].num();
    const double xs = tr ? a[6].num() : 1, ys = tr ? a[7].num() : 1, an = tr ? a[8].num() : 0; const uint32_t k = g.drawColour; const float lf = (float)d;
    for (double L = 45; L < 405.0; L += 720.0 / paso) { const float dir = (float)L;   // recorte: 4 pasadas (diagonales) en vez de 8; el centro igual
        g.drawText(x + (double)snapF(std::cos(dir * 0.017453292f) * lf), y + (double)snapF(lf * std::sin(dir * -0.017453292f)), t, xs, ys, an, k, k, k, k, g.drawAlpha, -1, -1); }
    g.drawColour = antes; g.drawText(x, y, t, xs, ys, an, antes, antes, antes, antes, g.drawAlpha, -1, -1); return Value();
}
static Value natBorde(Game& g, Ctx& c, Value* a, int n) { return bordeComun(g, c, a, n, false); }
static Value natBordeT(Game& g, Ctx& c, Value* a, int n) { return bordeComun(g, c, a, n, true); }
// scr_translate: busca el texto y cambia {E}, {space}... por el nombre de cada boton (13 busquedas por texto). Solo depende del numero, el idioma y los
// botones definidos: se recuerda el resultado (en la entrada a una sala se llama ~130 veces)
static int gNatTrad = -1; static Game::AotFn gTradOrig = nullptr;
static Value natTrad(Game& g, Ctx& c, Value* a, int n) {
    static int ix[11] = {}; static bool listo = false; static std::map<std::array<double, 12>, std::string> memo;
    if (!listo) { listo = true; const char* nm[11] = {"lenguage", "up", "left", "down", "right", "reload", "action", "see", "change_weapon", "throw", "gp"};
        for (int q = 0; q < 11; q++) for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == nm[q]) ix[q] = (int)k; }
    auto original = [&]() { Game::AotFn nat = g.aot[gNatTrad]; g.aot[gNatTrad] = gTradOrig; Value r = g.call(gNatTrad, c, a, n); g.aot[gNatTrad] = nat; return r; };
    if (n < 1 || a[0].isStr()) return original();
    std::array<double, 12> k; k[0] = a[0].num(); for (int q = 0; q < 11; q++) k[q + 1] = g.globals[ix[q]].isStr() ? -12345.678 : g.globals[ix[q]].num();
    auto it = memo.find(k); if (it != memo.end()) return Value::str(it->second);
    Value r = original(); if (r.isStr()) { if (memo.size() > 4000) memo.clear(); memo[k] = r.toString(); } return r;
}
// Menu principal: sin el anuncio de la version de Switch ni el del DLC «The Apostles» (o_menu_switch_button y o_DLC_overlay se quitan al crearse).
// Con save/dlcmenu (o VS_DLCMENU) vuelven: para cuando se compre el DLC. El motor responde que el DLC no esta comprado.
bool testFileExists(const std::string& dir, const std::string& base);
static int gNatQuita[2] = {-1, -1};
static Value natQuita(Game& g, Ctx& c, Value*, int) { if (c.self) g.destroyInstance(c.self, false); return Value(); }
static int gNatResto = -1;
static Value natResto(Game& g, Ctx& c, Value*, int) {
    Instance* s = c.self; if (!s) return Value(); static int vS = -1, vX, vY, vCol, vQ, vLen, vI;
    if (vS < 0) { auto q = [&](const char* t) { for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == t) return (int)k; return 0; }; vX = q("shadx"); vY = q("shady"); vCol = q("col"); vQ = q("quality"); vLen = q("len"); vI = q("i"); vS = q("shad"); }
    const Value* sh = s->vars.get(vS);
    if (sh && sh->truthy() && s->speed > 0) {
        const ViewState& v = g.views[0]; if (s->x < v.xview - 1200 || s->x > v.xview + v.wview + 1200 || s->y < v.yview - 1200 || s->y > v.yview + v.hview + 1200) return Value();
        if (s->sprite >= 0 && s->sprite < (int)g.sprites.size() && g.sprites[s->sprite].valid) {
            const double sx = g.globals[vX].num(), sy = g.globals[vY].num(); const uint32_t k = (uint32_t)g.globals[vCol].num() & 0xFFFFFF;
            if (g.globals[vQ].num() == 1) {
                const Value* pl = s->vars.get(vLen); const int len = pl ? std::min(63, (int)std::floor(pl->num())) : 0; double libre = 1; int junta = 0, nc = 0; std::pair<int, double> capas[64];
                for (int i = 0; i <= len; i++) { libre *= 1 - 0.4 / (1 + i); if (++junta >= gSombraPaso || i == len) { capas[nc++] = {i, 1 - libre}; libre = 1; junta = 0; } }
                drawSombra(g, s->sprite, s->image_index, s->x, s->y, s->xscale, s->yscale, s->angle, k, sx, sy, capas, nc);
                s->vars[vI] = Value((double)(std::max(-1, len) + 1));   // el original deja aqui el contador
            } else g.drawSpriteFrame(s->sprite, s->image_index, s->x - 6, s->y - 9, s->xscale, s->yscale, s->angle, k, 0.2 * s->alpha);
        }
    }
    g.drawInstanceDefault(s); return Value();
}
// Dibujo "LT / RT" de los dialogos (s_gp_tutor): con mando, el icono R de la Vita (avanzar es R). Frame 0 contorno, 3 relleno que late
int gSprBotonLR = -2;
extern int gTextoFuente;
bool botonVita(Game& g, int spr, int fi, double x, double y, double xs, double ys, double alpha) {
    if (!g.in.gpConnected || gTextoFuente < 0) return false; if (fi != 0) return true;   // solo el contorno: el resto de fotogramas no se pinta
    const RSprite& s = g.sprites[spr]; const double cx = x + (s.w * 0.5 - s.ox) * xs, cy = y + (s.h * 0.5 - s.oy) * ys;
    const int f = g.fontCur, ha = g.drawHalign, va = g.drawValign; g.fontCur = gTextoFuente; g.drawHalign = 1; g.drawValign = 1;
    static const std::string r = "\x16"; const double k = 2.6 * std::fabs(ys); g.drawText(cx, cy, r, k, k, 0, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, alpha, -1, -1);
    g.fontCur = f; g.drawHalign = ha; g.drawValign = va; return true;
}
// ---- effect_create_above / _below: el juego solo usa ef_ring (1). Anillo que crece y se desvanece en 15 pasos; los demas tipos, un destello
struct Efecto { int tipo, f0; float x, y, tam; uint32_t col; bool encima; }; static std::vector<Efecto> gEfectos;
static Value efecto(Game& g, Value* a, bool encima) { if (gEfectos.size() < 64) gEfectos.push_back({a[0].ival(), g.frame, (float)a[1].num(), (float)a[2].num(), (float)a[3].num(), (uint32_t)a[4].num() & 0xFFFFFF, encima}); return Value(); }
VS_FN(effect_create_above) { return efecto(g, a, true); }
VS_FN(effect_create_below) { return efecto(g, a, false); }
VS_FN(effect_clear) { gEfectos.clear(); return Value(); }
void efectosDibuja(Game& g, bool encima) {
    for (size_t k = 0; k < gEfectos.size();) {
        const Efecto& e = gEfectos[k]; const int t = g.frame - e.f0; if (t >= 15 || t < 0) { gEfectos.erase(gEfectos.begin() + k); continue; }
        if (e.encima == encima && !gfx::discarding()) {
            const float q = t / 15.f, r = (20 + 40 * (e.tam + 1)) * (0.2f + q), al = 1 - q; const int N = 24;
            for (int s = 0; s < N; s++) { const float p0 = s * 6.2831853f / N, p1 = (s + 1) * 6.2831853f / N; gfx::line(e.x + r * std::cos(p0), e.y + r * std::sin(p0), e.x + r * std::cos(p1), e.y + r * std::sin(p1), e.col, e.col, al, 4 + 4 * (e.tam + 1) * (1 - q)); }
        }
        k++;
    }
}
static int gNatCaja = -1, gNatSuelo = -1, gNatHuella = -1, gNatSangre = -1;
void ponEventosNativos(Game& g) { if (gNatCaja >= 0) { g.aot[gNatCaja] = natMb; g.aotEnabled = true; } if (gNatSuelo >= 0) { g.aot[gNatSuelo] = natSuelo; g.aotEnabled = true; } if (gNatHuella >= 0) g.aot[gNatHuella] = natHuella; if (gNatSangre >= 0 && !std::getenv("VS_SINSANGRE")) { g.aot[gNatSangre] = natSangre; g.aotEnabled = true; }
    if (!std::getenv("VS_DLCMENU") && !testFileExists(g.saveDir, "dlcmenu")) for (int k : gNatQuita) if (k >= 0) { g.aot[k] = natQuita; g.aotEnabled = true; }
    if (gAtajos && gNatResto >= 0) { g.aot[gNatResto] = natResto; g.aotEnabled = true; }
    if (gAtajos && !std::getenv("VS_SINTRAD") && gNatTrad >= 0 && g.aot[gNatTrad] != natTrad) { gTradOrig = g.aot[gNatTrad]; g.aot[gNatTrad] = natTrad; g.aotEnabled = true; }
    if (gAtajos && gNatBorde >= 0 && g.aot[gNatBorde] != natBorde) { logf("[atajos] textos con borde en C++\n"); gBordeOrig = g.aot[gNatBorde]; g.aot[gNatBorde] = natBorde; g.aotEnabled = true; } if (gAtajos && gNatBordeT >= 0 && g.aot[gNatBordeT] != natBordeT) { gBordeTOrig = g.aot[gNatBordeT]; g.aot[gNatBordeT] = natBordeT; g.aotEnabled = true; }
    { auto it = g.d.spriteByName.find("s_gp_tutor"); gSprBotonLR = it == g.d.spriteByName.end() ? -1 : it->second; }
    if (gNatCaja < 0) return;
    if (auto it = g.d.objByName.find("o_trail"); it != g.d.objByName.end() && g.collisionPairs[it->second] == std::vector<int>{it->second}) gObjHuella = it->second;
    gSoloSombra.assign(g.d.objects.size(), 0);
    for (size_t o = 0; o < g.d.objects.size(); o++) { const int k = g.findEvent((int)o, EV_DRAW, 0).code; if (k < 0) continue; const auto& in = g.d.codes[k].ins;
        gSoloSombra[o] = k == gNatCaja || (in.size() == 2 && in[0].op == 217 && in[0].b == 0 && in[0].a >= 0 && in[0].a < (int)g.d.functions.size() && g.d.functions[in[0].a] == "scr_mb" && in[1].op == 158); }
}
bool testFileExists(const std::string& dir, const std::string& base);
void ponNativos(Game& g, bool si) {
    if (std::getenv("VS_SINATAJOS") || testFileExists(g.saveDir, "sinatajos12")) gAtajos = false; else {
#ifdef __vita__
        gSombraPaso = 3;
#endif
        if (const char* q = std::getenv("VS_SOMBRA")) gSombraPaso = std::max(1, std::atoi(q)); }
    if (!si) { gTextoK = 1; return; }
    if (std::getenv("VS_TEXTO1") || testFileExists(g.saveDir, "textooriginal")) gTextoK = 1;
    for (size_t i = 0; i < g.d.functions.size(); i++) if (g.d.functions[i] == "scr_mb") { g.funcs[i] = natMb; g.funcScript[i] = -1; }
        else if (g.d.functions[i] == "scr_chance_value") { gAzar = g.funcScript[i]; g.funcs[i] = azar; } else if (g.d.functions[i] == "scr_bubble_message") { gGlobo[0] = g.funcScript[i]; g.funcs[i] = globo0; } else if (g.d.functions[i] == "talk_message") { gGlobo[1] = g.funcScript[i]; g.funcs[i] = globo1; } else if (g.d.functions[i] == "scr_dialog") { gDialogo = g.funcScript[i]; g.funcs[i] = dialogo; }
    for (size_t i = 0; i < g.d.varNames.size(); i++) if (g.d.varNames[i] == "prev_angle") gPrevAng = (int)i;
    for (size_t i = 0; i < g.d.codes.size(); i++) if (g.d.codes[i].name == "gml_Object_o_door_Step_0") gPuertaStep = (int)i; else if (g.d.codes[i].name == "gml_Object_o_garbage_Draw_0") gNatResto = (int)i; else if (g.d.codes[i].name == "gml_Object_o_menu_switch_button_Create_0") gNatQuita[0] = (int)i; else if (g.d.codes[i].name == "gml_Object_o_DLC_overlay_Create_0") gNatQuita[1] = (int)i; else if (g.d.codes[i].name == "gml_Script_scr_translate") gNatTrad = (int)i; else if (g.d.codes[i].name == "gml_Script_draw_text_outline") gNatBorde = (int)i; else if (g.d.codes[i].name == "gml_Script_draw_text_outline_transf") gNatBordeT = (int)i;
    if (gPuertaStep >= 0 && gPrevAng >= 0) for (size_t i = 0; i < g.d.functions.size(); i++) if (g.d.functions[i] == "place_meeting" && g.funcs[i]) { gChoque = g.funcs[i]; g.funcs[i] = choquePuerta; }
    for (size_t i = 0; i < g.d.codes.size(); i++) if (g.d.codes[i].name == "gml_Object_o_box_Draw_0") gNatCaja = (int)i; else if (g.d.codes[i].name == "gml_Object_o_player_Draw_0") gJugadorDraw = (int)i; else if (g.d.codes[i].name == "gml_Object_o_staff_drawner_Draw_72") gNatSuelo = (int)i; else if (g.d.codes[i].name == "gml_Object_o_trail_Step_0") gNatHuella = (int)i; else if (g.d.codes[i].name == "gml_Object_o_blood_part_Draw_0") gNatSangre = (int)i;   // el primero es el mismo codigo que scr_mb
}
} // namespace vs
