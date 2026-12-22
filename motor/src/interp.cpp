// 60 imagenes por segundo sin cambiar el ritmo del juego. La logica sigue a 40 pasos por segundo (room_speed del original);
// entre dos pasos se dibuja con las posiciones de instancias y camaras a medio camino (la imagen va hasta un paso, 25 ms, por
// detras). El juego cambia cosas en sus eventos Draw (temblores, textos que suben, fondos que avanzan), asi que solo el primer
// dibujo tras cada paso cuenta ("real"): en los demas ("extra") se guarda el estado y se devuelve, para que nada avance de mas.
#include "interp.h"
#include "runtime.h"
#include <cmath>
#include <cstring>
#include <random>
#include <unordered_map>

namespace vs { namespace interp {
bool gSinEfectos = false;
namespace {
struct Pos { float x, y; };
std::unordered_map<int, Pos> gAntes;
double gVista[8][4]; int gSala = -1;
struct Copia {
    Instance* i; float x, y, xprev, yprev, hspeed, vspeed, speed, direction, image_index, image_speed, xscale, yscale, angle, alpha, depth;
    uint32_t blend; int sprite, mask; bool visible, alive, active; double alarm[12]; VarStore vars;
};
std::vector<Copia> gCopia;
struct Movida { Instance* i; float x, y, ix, iy; };
std::vector<Movida> gMovidas;
// Que puede cambiar el codigo de un evento Draw: 0 nada de instancias, 1 la propia, 2 otras (with, other, objeto.variable).
// Los bloques (900 en showdownfuji) solo dibujan: no hace falta guardar su estado en cada imagen extra.
int cambia(const Game& g, int code, std::vector<int>& visto) {
    if (code < 0 || code >= (int)g.d.codes.size()) return 0;
    if (visto[code] >= 0) return visto[code];
    visto[code] = 0; int r = 0;
    for (const Ins& in : g.d.codes[code].ins) {
        if (in.op == 69) { if (in.inst == -7 || in.inst == -5) continue; r = std::max(r, in.inst == -1 ? 1 : 2); }
        else if (in.op == 186) r = 2;   // with
        else if (in.op == 217 && in.a >= 0 && in.a < (int)g.d.functions.size()) {
            const std::string& f = g.d.functions[in.a];
            for (const char* m : {"instance_", "event_", "motion_", "move_", "path_", "action_"}) if (f.compare(0, std::strlen(m), m) == 0 && f != "instance_exists" && f != "instance_number") r = 2;
            for (auto& sc : g.d.scripts) if (sc.name == f) { r = std::max(r, cambia(g, sc.code, visto)); break; }
        }
    }
    return visto[code] = r;
}
constexpr float kSalto = 32;   // mas lejos que esto en un paso no es movimiento (reaparecer, cruzar de un borde al otro)
}

void antesDePaso(Game& g) {
    gAntes.clear(); gSala = g.room;
    for (auto& p : g.insts) if (p->alive) gAntes[p->id] = {p->x, p->y};
    for (int v = 0; v < 8; v++) { gVista[v][0] = g.views[v].xview; gVista[v][1] = g.views[v].yview; gVista[v][2] = g.views[v].wview; gVista[v][3] = g.views[v].hview; }
}

void dibuja(Game& g, double a, bool extra) {
    static std::vector<char> pinta;   // objetos con algun evento Draw (son los unicos cuyo estado puede cambiar al dibujar)
    if (pinta.size() != g.d.objects.size()) {
        pinta.assign(g.d.objects.size(), 0);
        std::vector<int> visto(g.d.codes.size(), -1);
        for (size_t o = 0; o < pinta.size(); o++) for (int sub : {0, 64, 72, 73, 74, 75, 76, 77}) pinta[o] = std::max<int>(pinta[o], cambia(g, g.findEvent((int)o, EV_DRAW, sub).code, visto));
    }
    static IntMap<Value> globales; static std::mt19937 azar; static decltype(g.views) vistas; static decltype(g.bgs) fondos;
    int sigId = 0; uint64_t serie = 0;
    if (extra) {
        globales = g.globals; azar = *g.rng; fondos = g.bgs; sigId = g.nextId; serie = g.serial;
        gCopia.clear(); bool todas = false;   // un Draw vivo que toca a otras: se guardan todas
        for (auto& p : g.insts) if (p->alive && p->obj >= 0 && pinta[p->obj] == 2) { todas = true; break; }
        for (auto& p : g.insts) {
            Instance* i = p.get(); if (!i->alive || i->obj < 0 || (!todas && !pinta[i->obj])) continue;
            gCopia.push_back({i, i->x, i->y, i->xprev, i->yprev, i->hspeed, i->vspeed, i->speed, i->direction, i->image_index, i->image_speed, i->xscale, i->yscale, i->angle, i->alpha,
                              i->depth, i->blend, i->sprite, i->mask, i->visible, i->alive, i->active, {}, i->vars});
            std::copy(i->alarm, i->alarm + 12, gCopia.back().alarm);
        }
        gSinEfectos = true;
    }
    // poner todo a medio camino
    gMovidas.clear(); vistas = g.views;
    const bool menu = g.d.rooms[g.room].name.compare(0, 3, "rm_") == 0;   // los menus calculan cosas a partir de la camara al dibujar
    if (g.room == gSala && a < 1 && !menu) {
        const float f = (float)a;
        for (auto& p : g.insts) {
            Instance* i = p.get(); if (!i->alive || !i->active || !i->visible) continue;
            auto it = gAntes.find(i->id); if (it == gAntes.end()) continue;
            const float dx = i->x - it->second.x, dy = i->y - it->second.y;
            if ((dx == 0 && dy == 0) || std::fabs(dx) > kSalto || std::fabs(dy) > kSalto) continue;
            const float ix = std::nearbyint(it->second.x + dx * f), iy = std::nearbyint(it->second.y + dy * f);
            gMovidas.push_back({i, i->x, i->y, ix, iy}); i->x = ix; i->y = iy;
        }
        for (int v = 0; v < 8; v++) {
            auto& w = g.views[v]; double* c[4] = {&w.xview, &w.yview, &w.wview, &w.hview};
            for (int k = 0; k < 4; k++) if (std::fabs(*c[k] - gVista[v][k]) <= 64) *c[k] = gVista[v][k] + (*c[k] - gVista[v][k]) * a;
        }
    }
    const auto puestas = g.views;
    g.draw();
    // devolver: lo que el propio dibujo haya cambiado (textos que suben, camara de los creditos) se conserva
    for (auto& m : gMovidas) { m.i->x = m.i->x == m.ix ? m.x : m.x + (m.i->x - m.ix); m.i->y = m.i->y == m.iy ? m.y : m.y + (m.i->y - m.iy); }
    for (int v = 0; v < 8; v++) {
        auto& w = g.views[v]; const auto& q = puestas[v]; const auto& o = vistas[v];
        w.xview = o.xview + (w.xview - q.xview); w.yview = o.yview + (w.yview - q.yview); w.wview = o.wview + (w.wview - q.wview); w.hview = o.hview + (w.hview - q.hview);
    }
    if (!extra) return;
    gSinEfectos = false; g.views = vistas;
    for (auto& p : g.insts) if (p->createSerial > serie) p->alive = false;   // creadas al dibujar: fuera, sin su evento
    for (auto& c : gCopia) {
        Instance* i = c.i;
        i->x = c.x; i->y = c.y; i->xprev = c.xprev; i->yprev = c.yprev; i->hspeed = c.hspeed; i->vspeed = c.vspeed; i->speed = c.speed; i->direction = c.direction;
        i->image_index = c.image_index; i->image_speed = c.image_speed; i->xscale = c.xscale; i->yscale = c.yscale; i->angle = c.angle; i->alpha = c.alpha; i->depth = c.depth;
        i->blend = c.blend; i->sprite = c.sprite; i->mask = c.mask; i->visible = c.visible; i->alive = c.alive; i->active = c.active;
        std::copy(c.alarm, c.alarm + 12, i->alarm); i->vars = c.vars;
    }
    g.purgeDead();
    g.globals = globales; *g.rng = azar; g.bgs = fondos; g.nextId = sigId; g.serial = serie;
}
}} // namespace vs::interp
