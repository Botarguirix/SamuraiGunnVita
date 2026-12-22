// showdownfuji repinta cada paso ~900 bloques en la textura del suelo (SCREENCONTROL_Step_2): el 30 % del tiempo en la Vita.
// Si no ha cambiado nada de lo que se pinta (camara, sala, bloques y sus variables) la textura del paso anterior sigue
// valiendo: los with de ese tramo no recorren nada y no se toca la textura. Solo es dibujo; la partida no cambia.
// VS_SUELO=0 lo desactiva (para comparar imagenes en el PC).
#include "runtime.h"
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace vs {
bool gSueloQuieto = false;
extern uint64_t gSalaSerie;

bool sueloIgual(Game& g, Instance* self, int surfId, int handle) {
    static const bool apagado = [] { const char* e = std::getenv("VS_SUELO"); return e && *e == '0'; }();
    if (apagado || !self || g.curCode < 0 || g.views.empty() || g.d.codes[g.curCode].name != "gml_Object_SCREENCONTROL_Step_2") return false;
    static int varSuelo = -1;
    if (varSuelo < 0) for (size_t k = 0; k < g.d.varNames.size(); k++) if (g.d.varNames[k] == "groundSurface") { varSuelo = (int)k; break; }
    const Value* s = varSuelo >= 0 ? self->vars.get(varSuelo) : nullptr;
    if (!s || (int)s->num() != surfId) return false;   // la textura de la sangre cambia siempre
    uint64_t h = 1469598103934665603ull;
    auto mete = [&](double v) { uint64_t b; std::memcpy(&b, &v, 8); h = (h ^ b) * 1099511628211ull; };
    mete((double)gSalaSerie); mete(g.room); mete(handle);
    mete(g.views[0].xview); mete(g.views[0].yview);
    static std::vector<int> objs;
    if (objs.empty()) for (int o : {119, 107, 99, 100, 101, 95, 111, 112, 94}) if (o < (int)g.d.objects.size()) objs.push_back(o);
    for (int o : objs) {
        mete(o);
        for (Instance* i : g.instancesOf(o)) {
            if (!i->alive) continue;
            mete(i->id); mete(i->x); mete(i->y); mete(i->sprite); mete(i->image_index); mete(i->angle); mete(i->xscale); mete(i->yscale);
            i->vars.forEach([&](int k, const Value& v) { mete(k); mete(v.num()); });
        }
    }
    static uint64_t antes = 0;
    bool igual = h == antes; antes = h;
    return igual;
}
}
