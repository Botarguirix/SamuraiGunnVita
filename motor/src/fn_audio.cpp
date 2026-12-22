// Funciones audio_* de GMS1 sobre el mezclador propio.
#include <unordered_map>
#include "runtime.h"
#include "audio.h"
#include <algorithm>
#include <cmath>

namespace vs {

static const int kInstBase = 400000; // ids de instancias de sonido: como el original de GMS 1.4 (medido en M4: 400000 + n, docs/M4_HUELLA.md)
static std::map<int, int> gEmitterGain; // emitter -> gain*1000
static int gMusicVoice = 0; static float gMusicGain = 1;

static bool soundPath(Game& g, int snd, std::string& path, bool& ogg) {
    if (snd < 0 || snd >= (int)g.d.sounds.size()) return false;
    const Sound& s = g.d.sounds[snd];
    // buscar la version .ogg de cada sonido costaba ~20 ms de tarjeta la primera vez que sonaba: solo si vsdata/snd/comprimidos existe (12B6 no tiene)
    static const bool hayOgg = [&] { FILE* f = std::fopen((g.dataDir + "/snd/comprimidos").c_str(), "rb"); if (f) std::fclose(f); return f != nullptr; }();
    if (hayOgg && s.embedded >= 0) {   // los largos estan comprimidos (tools/vsaudio)
        static std::unordered_map<int, bool> esOgg; auto it = esOgg.find(s.embedded);
        if (it == esOgg.end()) { FILE* f = std::fopen((g.dataDir + "/snd/" + std::to_string(s.embedded) + ".ogg").c_str(), "rb"); if (f) std::fclose(f); it = esOgg.emplace(s.embedded, f != nullptr).first; }
        if (it->second) { path = g.dataDir + "/snd/" + std::to_string(s.embedded) + ".ogg"; ogg = true; return true; }
    }
    if (s.embedded >= 0) {   // Samurai Gunn: 3 canciones incrustadas son Ogg aunque se extraigan como .wav; se mira la cabecera una vez por sonido
        static std::unordered_map<int, bool> dentroOgg; path = g.dataDir + "/snd/" + std::to_string(s.embedded) + ".wav";
        auto d = dentroOgg.find(s.embedded);
        if (d == dentroOgg.end()) {
            char m[4] = {}; if (FILE* f = std::fopen(path.c_str(), "rb")) { if (std::fread(m, 1, 4, f) != 4) m[0] = 0; std::fclose(f); }
            d = dentroOgg.emplace(s.embedded, std::string(m, 4) == "OggS").first;
        }
        ogg = d->second; return true;
    }
    if (!s.file.empty()) {
        path = g.gameDir + "/" + s.file;
        ogg = s.file.size() > 4 && (s.file.substr(s.file.size() - 4) == ".ogg" || s.file.substr(s.file.size() - 4) == ".OGG");
        if (s.file.size() > 5 && s.file.substr(s.file.size() - 5) == ".oggx") ogg = true;   // Momodora: Ogg con otra extension
        if (!ogg && s.file.find('.') == std::string::npos) { path += ".ogg"; ogg = true; }
        return true;
    }
    return false;
}

static int gDetId = 1;
static int playSnd(Game& g, int snd, bool loop, float gain) {
    if (g.det) return kInstBase + gDetId++;   // modo determinista: el audio no influye en la logica
    std::string path; bool ogg;
    if (!soundPath(g, snd, path, ogg)) { g.warnOnce("sonido invalido " + std::to_string(snd)); return -1; }
    float vol = g.d.sounds[snd].volume > 0 ? g.d.sounds[snd].volume : 1.0f;
    double t0 = Game::profNow();
    int v = audio::play(path, ogg, loop, gain * vol, 1.0f, snd);
    double ms = (Game::profNow() - t0) / 1000.0; g.audioMs += ms; g.audioCalls++;
    if (ms > 20 || g.perfVerbose) logf("[audio] play %.1f ms %s\n", ms, path.c_str());
    return v > 0 ? kInstBase + v : -1;
}

// Momodora: musica por streams (audio_create_stream con los .oggx de music/) y sonidos con posicion (sin posicion de momento)
VS_FN(audio_create_stream) {
    Sound snd; snd.name = a[0].toString(); snd.file = a[0].toString(); snd.embedded = -1; snd.volume = 1;
    g.d.sounds.push_back(snd); return Value((double)(g.d.sounds.size() - 1));
}
VS_FN(audio_destroy_stream) { return Value(); }
// ---- sonido con posicion: solo volumen por distancia (modelo lineal con tope, el unico que pide el juego)
struct Emisor { bool vivo = false; float gain = 1, x = 0, y = 0, ref = 100, max = 100000, fac = 1; };
static std::vector<Emisor> gEm; static float gOyeX = 0, gOyeY = 0;
struct VozPos { int id; int em; float vol, ult; Emisor fijo; }; static std::vector<VozPos> gVozPos;
static float lejania(const Emisor& e) {
    float d = std::hypot(e.x - gOyeX, e.y - gOyeY); if (e.max <= e.ref) return d <= e.ref ? 1.f : 0.f;
    d = std::min(std::max(d, e.ref), e.max); return std::max(0.f, std::min(1.f, 1 - e.fac * (d - e.ref) / (e.max - e.ref)));
}
static Emisor* emi(const Value& v) { int k = v.ival(); return k >= 0 && k < (int)gEm.size() && gEm[k].vivo ? &gEm[k] : nullptr; }
static int playPos(Game& g, int snd, bool loop, int em, const Emisor& e) {
    float k = lejania(e) * e.gain; if (k <= 0 && !loop) return g.det ? playSnd(g, snd, loop, 0) : -1;   // no se oiria: ni se abre
    int id = playSnd(g, snd, loop, k); if (id > 0 && !g.det) gVozPos.push_back({id, em, g.d.sounds[snd].volume > 0 ? g.d.sounds[snd].volume : 1.0f, k, e});
    return id;
}
VS_FN(audio_play_sound_at) { Emisor e; e.x = (float)a[1].num(); e.y = (float)a[2].num(); e.ref = (float)a[4].num(); e.max = (float)a[5].num(); e.fac = (float)a[6].num(); return Value((double)playPos(g, a[0].ival(), a[7].truthy(), -1, e)); }
VS_FN(audio_sound_gain) {
    int id = a[0].ival();
    if (id >= kInstBase) audio::setGain(id - kInstBase, (float)a[1].num(), (int)a[2].num());
    else if (id >= 0 && id < (int)g.d.sounds.size()) { g.d.sounds[id].volume = std::max(0.0001f, (float)a[1].num()); audio::setGainTag(id, (float)a[1].num(), (int)a[2].num()); }
    return Value();
}
VS_FN(audio_sound_get_gain) {
    int id = a[0].ival(); if (g.det) return Value(1.0);
    return Value(id >= kInstBase ? (double)audio::gain(id - kInstBase) : id >= 0 && id < (int)g.d.sounds.size() ? (double)g.d.sounds[id].volume : 0.0);
}

void Game::audioInit() { audio::init(); }
void Game::audioUpdate() {
    if (frame % 4) return;
    for (size_t k = 0; k < gVozPos.size();) {
        VozPos& v = gVozPos[k]; if (!audio::playing(v.id - kInstBase)) { v = gVozPos.back(); gVozPos.pop_back(); continue; }
        if (v.em >= 0 && v.em < (int)gEm.size() && gEm[v.em].vivo) v.fijo = gEm[v.em];
        float n = lejania(v.fijo) * v.fijo.gain; if (std::fabs(n - v.ult) > 0.01f) { v.ult = n; audio::setGain(v.id - kInstBase, n * v.vol, 60); }
        k++;
    }
}

VS_FN(audio_play_sound) { return Value((double)playSnd(g, a[0].ival(), a[2].truthy(), 1.0f)); }
VS_FN(sound_play) { return Value((double)playSnd(g, a[0].ival(), false, 1.0f)); }
VS_FN(audio_play_sound_on) {
    Emisor* e = emi(a[0]); return Value((double)(e ? playPos(g, a[1].ival(), a[2].truthy(), a[0].ival(), *e) : playSnd(g, a[1].ival(), a[2].truthy(), 1)));
}
VS_FN(audio_play_music) {
    if (gMusicVoice) audio::stop(gMusicVoice - kInstBase);
    gMusicVoice = playSnd(g, a[0].ival(), a[1].truthy(), gMusicGain);
    return Value((double)gMusicVoice);
}
VS_FN(audio_stop_music) { if (gMusicVoice > 0) audio::stop(gMusicVoice - kInstBase); gMusicVoice = 0; return Value(); }
VS_FN(audio_music_gain) {
    gMusicGain = (float)a[0].num();
    if (gMusicVoice > 0) audio::setGain(gMusicVoice - kInstBase, gMusicGain, (int)a[1].num());
    return Value();
}
VS_FN(audio_stop_sound) {
    int id = a[0].ival();
    if (id >= kInstBase) audio::stop(id - kInstBase); else audio::stopTag(id);
    return Value();
}
VS_FN(audio_stop_all) { audio::stopAll(); gMusicVoice = 0; return Value(); }
VS_FN(audio_is_playing) {
    int id = a[0].ival();
    if (g.det) return Value(0.0);
    return Value((id >= kInstBase ? audio::playing(id - kInstBase) : audio::playingTag(id)) ? 1.0 : 0.0);
}
VS_FN(audio_sound_pitch) {
    int id = a[0].ival();
    if (id >= kInstBase) audio::setPitch(id - kInstBase, (float)a[1].num());
    return Value();
}
VS_FN(audio_sound_length) {
    std::string path; bool ogg; int id = a[0].ival();
    if (!soundPath(g, id, path, ogg)) return Value(0.0);
    double t0 = Game::profNow();
    float len = audio::lengthSeconds(path, ogg);
    double ms = (Game::profNow() - t0) / 1000.0; g.audioMs += ms; g.audioCalls++;
    if (ms > 20 || g.perfVerbose) logf("[audio] length %.1f ms %s\n", ms, path.c_str());
    return Value((double)len);
}
void audioResetForRestart() { audio::stopAll(); gMusicVoice = 0; gMusicGain = 1; }
static size_t gEmLibre = 0;   // todo lo anterior esta ocupado: la busqueda del primer hueco empieza aqui (mismo numero que antes, sin recorrer cientos de emisores)
VS_FN(audio_emitter_create) { size_t k = std::min(gEmLibre, gEm.size()); while (k < gEm.size() && gEm[k].vivo) k++; if (k == gEm.size()) gEm.emplace_back(); gEm[k] = Emisor(); gEm[k].vivo = true; gEmLibre = k + 1; return Value((double)k); }
VS_FN(audio_emitter_free) { if (Emisor* e = emi(a[0])) { e->vivo = false; gEmLibre = std::min(gEmLibre, (size_t)a[0].ival()); } return Value(); }
VS_FN(audio_emitter_exists) { return Value(emi(a[0]) ? 1.0 : 0.0); }
VS_FN(audio_emitter_falloff) { if (Emisor* e = emi(a[0])) { e->ref = (float)a[1].num(); e->max = (float)a[2].num(); e->fac = (float)a[3].num(); } return Value(); }
VS_FN(audio_emitter_velocity) { return Value(); }
VS_FN(audio_falloff_set_model) { return Value(); }
VS_FN(audio_pause_all) { audio::pauseAll(true); return Value(); }
VS_FN(audio_resume_all) { audio::pauseAll(false); return Value(); }
VS_FN(audio_emitter_gain) { if (Emisor* e = emi(a[0])) e->gain = (float)a[1].num(); return Value(); }
VS_FN(audio_emitter_position) { if (Emisor* e = emi(a[0])) { e->x = (float)a[1].num(); e->y = (float)a[2].num(); } return Value(); }
VS_FN(audio_listener_position) { gOyeX = (float)a[0].num(); gOyeY = (float)a[1].num(); return Value(); }

} // namespace vs
