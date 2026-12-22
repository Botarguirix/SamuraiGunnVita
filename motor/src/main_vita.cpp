// Plataforma PS Vita: vitaGL, SceCtrl (como mando XInput para el juego), SceAudioOut, datos en ux0:data/samuraigunn.
//
//   ux0:data/samuraigunn/vsdata/   game.vsd + tex/ + snd/   (generado en PC con tools/build_vsdata.py)
//   ux0:data/samuraigunn/game/     data_1/ data_2/ data_5/ music_*.ogg  (copiados de tu carpeta de Steam)
//   ux0:data/samuraigunn/save/     partidas (.ini) y vsrunner.log
//
// Controles (mando del juego): Cruz=face1 Circulo=face2 Cuadrado=face3 Triangulo=face4, L/R fisicos = L2/R2
// (gatillos), panel trasero izquierda/derecha = L1/R1 (hombros), Select/Start, cruceta y stick izquierdo.
#include "interp.h"
#include "red.h"
#include <psp2/sysmodule.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/netcheck_dialog.h>
#include <psp2/pspnet_adhoc.h>
#include <psp2/pspnet_adhocctl.h>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/dirent.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/message_dialog.h>
#include <psp2/power.h>
#include <psp2/pvf.h>
#include <vitaGL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <malloc.h>
#include <cstring>
#include <functional>
#include "sysmutex.h"
#include <pthread.h>
#include "convert.h"
#include "runtime.h"
namespace vs { void guionMando(Game& g, const std::string& dir); extern bool gGuionBoton[16]; }   // fn_gms1.cpp
#include "bgio.h"
#include "gfx.h"
#include "debugtour.h"
#include "audio.h"
#include "yyc.h"

// 120 MB: con el codigo nativo (AOT, ~36 MB de ejecutable) 150 MB dejaban el proceso sin memoria antes de main
// Momodora: + 32 MiB de memoria del invitado (logica YYC traducida) + lectura del ejecutable de Mac (22 MB, temporal)
int _newlib_heap_size_user = 130 * 1024 * 1024;   // 170 MB: la Vita no arrancaba el proceso (caida antes de main)   // pico medido 88 MB (recorrido de Vladyn); lo demas va a vitaGL (texturas)
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024; // scripts GML anidados (script_execute en cascada)

namespace vs { extern int gWinW, gWinH; extern std::vector<std::string> gLangDirs; extern double (*gVsdClock)(); extern double gVsdReadMs, gVsdParseMs; extern std::string gFontCachePath; }
namespace vs { void geomTouchObj(int obj); extern uint64_t gGeomEpoch; }
using namespace vs;

// Momodora (ruta mixta): datos preparados en el PC (vsdata), musica en game/music, ejecutable de Mac para la logica
static constexpr const char* kRoot = "ux0:data/samuraigunn";
static volatile bool gAudioRun = false;

static int audioThread(SceSize, void*) {
    const int grain = 1024;
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, grain, audio::kRate, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) return 0;
    int vol[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB};
    sceAudioOutSetVolume(port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol);
    static int16_t buf[2][grain * 2];
    int which = 0;
    while (gAudioRun) { audio::mix(buf[which], grain); sceAudioOutOutput(port, buf[which]); which ^= 1; }
    sceAudioOutOutput(port, nullptr);
    sceAudioOutReleasePort(port);
    return 0;
}

static void showError(const std::string& msg) {
    SceMsgDialogUserMessageParam user{};
    user.buttonType = SCE_MSG_DIALOG_BUTTON_TYPE_OK;
    user.msg = (const SceChar8*)msg.c_str();
    SceMsgDialogParam param; sceMsgDialogParamInit(&param);
    param.mode = SCE_MSG_DIALOG_MODE_USER_MSG; param.userMsgParam = &user;
    if (sceMsgDialogInit(&param) < 0) return;
    while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) {
        glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE);
    }
    sceMsgDialogTerm();
}

// Primer arranque: convierte los archivos originales de Steam (data.win, imagenes) a los datos del runner.
// Corre en un hilo; el principal mantiene viva la barra de progreso nativa del sistema.
struct ConvJob {
    vs::SysMutex mx; std::string what = "Iniciando..."; float frac = 0; bool done = false, ok = false;
    std::string err;
    std::function<bool(const vs::ConvertProgress&, std::string&)> work;
};
static void* convThread(void* p) {
    ConvJob* j = (ConvJob*)p;
    std::string err;
    bool ok = j->work([j](const char* w, float f) { vs::SysLock lk(j->mx); j->what = w; j->frac = f; }, err);
    vs::SysLock lk(j->mx);
    j->ok = ok; j->err = err; j->done = true;
    return nullptr;
}

// trabajo largo en un hilo con la barra de progreso nativa del sistema (conversion, recompresion de texturas)
static bool runJob(const char* kTitle, std::function<bool(const vs::ConvertProgress&, std::string&)> work, std::string& err) {
    static ConvJob job;
    { vs::SysLock lk(job.mx); job.what = "Iniciando..."; job.frac = 0; job.done = job.ok = false; job.err.clear(); }
    job.work = std::move(work);
    SceMsgDialogProgressBarParam pb{};
    pb.barType = SCE_MSG_DIALOG_PROGRESSBAR_TYPE_PERCENTAGE;
    pb.msg = (const SceChar8*)kTitle;
    SceMsgDialogParam param; sceMsgDialogParamInit(&param);
    param.mode = SCE_MSG_DIALOG_MODE_PROGRESS_BAR; param.progBarParam = &pb;
    bool dlg = sceMsgDialogInit(&param) >= 0;

    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1024 * 1024);
    pthread_t th;
    if (pthread_create(&th, &at, convThread, &job) != 0) { if (dlg) sceMsgDialogTerm(); err = "no se pudo crear el hilo de conversion"; return false; }
    std::string lastWhat; int lastPct = -1;
    for (;;) {
        std::string what; float frac; bool done;
        { vs::SysLock lk(job.mx); what = job.what; frac = job.frac; done = job.done; }
        if (done) break;
        int pct = (int)(frac * 100.f);
        if (dlg) {
            if (pct != lastPct) { sceMsgDialogProgressBarSetValue(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, pct); lastPct = pct; }
            if (what != lastWhat) {
                std::string m = std::string(kTitle) + "\n\n" + what;
                sceMsgDialogProgressBarSetMsg(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, (const SceChar8*)m.c_str());
                lastWhat = what;
            }
        }
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF);
        glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE);
    }
    pthread_join(th, nullptr);
    if (dlg) {
        sceMsgDialogClose();
        for (int espera = 0; espera < 180 && sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING; espera++) {   // tope: Vita3K no siempre lo cierra
            glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); }
        sceMsgDialogTerm();
    }
    err = job.err;
    return job.ok;
}

static bool runConversion(const std::string& root, const std::string& gameDir, std::string& err) {
    return runJob("Preparando los datos del juego a partir de tus archivos de Steam.\nSolo se hace la primera vez; puede tardar unos minutos.\nNo cierres la aplicacion.",
                  [root, gameDir](const vs::ConvertProgress& p, std::string& e) { return vs::convertGame(gameDir + "/data.win", gameDir, root, p, e); }, err);
}

namespace vs { extern bool gProfPhaseOnly; extern bool gProfLight; }
// Relojes del juego. Al volver del reposo el sistema los deja en los de por defecto (CPU 333 MHz): el bucle principal
// los comprueba una vez por segundo y los vuelve a poner (F5, suspender/reanudar).
static int gArmMHz = 0;
static void aplicarRelojes() {
    if (scePowerGetArmClockFrequency() < 444) scePowerSetArmClockFrequency(444);   // maximo oficial; mas, solo si el usuario lo pone con PSVshell
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    gArmMHz = scePowerGetArmClockFrequency();   // lo que de verdad queda (sin PSVshell, 444 aunque 500 no falle)
}
// Copia de las partidas al arrancar (F5): save/respaldo/1 es la mas reciente, hasta 3. Solo slot*.sav y *.ini del juego, y
// solo si algo cambio respecto a la ultima copia (arrancar varias veces sin jugar no tira las copias buenas).
static bool leerArchivo(const std::string& p, std::string& out) {
    FILE* f = std::fopen(p.c_str(), "rb"); if (!f) return false;
    char b[8192]; size_t n; out.clear(); while ((n = std::fread(b, 1, sizeof b, f)) > 0) out.append(b, n); std::fclose(f); return true;
}
static std::string gRespaldoMsg;   // se anota cuando el registro ya esta abierto
static void respaldarPartidas(const std::string& saveDir) {
    std::vector<std::string> nom;
    SceUID d = sceIoDopen(saveDir.c_str());
    if (d < 0) return;
    SceIoDirent e;
    while (sceIoDread(d, &e) > 0) {
        std::string n = e.d_name; size_t L = n.size();
        if (SCE_S_ISDIR(e.d_stat.st_mode)) continue;
        bool sav = L > 8 && n.compare(0, 4, "slot") == 0 && n.compare(L - 4, 4, ".sav") == 0;
        bool ini = L > 4 && n.compare(L - 4, 4, ".ini") == 0;
        if (sav || ini) nom.push_back(n);
    }
    sceIoDclose(d);
    if (nom.empty()) return;
    std::string R = saveDir + "/respaldo", u = R + "/1";
    bool igual = true;
    for (auto& n : nom) { std::string a, b; if (!leerArchivo(saveDir + "/" + n, a) || !leerArchivo(u + "/" + n, b) || a != b) { igual = false; break; } }
    if (igual) { gRespaldoMsg = "[respaldo] partidas sin cambios desde la ultima copia (" + std::to_string(nom.size()) + " archivos)"; return; }
    sceIoMkdir(R.c_str(), 0777);
    {   // rotar: 3 se borra, 2 -> 3, 1 -> 2
        std::string d3 = R + "/3";
        SceUID dd = sceIoDopen(d3.c_str());
        if (dd >= 0) { SceIoDirent f; std::vector<std::string> v; while (sceIoDread(dd, &f) > 0) v.push_back(f.d_name); sceIoDclose(dd);
                       for (auto& x : v) sceIoRemove((d3 + "/" + x).c_str()); sceIoRmdir(d3.c_str()); }
        sceIoRename((R + "/2").c_str(), d3.c_str());
        sceIoRename(u.c_str(), (R + "/2").c_str());
    }
    sceIoMkdir(u.c_str(), 0777);
    int ok = 0;
    for (auto& n : nom) {
        std::string a; if (!leerArchivo(saveDir + "/" + n, a)) continue;
        if (FILE* f = std::fopen((u + "/" + n).c_str(), "wb")) { if (std::fwrite(a.data(), 1, a.size(), f) == a.size()) ok++; std::fclose(f); }
    }
    gRespaldoMsg = "[respaldo] copia de las partidas en save/respaldo/1: " + std::to_string(ok) + " de " + std::to_string(nom.size()) + " archivos";
}
extern "C" int sceAppMgrGrowMemory(unsigned int size, int killMiniApps); // SceAppMgr (lo habilita el plugin DMR)

// marcas de arranque escritas directamente (sin newlib/bgio): dicen hasta donde llego el programa si se cuelga
// Cada marca lleva los ms desde la primera marca (1.3: medir el tiempo del logo de vitaGL y de cada fase).
static uint64_t gBootT0 = 0;
static void bootMark(const char* s) {
    if (!gBootT0) gBootT0 = sceKernelGetProcessTimeWide();
    char b[96]; int n = std::snprintf(b, sizeof b, "%s %u ms\n", s, (unsigned)((sceKernelGetProcessTimeWide() - gBootT0) / 1000));
    SceUID f = sceIoOpen("ux0:data/samuraigunn/save/boot.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
    if (f >= 0) { sceIoWrite(f, b, n); sceIoClose(f); }
}

// ---- muestreador de perfiles (save/sampler): un hilo en otro nucleo mira ~2000 veces por segundo que script
// (Game::curCode) y que funcion integrada (gSampFn) esta ejecutando el hilo principal y en que fase del frame.
// No cronometra nada en el hilo principal: los porcentajes son fieles al coste real en la Vita.
namespace vs { extern volatile int gSampFn; }
static volatile int gSampPhase = 0;            // 0 esperando (vsync/entrada), 1 logica, 2 dibujo
static vs::Game* gSampGame = nullptr;
static volatile bool gSampOn = false;
static std::vector<uint32_t> gSampCode, gSampFnH;   // tamano fijo antes de arrancar el hilo
static uint32_t gSampPh[3] = {0, 0, 0}, gSampGml[3] = {0, 0, 0};
static int samplerThread(SceSize, void*) {
    for (;;) {
        sceKernelDelayThread(500);
        if (!gSampOn) continue;
        int ph = gSampPhase; if (ph < 0 || ph > 2) ph = 0;
        gSampPh[ph]++;
        if (ph == 0) continue;
        int c = gSampGame->curCode, f = vs::gSampFn;
        if (c >= 0 && c < (int)gSampCode.size()) gSampCode[c]++;
        if (f >= 0 && f < (int)gSampFnH.size()) gSampFnH[f]++; else gSampGml[ph]++;
    }
    return 0;
}
static void samplerDump(vs::Game& g) {
    uint32_t tot = gSampPh[0] + gSampPh[1] + gSampPh[2];
    if (!tot) return;
    vs::logf("[muestreo] %u muestras (sala %s, %d instancias): espera %.1f%%, logica %.1f%%, dibujo %.1f%% | codigo GML propio %.1f%%\n",
             tot, g.d.rooms[g.room].name.c_str(), (int)g.insts.size(), 100.0 * gSampPh[0] / tot, 100.0 * gSampPh[1] / tot,
             100.0 * gSampPh[2] / tot, 100.0 * (gSampGml[1] + gSampGml[2]) / tot);
    std::vector<std::pair<uint32_t, int>> v;
    for (size_t k = 0; k < gSampCode.size(); k++) if (gSampCode[k]) v.push_back({gSampCode[k], (int)k});
    std::sort(v.rbegin(), v.rend());
    for (size_t k = 0; k < v.size() && k < 30; k++)
        vs::logf("[muestreo] script %5.1f%%  %s\n", 100.0 * v[k].first / tot, g.d.codes[v[k].second].name.c_str());
    v.clear();
    for (size_t k = 0; k < gSampFnH.size(); k++) if (gSampFnH[k]) v.push_back({gSampFnH[k], (int)k});
    std::sort(v.rbegin(), v.rend());
    for (size_t k = 0; k < v.size() && k < 20; k++)
        vs::logf("[muestreo] funcion %5.1f%%  %s\n", 100.0 * v[k].first / tot, g.d.functions[v[k].second].c_str());
    std::fill(gSampCode.begin(), gSampCode.end(), 0); std::fill(gSampFnH.begin(), gSampFnH.end(), 0);
    for (int k = 0; k < 3; k++) { gSampPh[k] = 0; gSampGml[k] = 0; }
}

static bool gDrawSkip = true;
namespace vs { extern bool gMomoDraw; void momoPreloadShaders(Game& g); }
long gDiscardFrames = 0;   // frames sin dibujar (se informan en [perf])

// Fuente alternativa del menu de MODS: la fuente latina del sistema de la Vita (scePvf), en negrita. Se lee de la
// propia consola: el VPK no lleva ningun archivo de fuente.
namespace vs {
extern bool (*gFontOpen)(float px, float& ascent, float& lineH);
extern bool (*gFontGlyph)(uint32_t cp, std::vector<uint8_t>& alpha, int& w, int& h, int& xoff, int& yoff, float& adv);
}
static ScePvfLibId gPvfLib = nullptr; static ScePvfFontId gPvfFont = nullptr;
static ScePvfPointer pvfAlloc(ScePvfPointer, ScePvfU32 n) { return std::malloc(n); }
static ScePvfPointer pvfRealloc(ScePvfPointer, ScePvfPointer p, ScePvfU32 n) { return std::realloc(p, n); }
static void pvfFree(ScePvfPointer, ScePvfPointer p) { std::free(p); }
namespace vs { extern int gAltStyle; }
static bool vitaFontOpen(float px, float& ascent, float& lineH) {
    if (gPvfFont) { scePvfClose(gPvfFont); gPvfFont = nullptr; }   // cambio de estilo en MODS (9.9)
    if (gPvfLib) { scePvfDoneLib(gPvfLib); gPvfLib = nullptr; }
    ScePvfInitRec init{}; init.maxNumFonts = 4; init.allocFunc = pvfAlloc; init.reallocFunc = pvfRealloc; init.freeFunc = pvfFree;
    ScePvfError err = 0;
    gPvfLib = scePvfNewLib(&init, &err);
    if (!gPvfLib) { vs::logf("[fuente] scePvfNewLib fallo 0x%08X\n", (unsigned)err); return false; }
    scePvfSetResolution(gPvfLib, 72.f, 72.f);   // 72 ppp: un punto = un pixel
    // 9.9: 1 negrita, 2 normal, 3 estrecha, 4 con remates (si la consola no la tiene, scePvf da la mas parecida)
    ScePvfFontStyleInfo st{}; st.languageCode = SCE_PVF_LANGUAGE_LATIN;
    switch (vs::gAltStyle) {
        case 2: st.familyCode = SCE_PVF_FAMILY_SANSERIF; st.style = SCE_PVF_STYLE_REGULAR; break;
        case 3: st.familyCode = SCE_PVF_FAMILY_SANSERIF; st.style = SCE_PVF_STYLE_NARROW; break;
        case 4: st.familyCode = SCE_PVF_FAMILY_SERIF; st.style = SCE_PVF_STYLE_REGULAR; break;
        default: st.familyCode = SCE_PVF_FAMILY_SANSERIF; st.style = SCE_PVF_STYLE_BOLD; break;
    }
    ScePvfFontIndex idx = scePvfFindOptimumFont(gPvfLib, &st, &err);
    if (idx >= 0) gPvfFont = scePvfOpen(gPvfLib, idx, SCE_PVF_FILEBASEDSTREAM, &err);
    if (!gPvfFont) gPvfFont = scePvfOpenDefaultLatinFontOnSharedMemory(gPvfLib, &err);
    if (!gPvfFont) { vs::logf("[fuente] no se pudo abrir la fuente del sistema 0x%08X\n", (unsigned)err); return false; }
    scePvfSetCharSize(gPvfFont, px, px);
    // En la Vita, scePvfGetFontInfo y los campos bitmap* de ScePvfCharInfo salen vacios o invalidos; las metricas del
    // glifo (glyphMetrics, en 1/64 de pixel) si son correctas. Ascenso con la 'H' y descenso con la 'g'.
    auto bearingY = [](uint16_t c, float& top, float& height) {
        ScePvfCharInfo ci{};
        if (scePvfGetCharInfo(gPvfFont, c, &ci) < 0) return false;
        top = ci.glyphMetrics.horizontalBearingY64 / 64.f; height = ci.glyphMetrics.height64 / 64.f;
        return std::isfinite(top) && std::isfinite(height) && height > 0;
    };
    float hTop = 0, hH = 0, gTop = 0, gH = 0;
    float asc = bearingY('H', hTop, hH) ? hTop * 1.15f : px * 0.8f;
    float desc = bearingY('g', gTop, gH) ? std::max(0.f, gH - gTop) : px * 0.2f;
    ascent = asc; lineH = asc + desc;
    if (!std::isfinite(lineH) || lineH <= 0) { ascent = px * 0.8f; lineH = px; }
    vs::logf("[fuente] sistema (estilo %d): indice %d, ascenso %.1f, descenso %.1f\n", vs::gAltStyle, (int)idx, (double)asc, (double)desc);
    return true;
}
static bool vitaFontGlyph(uint32_t cp, std::vector<uint8_t>& alpha, int& w, int& h, int& xoff, int& yoff, float& adv) {
    if (!gPvfFont || cp > 0xFFFF) return false;
    if (cp != 32 && !scePvfIsElement(gPvfFont, (ScePvfCharCode)cp)) return false;
    ScePvfCharInfo ci{};
    if (scePvfGetCharInfo(gPvfFont, (ScePvfCharCode)cp, &ci) < 0) return false;
    const ScePvfIGlyphMetricsInfo& m = ci.glyphMetrics;
    adv = m.horizontalAdvance64 / 64.f;
    // caja del glifo a partir de las metricas, con 1 pixel de margen por cada lado
    int left = (int)std::floor(m.horizontalBearingX64 / 64.f) - 1, top = (int)std::ceil(m.horizontalBearingY64 / 64.f) + 1;
    w = (int)std::ceil(m.width64 / 64.f) + 3; h = (int)std::ceil(m.height64 / 64.f) + 3;
    if (cp == 32 || m.width64 == 0 || m.height64 == 0) { w = h = 0; }
    if (w > 256 || h > 256) return false;
    xoff = left; yoff = -top;
    alpha.assign((size_t)std::max(0, w) * std::max(0, h), 0);
    int ink = 0;
    if (w > 0 && h > 0) {
        ScePvfUserImageBufferRec ib{}; ib.pixelFormat = SCE_PVF_USERIMAGE_DIRECT8;
        ib.xPos64 = -left * 64; ib.yPos64 = top * 64;   // origen (linea base) dentro del bitmap
        ib.rect.width = (ScePvfU16)w; ib.rect.height = (ScePvfU16)h; ib.bytesPerLine = (ScePvfU16)w; ib.buffer = alpha.data();
        if (scePvfGetCharGlyphImage(gPvfFont, (ScePvfCharCode)cp, &ib) < 0) return false;
        for (uint8_t v : alpha) ink += v > 0;
    }
    if (cp == 'A') vs::logf("[fuente] 'A': %dx%d izq %d arriba %d avance %.1f, %d pixeles con tinta\n", w, h, left, top, (double)adv, ink);
    return true;
}

namespace vs { void mandosAzar(Game& g, int n, int desde); void mandosConfigura(Game& g); void preparaSonidos(Game& g); }
// Vigilante del arranque: si Game::init no acaba, anota cada 15 s en boot.txt que codigo y que funcion se estan ejecutando
namespace gfx { extern volatile int gPasoGfx; extern int gFbosCreated; }
static vs::Game* gVigGame = nullptr; static volatile bool gVigFin = false;
static int vigilante(SceSize, void*) {
    for (int k = 0; k < 8; k++) {
        for (int t = 0; t < 150; t++) { sceKernelDelayThread(100000); if (gVigFin) return 0; }
        const auto& d = gVigGame->d; const int c = gVigGame->curCode, f = vs::gSampFn; char b[90];
        std::snprintf(b, sizeof b, "[lento] %.32s / %.20s (gfx %d, fbo %d)", c >= 0 && c < (int)d.codes.size() ? d.codes[c].name.c_str() : "-", f >= 0 && f < (int)d.functions.size() ? d.functions[f].c_str() : "-", gfx::gPasoGfx, gfx::gFbosCreated);
        bootMark(b);
    }
    return 0;
}

// ---- Partida en red. Al abrir la aplicacion: L pulsado = ad hoc, R pulsado = Wi-Fi. Pruebas: save/red.txt con
// "adhoc|wifi PUERTO JUGADORES [ip:puerto...]". Cada llamada del sistema queda en boot.txt con su codigo.
static int gWifiAntes = -1;   // estado del Wi-Fi antes del ad hoc
static bool gRedAdhoc = false, gRedPrueba = false, gRedReinicia = false;   // ad hoc encendido; lanzado con save/red.txt
static void redMarca(const char* q, int r) { char b[96]; std::snprintf(b, sizeof b, "red %s 0x%08X", q, (unsigned)r); bootMark(b); }
static bool redSistema(bool adhoc, std::string& err) {
    static char mem[256 * 1024];
    redMarca("modulo net", sceSysmoduleLoadModule(SCE_SYSMODULE_NET));
    SceNetInitParam ip{mem, (int)sizeof mem, 0}; redMarca("sceNetInit", sceNetInit(&ip)); redMarca("sceNetCtlInit", sceNetCtlInit());
    int est = -1;
    if (!adhoc) { int r = sceNetCtlInetGetState(&est); redMarca("wifi", r < 0 ? r : est); if (r < 0 || est != SCE_NETCTL_STATE_CONNECTED) { err = "La consola no esta conectada al Wi-Fi."; return false; } return true; }
    redMarca("modulo adhoc", sceSysmoduleLoadModule(SCE_SYSMODULE_PSPNET_ADHOC)); redMarca("sceNetAdhocInit", sceNetAdhocInit());
    SceNetAdhocctlAdhocId id{}; id.type = SCE_NET_ADHOCCTL_ADHOCTYPE_PRODUCT_ID; std::memcpy(id.data, "SGNN00001", 9); redMarca("sceNetAdhocctlInit", sceNetAdhocctlInit(&id));
    SceNetCheckDialogParam p; sceNetCheckDialogParamInit(&p); p.mode = SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN; p.timeoutUs = 0;   // el sistema enciende el ad hoc y pide permiso si hace falta
    if (sceNetCtlInetGetState(&est) >= 0) gWifiAntes = est; redMarca("wifi antes", gWifiAntes);
    gRedAdhoc = true;
    int r = sceNetCheckDialogInit(&p); redMarca("dialogo", r); if (r < 0) { err = "El sistema no abre la conexion ad hoc."; return false; }
    for (int k = 0; k < 60 * 60 && sceNetCheckDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING; k++) { glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); }
    SceNetCheckDialogResult res{}; r = sceNetCheckDialogGetResult(&res); redMarca("dialogo resultado", r < 0 ? r : res.result); sceNetCheckDialogTerm();
    if (r < 0 || res.result != 0) { err = "No se ha podido activar el modo ad hoc."; return false; }
    r = sceNetCtlAdhocGetState(&est); redMarca("adhoc estado", r < 0 ? r : est); SceNetInAddr a{}; redMarca("adhoc direccion", sceNetCtlAdhocGetInAddr(&a));
    return true;
}
// Deja el ad hoc y ESPERA a que la consola recupere el Wi-Fi que tenia; si no vuelve, lo dice. En las pruebas a distancia
// (save/red.txt) nadie puede tocar la pantalla: con save/reinicia, la consola se reinicia para que el sistema lo conecte.
static void redApaga() {
    if (!gRedAdhoc) return;
    gRedAdhoc = false; redMarca("adhoc desconectar", sceNetCtlAdhocDisconnect()); redMarca("adhocctl fin", sceNetAdhocctlTerm()); redMarca("adhoc fin", sceNetAdhocTerm());
    if (gWifiAntes != SCE_NETCTL_STATE_CONNECTED) return;   // no habia Wi-Fi antes: nada que recuperar
    SceMsgDialogProgressBarParam pb{}; pb.barType = SCE_MSG_DIALOG_PROGRESSBAR_TYPE_PERCENTAGE; pb.msg = (const SceChar8*)"Volviendo al Wi-Fi...";
    SceMsgDialogParam param; sceMsgDialogParamInit(&param); param.mode = SCE_MSG_DIALOG_MODE_PROGRESS_BAR; param.progBarParam = &pb;
    const bool dlg = sceMsgDialogInit(&param) >= 0; const uint64_t t0 = sceKernelGetProcessTimeWide(); int est = -1, an = -2; bool ok = false;
    for (int seguidos = 0; !ok && sceKernelGetProcessTimeWide() - t0 < 30000000ull;) {   // conectado y con direccion durante 1 s seguido
        SceNetCtlInfo in{}; est = -1; sceNetCtlCheckCallback(); int r = sceNetCtlInetGetState(&est);
        if (est != an) { an = est; redMarca("wifi estado", r < 0 ? r : est); }
        seguidos = r >= 0 && est == SCE_NETCTL_STATE_CONNECTED && sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_IP_ADDRESS, &in) >= 0 && in.ip_address[0] ? seguidos + 1 : 0; ok = seguidos >= 60;
        if (dlg) sceMsgDialogProgressBarSetValue(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, (int)((sceKernelGetProcessTimeWide() - t0) / 300000));
        glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE);
    }
    if (dlg) { sceMsgDialogClose(); for (int k = 0; k < 180 && sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING; k++) { glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); } sceMsgDialogTerm(); }
    redMarca(ok ? "wifi recuperado" : "wifi NO vuelve", (int)((sceKernelGetProcessTimeWide() - t0) / 1000));
    if (ok) return;
    if (gRedReinicia) { bootMark("reinicio por wifi"); bgio::flush(); scePowerRequestColdReset(); sceKernelDelayThread(10000000); }
    if (!gRedPrueba) showError("El Wi-Fi no ha vuelto solo.\n\nAbre Ajustes > Red y activa el Wi-Fi, o reinicia la consola.");
}
static bool redSala(std::string& err) {   // barra del sistema con los jugadores encontrados; empieza sola
    SceMsgDialogProgressBarParam pb{}; pb.barType = SCE_MSG_DIALOG_PROGRESSBAR_TYPE_PERCENTAGE; pb.msg = (const SceChar8*)"Buscando jugadores...";
    SceMsgDialogParam param; sceMsgDialogParamInit(&param); param.mode = SCE_MSG_DIALOG_MODE_PROGRESS_BAR; param.progBarParam = &pb;
    const bool dlg = sceMsgDialogInit(&param) >= 0; std::string t, an; float pr = 0; bool ok = false; int pct = -1;
    for (const uint64_t t0 = sceKernelGetProcessTimeWide(); !(ok = red::sala(t, pr)) && sceKernelGetProcessTimeWide() - t0 < 90000000ull;) {
        if (!red::gDetalle.empty()) { bootMark(red::gDetalle.c_str()); red::gDetalle.clear(); }
        if (dlg && t != an) { an = t; const std::string m = "Partida en red\n\n" + t; sceMsgDialogProgressBarSetMsg(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, (const SceChar8*)m.c_str()); bootMark(t.substr(0, 26).c_str()); }
        if (dlg && (int)(pr * 100) != pct) { pct = (int)(pr * 100); sceMsgDialogProgressBarSetValue(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, pct); }
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND); glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE);
    }
    if (dlg) { sceMsgDialogClose(); for (int k = 0; k < 180 && sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING; k++) { glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); } sceMsgDialogTerm(); }
    if (!ok) err = "No se ha encontrado a nadie en 90 segundos."; return ok;
}
static uint32_t gRedBotones = 0;   // L y R vistos durante el arranque
static void redMira() { SceCtrlData p{}; sceCtrlPeekBufferPositive(0, &p, 1); gRedBotones |= p.buttons; if (sceCtrlPeekBufferPositiveExt2(0, &p, 1) >= 0) gRedBotones |= p.buttons; }
// devuelve la carpeta de partidas: en red, una aparte y vacia (opciones y estadisticas iguales en todas; las tuyas no se tocan)
static std::string redPrepara(const std::string& dataDir, const std::string& saveDir, Game& game) {
    red::Opciones o; bool si = false; redMira();
    if (gRedBotones & (SCE_CTRL_LTRIGGER | SCE_CTRL_L1)) si = o.adhoc = true; else if (gRedBotones & (SCE_CTRL_RTRIGGER | SCE_CTRL_R1)) si = true;
    if (FILE* f = std::fopen((saveDir + "/red.txt").c_str(), "r")) {
        char m[16] = "", x[40]; int n = 0; if (std::fscanf(f, "%15s", m) == 1) { si = gRedPrueba = true; o.adhoc = !std::strcmp(m, "adhoc"); if (std::fscanf(f, "%d %d", &o.puerto, &n) == 2 && n >= 2 && n <= 4) o.minimo = o.maximo = n; while (std::fscanf(f, "%39s", x) == 1) o.fijos.push_back(x); }
        std::fclose(f); bootMark("red.txt leido"); gRedReinicia = gRedPrueba && vs::testFileExists(saveDir, "reinicia");
    }
    if (!si) return saveDir;
    uint32_t h = 2166136261u; if (FILE* f = std::fopen((dataDir + "/game.vsd").c_str(), "rb")) { static uint8_t b[65536]; size_t n; while ((n = std::fread(b, 1, sizeof b, f)) > 0) for (size_t k = 0; k < n; k++) h = (h ^ b[k]) * 16777619u; std::fclose(f); }
    std::string err; bool ok = redSistema(o.adhoc, err) && red::abre(o, h, err) && redSala(err);
    if (!ok) { bootMark("red: no"); redApaga(); if (gRedPrueba) { bootMark(err.c_str()); bgio::flush(); sceKernelExitProcess(0); } showError(err + "\n\nEl juego sigue en modo local."); return saveDir; }
    const std::string d = saveDir + "/red"; sceIoMkdir(d.c_str(), 0777); for (const char* n : {"SGsettings.dat", "stats.dat"}) sceIoRemove((d + "/" + n).c_str());
    if (FILE* f = std::fopen((saveDir + "/vuelco.txt").c_str(), "r")) { char v[16] = ""; if (std::fscanf(f, "%15s", v) == 1) setenv("VS_VUELCO", v, 1); std::fclose(f); }
    red::prepara(game); redMarca("jugador", red::puesto() + 1); char s[16]; std::snprintf(s, sizeof s, "%d", 100 + red::puesto()); setenv("VS_PADSEMILLA", s, 1);
    return d;
}

int main(int, char**) {
    sceIoMkdir("ux0:data/samuraigunn", 0777); sceIoMkdir("ux0:data/samuraigunn/save", 0777);
    // La Vita arranca con FPSCR = FZ + DN: la logica traducida necesita IEEE completo (denormales y NaN como en x86)
    { uint32_t f; __asm__ volatile("vmrs %0, fpscr" : "=r"(f)); f &= ~((1u << 24) | (1u << 25)); __asm__ volatile("vmsr fpscr, %0" :: "r"(f)); }
    { SceUID f = sceIoOpen("ux0:data/samuraigunn/save/boot.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777); if (f >= 0) sceIoClose(f); }
    bootMark("main");
    // Relojes: 444 MHz CPU / 222 MHz GPU (maximo oficial)
    aplicarRelojes();
    // DMR: ampliar el presupuesto de memoria MAIN (hasta 381 MiB) ANTES de iniciar vitaGL, que toma la RAM libre
    // para texturas. Sin el plugin la llamada falla y se sigue con la memoria normal.
    int grownMB = 0;
    for (int mb = 128; mb >= 16; mb /= 2) if (sceAppMgrGrowMemory((unsigned)mb << 20, 1) >= 0) { grownMB = mb; break; }
    // hilo principal (logica GML + dibujo) fijo en el nucleo 0
    sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0);
    bootMark(grownMB ? "dmr ok" : "dmr no");
    // 03-12: escenas por frame de los render targets de superficies (vitaGL: 1 por defecto). Momodora vuelve a dibujar en
    // application_surface despues de copiarla al reflejo de oWater (Post Draw de oMain): con 1, la segunda escena del mismo
    // frame esperaba a la GPU (~10 ms; 18-20 % de frames perdidos en rmCity01/02, rmCity10B, rmGarden02). Prueba:
    // save/escenasfbo con un numero (1..8) lo cambia.
    int fboScenes = 4;
    if (FILE* ef = std::fopen((std::string(kRoot) + "/save/escenasfbo").c_str(), "r")) { int v = 0; if (std::fscanf(ef, "%d", &v) == 1 && v >= 1 && v <= 8) fboScenes = v; std::fclose(ef); }
    vglSetupRenderTargetScenesNum(1, (uint8_t)fboScenes);
    vglInitExtended(0, 960, 544, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    bootMark("vgl ok");
    if (FILE* pf = std::fopen((std::string(kRoot) + "/save/pruebagl").c_str(), "r")) {   // diagnostico: en que llamada se para vitaGL
        std::fclose(pf);
        for (int k = 0; k < 3; k++) { glClearColor(0, 0, 0.3f, 1); bootMark("gl clear"); glClear(GL_COLOR_BUFFER_BIT); bootMark("gl finish"); glFinish(); bootMark("gl swap"); vglSwapBuffers(GL_FALSE); bootMark("gl frame"); }
    }
    vglWaitVblankStart(GL_TRUE);   // tope fijo de 60 fps (vsync)
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    redMira();
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START); sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);

    std::string root = kRoot, dataDir = root + "/vsdata", gameDir = root + "/game", saveDir = root + "/save";
    { SceIoStat q; if (sceIoGetstat((root + "/vsdata/game.vsd").c_str(), &q) >= 0) { dataDir = root + "/vsdata"; gameDir = root + "/game"; } }   // datos en la tarjeta (asi el VPK puede ir sin ellos) o dentro del VPK personal
    sceIoMkdir(root.c_str(), 0777); sceIoMkdir(saveDir.c_str(), 0777);
    respaldarPartidas(saveDir);
    sceIoMkdir(gameDir.c_str(), 0777);
    {   // primer arranque (o conversion a medias): prepara vsdata a partir del data.win original
        auto hay = [](const std::string& p) { SceIoStat q; return sceIoGetstat(p.c_str(), &q) >= 0; };
        if (!hay(dataDir + "/game.vsd") || !hay(dataDir + "/vdx4.ok") || hay(dataDir + "/convirtiendo")) {
            if (!hay(gameDir + "/data.win")) {
                showError("Faltan los archivos del juego.\n\nCopia data.win y los .ogg de tu carpeta de Steam a\nux0:data/samuraigunn/game/\ny vuelve a abrir la aplicacion.");
                sceKernelExitProcess(0); return 0;
            }
            std::string e2; bootMark("conversion");
            if (!runConversion(root, gameDir, e2)) { showError("No se pudieron preparar los datos: " + e2); sceKernelExitProcess(0); return 0; }
            bootMark("conversion ok");
        }
    }

    static Game game;
    std::string err;
    {
        // game.vsd se carga una sola vez, directamente en el juego (antes se leia aqui en una copia temporal solo para
        // los tamanos de textura y luego Game::init lo volvia a leer: ~8 s de mas en el arranque)
        GameData& tmp = game.d;
        vs::gVsdClock = []() { return sceKernelGetProcessTimeWide() / 1000.0; };
        bootMark("leyendo game.vsd");
        if (!tmp.load(dataDir + "/game.vsd", err)) {
            showError("No se pueden leer los datos preparados.\nBorra ux0:data/samuraigunn/vsdata/ y vuelve a abrir\nla aplicacion para prepararlos otra vez.\n\n(" + err + ")");
            sceKernelExitProcess(0); return 0;
        }
        // texturas DXT (.vdx): ~190 MB todas; el resto de la memoria de vitaGL queda para buffers
        gfx::init(dataDir + "/tex", (size_t)156 * 1024 * 1024);   // 1.11: de 189 MB de paginas, menos recargas al volver a una sala
        for (size_t i = 0; i < tmp.textures.size(); i++) gfx::setPageSize((int)i, tmp.textures[i].w, tmp.textures[i].h);
        gWinW = 960; gWinH = 544;   // el juego elige escala x2 exacta (480x272)
    }
    SceIoStat st;
    vs::gFuentesDirs = {root + "/fuentes", "app0:fuentes"};   // .ttf propias y las 15 libres del VPK (menu MODS > Fuente)
    vs::gLangDirs = {root + "/lang", "app0:lang"};   // traduccion: ux0:data/samuraigunn/lang (para probar) o la del VPK
    { SceIoStat sst; if (sceIoGetstat((saveDir + "/sinatajos").c_str(), &sst) >= 0) vs::gYycSinAtajos = true; }   // atajos nativos desactivados (comparar)
    if (vs::testFileExists(saveDir, "sincachefog")) setenv("VS_SINCACHEFOG", "1", 1);   // comparar: barreras de jefe sin repetir los quads grabados
    game.in.gpConnected = true;   // antes de crear la primera sala: el juego mira si hay mando solo al arrancar
    { SceCtrlPortInfo pi{}; if (sceCtrlGetControllerPortInfo(&pi) >= 0) for (int p = 0; p < 3; p++) game.in.extra[p].con = pi.port[p + 2] != SCE_CTRL_TYPE_UNPAIRED; }   // AutoConfig cuenta los mandos al iniciar
    gVigGame = &game;
    { SceUID vt = sceKernelCreateThread("vs_vigila", vigilante, 0x10000100, 0x4000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr); if (vt >= 0) sceKernelStartThread(vt, 0, nullptr); }
    int padsN = 0, padsDesde = 0;   // pruebas: save/pads.txt "N FRAME" = N mandos simulados desde ese frame
    if (FILE* pf = std::fopen((saveDir + "/pads.txt").c_str(), "r")) { if (std::fscanf(pf, "%d %d", &padsN, &padsDesde) < 1) padsN = 0; std::fclose(pf); }
    for (int p = 1; p < padsN && p < 4; p++) game.in.extra[p - 1].con = true;   // el juego cuenta los mandos al arrancar
    for (int p = 1; p < padsN && p < 4; p++) game.in.extra[p - 1].con = true;
    const std::string partidas = redPrepara(dataDir, saveDir, game);
    if (!game.init(dataDir, gameDir, partidas, err)) { showError("Error al iniciar: " + err); bgio::flush(); sceKernelExitProcess(0); return 0; }
    if (!gRespaldoMsg.empty()) vs::logf("%s%c", gRespaldoMsg.c_str(), 10);
    logf("[sistema] CPU %d MHz, GPU %d MHz | DMR: %s | 4.o nucleo: %s | memoria vitaGL libre: VRAM %u MB, RAM %u MB, phycont %u MB, total %u MB\n",
         scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency(),
         grownMB ? (std::to_string(grownMB) + " MB extra").c_str() : "no (sin plugin, memoria normal)",
         vs::coreAvailable(SCE_KERNEL_CPU_MASK_SYSTEM) ? "si (CapUnlocker)" : "no",
         (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 20), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 20),
         (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 20), (unsigned)(vglMemFree(VGL_MEM_ALL) >> 20));

    vs::preparaSonidos(game);
    gVigFin = true;
    bootMark("init ok");
    logf("[arranque] game.vsd: lectura %.0f ms, analisis %.0f ms\n", vs::gVsdReadMs, vs::gVsdParseMs);
    if (vs::testFileExists(saveDir, "yycperfil")) {   // Momodora: perfilador de la logica traducida; un numero dentro = umbral de "evento lento" en us
        vs::gYycPerf = true;
        if (FILE* f = std::fopen(vs::testFilePath(saveDir, "yycperfil").c_str(), "r")) { double v = 0; if (std::fscanf(f, "%lf", &v) == 1 && v >= 100) vs::gYycLentoUs = v; std::fclose(f); }
    }
    if (vs::testFileExists(saveDir, "prof")) game.prof = true; // perfilador: crea el archivo save/prof
    if (vs::testFileExists(saveDir, "profphase")) { game.prof = true; vs::gProfPhaseOnly = true; } // fases + scripts con AOT
    if (vs::testFileExists(saveDir, "proffases")) { game.prof = true; vs::gProfPhaseOnly = true; vs::gProfLight = true; } // solo fases
    if (vs::testFileExists(saveDir, "perfverbose")) game.perfVerbose = true; // una linea [perf] por segundo
    { if (vs::testFileExists(saveDir, "profdibujo")) vs::gDrawProf = true; }
    gAudioRun = true;
    // audio en el nucleo 1 (la mezcla no debe competir con la logica del nucleo 0)
    SceUID th = sceKernelCreateThread("vs_audio", audioThread, 0x10000100, 0x10000, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr);
    if (th >= 0) sceKernelStartThread(th, 0, nullptr);

    vs::logf("[gfx] escenas por frame de las superficies: %d%c", fboScenes, 10);
    // Depuracion: save/warp.txt con lineas "SALA FRAMES DESTINO" = room_goto(DESTINO) tras FRAMES frames en SALA
    // (como --warp en PC; sirve para medir entradas a salas con vita-agent sin jugar hasta ellas)
    // Opcional "SALA FRAMES DESTINO X Y": 30 frames despues de llegar a DESTINO pone al jugador en (X, Y) (23-11: subir al tren)
    struct Warp { std::string from; int delay; std::string to; double x = -1, y = -1; int posAt = -1; };
    std::vector<Warp> warps;
    if (FILE* wf = std::fopen((saveDir + "/warp.txt").c_str(), "r")) {
        char line[512];
        while (std::fgets(line, sizeof line, wf)) {
            char a[128], c[128]; int dl; double x, y;
            int n = std::sscanf(line, "%127s %d %127s %lf %lf", a, &dl, c, &x, &y);
            if (n >= 3) { Warp w{a, dl, c}; if (n == 5) { w.x = x; w.y = y; } warps.push_back(w); }
        }
        std::fclose(wf);
        vs::logf("[warp] %d saltos de depuracion cargados de save/warp.txt\n", (int)warps.size());
    }
    int roomEnterFrame = 0, lastRoom = -1;
    vs::gFontOpen = vitaFontOpen; vs::gFontGlyph = vitaFontGlyph;
    vs::gFontCachePath = dataDir + "/fuente_sistema.cache";   // atlas de la fuente del sistema, generado en esta consola
    vs::debugTourInit(game, saveDir);   // save/tour.txt, stress.txt, godmode (pruebas de rendimiento)
    {   // save/nodrawskip: desactiva el dibujo a 30 fps (para medir el coste real de cada frame)
        gDrawSkip = !vs::testFileExists(saveDir, "nodrawskip");
        vs::logf("[sistema] dibujo a 30 fps cuando la logica no llega: %s\n", gDrawSkip ? "activo" : "desactivado (save/nodrawskip)");
    }
    {   // 9.1: si la sesion anterior termino en un fallo, la Vita dejo un volcado nuevo en ux0:data: se anota aqui
        std::string seenPath = saveDir + "/volcados_vistos.txt", seen, list;
        if (FILE* f = std::fopen(seenPath.c_str(), "rb")) { char b[4096]; size_t n; while ((n = std::fread(b, 1, sizeof b, f)) > 0) seen.append(b, n); std::fclose(f); }
        SceUID d = sceIoDopen("ux0:data");
        int nuevos = 0;
        if (d >= 0) {
            SceIoDirent e;
            while (sceIoDread(d, &e) > 0) {
                std::string n = e.d_name;
                // eboot.bin: fallo del programa; GPUCRASH: fallo de la GPU (9.13: la consola se apaga; puede venir de otra app)
                bool gpu = n.find("GPUCRASH") != std::string::npos;
                if (n.compare(0, 9, "psp2core-") != 0 || (n.find("eboot.bin") == std::string::npos && !gpu)) continue;
                list += n + "\n";
                if (seen.find(n) == std::string::npos) {
                    nuevos++;
                    vs::logf("[cuelgue] la Vita guardo un volcado de %s: ux0:data/%s (%04d-%02d-%02d %02d:%02d). Envialo para revisarlo\n",
                             gpu ? "un fallo de la GPU (puede ser de otra app)" : "un fallo del juego",
                             n.c_str(), e.d_stat.st_mtime.year, e.d_stat.st_mtime.month, e.d_stat.st_mtime.day, e.d_stat.st_mtime.hour, e.d_stat.st_mtime.minute);
                }
            }
            sceIoDclose(d);
        }
        if (nuevos || seen.empty()) if (FILE* f = std::fopen(seenPath.c_str(), "wb")) { std::fwrite(list.data(), 1, list.size(), f); std::fclose(f); }
        if (!nuevos) vs::logf("[cuelgue] sin fallos nuevos desde la ultima sesion\n");
    }
    bool discardNext = false;
    uint64_t sampDumpAt = 0;
    {
        SceIoStat sst;
        if (sceIoGetstat((saveDir + "/sampler").c_str(), &sst) >= 0) {
            gSampGame = &game; gSampCode.assign(game.d.codes.size(), 0); gSampFnH.assign(game.d.functions.size(), 0);
            SceUID st = sceKernelCreateThread("vs_sampler", samplerThread, 0x10000100, 0x4000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr);
            if (st >= 0 && sceKernelStartThread(st, 0, nullptr) >= 0) { gSampOn = true; sampDumpAt = sceKernelGetProcessTimeWide() + 10000000; vs::logf("[muestreo] activo (nucleo 2, cada 0,5 ms, informe cada 10 s)\n"); }
        }
    }
    uint64_t prevFrameT = sceKernelGetProcessTimeWide();

    game.in.gpConnected = true;
    uint64_t fpsT = sceKernelGetProcessTimeWide(); int fpsFrames = 0;
    long finEn = 0;   // pruebas: save/fin.txt con un frame = cerrar ahi (en ad hoc no hay Wi-Fi y nadie puede cerrarla desde fuera)
    if (FILE* f = std::fopen((saveDir + "/fin.txt").c_str(), "r")) { if (std::fscanf(f, "%ld", &finEn) != 1) finEn = 0; std::fclose(f); }
    while (!game.endRequested) {
        if (finEn > 0 && game.frame >= finEn) { vs::logf("[prueba] fin en el frame %d (save/fin.txt)%c", (int)game.frame, 10); break; }
        if (!warps.empty()) {
            if (game.room != lastRoom) { lastRoom = game.room; roomEnterFrame = game.frame; }
            for (auto& w : warps)
                if (w.delay >= 0 && game.d.rooms[game.room].name == w.from && game.frame - roomEnterFrame == w.delay) {
                    for (size_t r = 0; r < game.d.rooms.size(); r++) if (game.d.rooms[r].name == w.to) game.pendingRoom = (int)r;
                    w.delay = -1; if (w.x >= 0) w.posAt = 0;
                }
            for (auto& w : warps)
                if (w.posAt >= 0 && game.d.rooms[game.room].name == w.to && game.frame - roomEnterFrame == 30) {
                    for (size_t o = 0; o < game.d.objects.size(); o++) if (game.d.objects[o].name == "obj_player")
                        for (auto* in : game.instancesOf((int)o)) { in->x = w.x; in->y = w.y; vs::geomTouchObj(in->obj); vs::gGeomEpoch++; }
                    vs::logf("[warp] jugador en %.0f, %.0f (%s)\n", w.x, w.y, w.to.c_str());
                    w.posAt = -1;
                }
        }
        SceCtrlData pad{}; sceCtrlPeekBufferPositive(0, &pad, 1);
        uint32_t b = pad.buttons;
        {   // lectura extendida (L1/R1/L3/R3): el agente de pruebas inyecta L y R ahi (24-11: no llegaban por la normal)
            SceCtrlData pad2{};
            if (sceCtrlPeekBufferPositiveExt2(0, &pad2, 1) >= 0) b |= pad2.buttons;
        }
        // L1/R1 cuentan como L/R: el agente de pruebas (vita-agent) envia L y R con esos bits; el L/R fisico de la Vita es
        // LTRIGGER/RTRIGGER. Sin esto, L y R del agente no cambiaban de pestaña en la pausa.
        if (b & SCE_CTRL_L1) b |= SCE_CTRL_LTRIGGER;
        if (b & SCE_CTRL_R1) b |= SCE_CTRL_RTRIGGER;
        {   // pruebas: save/padlog anota cada cambio de botones (bits crudos) en vsrunner.log
            static int padlog = -1; static uint32_t lastRaw = 0;
            if (padlog < 0) padlog = vs::testFileExists(saveDir, "padlog") ? 1 : 0;
            if (padlog && b != lastRaw) { lastRaw = b; vs::logf("[mando] botones 0x%08X (normal 0x%08X)\n", (unsigned)b, (unsigned)pad.buttons); }
        }
        red::restaura(game);
        bool* g = game.in.gpBtn;
        g[0] = b & SCE_CTRL_CROSS; g[1] = b & SCE_CTRL_CIRCLE; g[2] = b & SCE_CTRL_SQUARE; g[3] = b & SCE_CTRL_TRIANGLE;
        g[4] = b & SCE_CTRL_LTRIGGER; g[5] = b & SCE_CTRL_RTRIGGER; g[6] = g[7] = false;   // L y R de la Vita = L1 y R1
        g[7] = b & SCE_CTRL_RTRIGGER;
        g[8] = b & SCE_CTRL_SELECT; /* SELECT abre MODS: la dinamita va en el panel trasero derecho (o donde se ponga en MODS > Controles) */ g[9] = b & SCE_CTRL_START; g[10] = false; g[11] = false;
        g[12] = b & SCE_CTRL_UP; g[13] = b & SCE_CTRL_DOWN; g[14] = b & SCE_CTRL_LEFT; g[15] = b & SCE_CTRL_RIGHT;
        {   // pantalla tactil = raton (hay botones del menu y de las tiendas que solo atienden al raton)
            SceTouchData ft{}; game.in.mb[0] = sceTouchPeek(SCE_TOUCH_PORT_FRONT, &ft, 1) > 0 && ft.reportNum > 0;
            if (game.in.mb[0]) { game.in.mx = ft.report[0].x / 2.f; game.in.my = std::min(543.f, ft.report[0].y / 2.f); }
        }
        auto axis = [](uint8_t v) { float f = (v - 128) / 127.f; return std::fabs(f) < 0.15f ? 0.f : std::max(-1.f, std::min(1.f, f)); };
        game.in.gpAxis[0] = axis(pad.lx); game.in.gpAxis[1] = axis(pad.ly);
        if (!padsN) {   // PS TV (o plugin de mandos): puertos 2 a 4 = jugadores 2 a 4
            static SceCtrlPortInfo pi{}; static int cada = 0; if (cada++ % 30 == 0) sceCtrlGetControllerPortInfo(&pi);
            static int f12 = 0;   // al conectar o quitar un mando: F12 mantenida = "CONTROLS AUTO-CONFIGURED" del propio juego (menu del titulo)
            for (int p = 0; p < 3; p++) if (game.in.extra[p].con != (pi.port[p + 2] != SCE_CTRL_TYPE_UNPAIRED)) f12 = 40;
            if (f12 > 0) game.in.phys[123] = --f12 > 0;
            for (int p = 0; p < 3; p++) {
                auto& e = game.in.extra[p]; SceCtrlData d{}; d.lx = d.ly = d.rx = d.ry = 128;
                e.con = pi.port[p + 2] != SCE_CTRL_TYPE_UNPAIRED;
                if (e.con && sceCtrlPeekBufferPositiveExt2(p + 2, &d, 1) < 0) { d = SceCtrlData{}; d.lx = d.ly = d.rx = d.ry = 128; }
                const uint32_t m[16] = {SCE_CTRL_CROSS, SCE_CTRL_CIRCLE, SCE_CTRL_SQUARE, SCE_CTRL_TRIANGLE, SCE_CTRL_L1, SCE_CTRL_R1, SCE_CTRL_LTRIGGER, SCE_CTRL_RTRIGGER,
                                        SCE_CTRL_SELECT, SCE_CTRL_START, 0, 0, SCE_CTRL_UP, SCE_CTRL_DOWN, SCE_CTRL_LEFT, SCE_CTRL_RIGHT};
                for (int k = 0; k < 16; k++) e.btn[k] = (d.buttons & m[k]) != 0;
                e.ax[0] = axis(d.lx); e.ax[1] = axis(d.ly); e.ax[2] = axis(d.rx); e.ax[3] = axis(d.ry);
            }
        }
        game.in.gpAxis[2] = axis(pad.rx); game.in.gpAxis[3] = axis(pad.ry);

        // Dibujo a 30 fps cuando la logica no llega (regla del proyecto: minimo 30 fps en las salas exigentes): si el
        // frame anterior se paso del presupuesto, este ejecuta logica y eventos Draw pero no dibuja ni espera a la
        // pantalla. Nunca dos seguidos. Asi el juego sigue a 60 pasos por segundo en vez de ir a camara lenta.
        bool discard = gDrawSkip && discardNext;
        gfx::setDiscard(discard);
        uint32_t cb = 0;   // menus: SELECT abre MODS, SELECT + L + R abre TRUCOS
        if (b & SCE_CTRL_UP) cb |= 1; if (b & SCE_CTRL_DOWN) cb |= 2; if (b & SCE_CTRL_LEFT) cb |= 4; if (b & SCE_CTRL_RIGHT) cb |= 8;
        if (b & SCE_CTRL_CROSS) cb |= 16; if (b & SCE_CTRL_CIRCLE) cb |= 32; if (b & SCE_CTRL_SELECT) cb |= 64;
        if (b & SCE_CTRL_LTRIGGER) cb |= 128; if (b & SCE_CTRL_RTRIGGER) cb |= 256;
        if (vs::gGuionBoton[8]) cb |= 64; if (vs::gGuionBoton[12]) cb |= 1; if (vs::gGuionBoton[13]) cb |= 2; if (vs::gGuionBoton[14]) cb |= 4; if (vs::gGuionBoton[15]) cb |= 8; if (vs::gGuionBoton[0]) cb |= 16; if (vs::gGuionBoton[1]) cb |= 32;   // pruebas: el guion tambien maneja el menu MODS
        (void)cb; const bool cheatPause = false;   // el menu MODS heredado tiene trucos de otros juegos: apagado hasta hacer el propio
        // antes: vs::cheatsInput(game, cb);   // menu MODS abierto: el juego se pausa y no recibe el mando
        uint64_t t0 = sceKernelGetProcessTimeWide();
        // 60 imagenes por segundo (interp.cpp): la logica sigue al ritmo del juego (40 pasos/s); entre dos pasos se dibuja una
        // imagen intermedia. save/40fps lo apaga. Si la consola no llega, se dibuja una imagen por paso, como antes.
        static const bool sin60 = vs::testFileExists(saveDir, "40fps"); static uint64_t antes = 0, acum = 0;
        const bool a60 = !sin60 && game.roomSpeed > 0 && game.roomSpeed < 60; bool daPaso = true; double entre = 1;
        if (a60) {
            const uint64_t dur = 1000000 / game.roomSpeed, dt = antes ? std::min<uint64_t>(t0 - antes, 50000) : dur;
            acum += dt; daPaso = acum + 1500 >= dur;   // 1,5 ms de holgura: el vsync no es exacto
            if (daPaso) acum = acum > dur ? std::min<uint64_t>(acum - dur, dur) : 0;
            entre = std::min(1.0, (double)acum / dur);
        } else acum = 0;
        antes = t0;
        if (!cheatPause && daPaso) {
            if (padsN) vs::mandosAzar(game, red::activa() ? 1 : padsN, padsDesde);
            if (!red::activa()) vs::mandosConfigura(game);
            vs::keysApplyPad(game); vs::guionMando(game, saveDir);
            if (red::activa() && !red::intercambia(game)) { showError(red::motivo()); break; }
            game.inputBeginFrame();
            vs::debugTourBeforeStep(game);
            gSampPhase = 1;
            if (a60) vs::interp::antesDePaso(game);
            game.step();
        }
        uint64_t t1 = sceKernelGetProcessTimeWide();
        gfx::setScreen(960, 544, gWinW, gWinH, 0);
        gSampPhase = 2;
        // draw_enable_drawevent(false) (opcion "GFX : Low" del juego: lo alterna un frame si y otro no): en GMS1 ese
        // frame no se dibuja nada ni se refresca la pantalla, se queda la imagen anterior. Antes se dibujaba la sala
        // con los sprites por defecto en lugar de los eventos Draw -> parpadeos y graficos rotos.
        bool noDraw = !game.drawEventsEnabled || game.stepAborted;   // paso cortado por cambio de sala: no se dibuja (GMS1)
        if (!noDraw) { if (a60) vs::interp::dibuja(game, entre, !daPaso); else game.draw(); }
        {   // pruebas: save/captura.txt con "FRAME CADA": imagen del juego en save/capN.bmp (hasta 6), sin depender de la pantalla
            static int desde = -2, cada = 200, hechas = 0;
            if (desde == -2) { desde = -1; if (FILE* f = std::fopen((saveDir + "/captura.txt").c_str(), "r")) { if (std::fscanf(f, "%d %d", &desde, &cada) < 1) desde = -1; std::fclose(f); } }
            if (desde >= 0 && hechas < 6 && !noDraw && !discard && game.frame >= desde + hechas * cada) {
                static uint8_t px[960 * 544 * 4]; glFinish(); glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, px);
                for (int k = 0; k < 960 * 544; k++) std::swap(px[k * 4], px[k * 4 + 2]);
                uint8_t h[54] = {'B', 'M'}; auto w = [&](int o, uint32_t v) { std::memcpy(h + o, &v, 4); }; w(2, 54 + sizeof px); w(10, 54); w(14, 40); w(18, 960); w(22, 544); w(26, 1 | 32 << 16); w(34, sizeof px);
                if (FILE* f = std::fopen((saveDir + "/cap" + std::to_string(hechas) + ".bmp").c_str(), "wb")) { std::fwrite(h, 1, 54, f); std::fwrite(px, 1, sizeof px, f); std::fclose(f); }
                hechas++;
            }
        }
        gSampPhase = 0;
        uint64_t t2 = sceKernelGetProcessTimeWide();
        if (sampDumpAt && t2 >= sampDumpAt) { samplerDump(game); sampDumpAt = t2 + 10000000; }
        {   // memoria cada 15 s y en cada cambio de sala (9.13: buscar el error de GPU; antes cada minuto)
            static uint64_t memAt = 0, bootT = 0; static int memRoom = -2;
            if (!bootT) bootT = t2;
            if (!memAt) memAt = t2 + 15000000;
            if (t2 >= memAt || game.room != memRoom) {
                if (t2 >= memAt) memAt = t2 + 15000000;
                memRoom = game.room;
                struct mallinfo mi = mallinfo();
                int pages = 0; size_t tbytes = 0; gfx::stats(pages, tbytes);
                vs::logf("[memoria] %us | heap usado %u KB (reservado %u KB) | vitaGL libre: VRAM %u KB, RAM %u KB, phycont %u KB | texturas %d (%u KB) | instancias %d | sala %s | destinos de dibujo %d de 46\n",
                         (unsigned)((t2 - bootT) / 1000000), (unsigned)(mi.uordblks >> 10), (unsigned)(mi.arena >> 10), (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10),
                         (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 10), pages, (unsigned)(tbytes >> 10),
                         (int)game.insts.size(), game.d.rooms[game.room].name.c_str(), gfx::gFbosCreated);
            }
        }
        // 9.8 (GFX : Low): plazo acumulado de 16,667 ms por paso. Antes, un frame sin dibujo dormia hasta 16,6 ms desde
        // su propio inicio aunque el anterior (con dibujo) se hubiera pasado: el retraso nunca se recuperaba y con GFX Low
        // el juego iba por debajo de 60 pasos por segundo. Ahora solo duerme si va adelantado respecto al plazo; los
        // frames con dibujo los marca el vsync, y si llegan tarde (menos de 50 ms) el siguiente sin dibujo lo recupera.
        static uint64_t deadline = 0, tarde = 0;
        uint64_t due = (deadline && t0 < deadline + 50000 && t0 + 50000 > deadline ? deadline : t0) + (game.roomSpeed < 60 && !a60 ? 1000000 / std::max(1, game.roomSpeed) : 16684);   // 59,94 Hz, el refresco real de la pantalla   // logo, mapa y prologos van a 30 pasos/s; nunca mas de 60
        // Un frame descartado (salto de dibujo) tambien espera a su plazo: antes corria en el acto y, encadenado con frames de
        // dibujo largos, el juego iba a ~90 pasos/s (1,5 veces rapido) en rmForest01B/10D/18 (Momodora, 01-12-2026)
        if (noDraw || discard) {
            if (discard) gDiscardFrames++;
            uint64_t tn = sceKernelGetProcessTimeWide();
            if (tn < due) sceKernelDelayThread((SceUInt)(due - tn));
        } else {
            if (game.roomSpeed < 60 && !a60) { uint64_t tn = sceKernelGetProcessTimeWide(); if (tn + 8000 < due) sceKernelDelayThread((SceUInt)(due - tn - 8000)); }   // el resto lo espera el vsync
            vglSwapBuffers(GL_FALSE);
        }
        {
            uint64_t te = sceKernelGetProcessTimeWide();
            // El mismo reloj para todos los frames. Medido en la Vita (24-11): con un frame de cada dos sin dibujo, el
            // cambio de buffer no espera al vsync (hay sitio en la cola) y sincronizarse con su final daba ~79 pasos por
            // segundo con GFX Low. Solo si se va mas de 50 ms tarde se renuncia a recuperar y se toma el tiempo real.
            deadline = te > due + 50000 ? te : due; tarde = te > due ? te - due : 0;
        }
        // Se salta una imagen solo si el retraso acumulado pasa de 9 ms (antes, en cuanto un paso tardaba 15,5: con 16 ms por paso se perdia la mitad)
        discardNext = !a60 && !noDraw && !discard && tarde > 9000;
        { static long pasos = 0, vistas = 0; pasos += daPaso; if (!noDraw && !discard) vistas++; static uint64_t t300 = 0; if (pasos >= 300) { if (t300) vs::logf("[imagenes] %s: %.1f por segundo (%.1f pasos)%c", game.d.rooms[game.room].name.c_str(), vistas * 1e6 / (t2 - t300), pasos * 1e6 / (t2 - t300), 10); t300 = t2; pasos = vistas = 0; } }
        gfx::perf().swapMs += (sceKernelGetProcessTimeWide() - t2) / 1000.0;   // espera a la GPU / vsync
        game.perfFrame((t1 - t0) / 1000.0, (t2 - t1) / 1000.0);
        { uint64_t tf = sceKernelGetProcessTimeWide(); vs::debugTourAfterFrame(game, (t1 - t0) / 1000.0, (t2 - t1) / 1000.0, (tf - prevFrameT) / 1000.0); prevFrameT = tf; }
        if (game.prof) { game.profPhase[11] += (double)(t2 - t1); if (game.profFrames >= 600) game.profDump(); }

        {   // primeros frames presentados: cuanto tarda en verse el juego tras el logo
            static int shown = 0;
            if (shown < 3 && !noDraw && !discard) { shown++; char m[32]; std::snprintf(m, sizeof m, "frame %d (%d)", shown, game.frame); bootMark(m); }
        }
        fpsFrames++;
        {   // prueba (save/relojprueba): baja los relojes a los de por defecto en el frame 600, como al volver del reposo
            static const bool rp = vs::testFileExists(saveDir, "relojprueba");
            if (rp && game.frame == 600) { scePowerSetArmClockFrequency(333); scePowerSetGpuClockFrequency(111); vs::logf("[energia] prueba: relojes bajados a %d/%d MHz%c", scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency(), 10); }
        }
        uint64_t now = sceKernelGetProcessTimeWide();
        if (now - fpsT >= 1000000) {
            game.fps = fpsFrames; fpsFrames = 0; fpsT = now;
            int arm = scePowerGetArmClockFrequency();
            if (arm < 444 || scePowerGetGpuClockFrequency() != 222) {   // vuelta del reposo: relojes por defecto
                int gpu = scePowerGetGpuClockFrequency(); aplicarRelojes();
                vs::logf("[energia] relojes restaurados (CPU %d -> %d MHz, GPU %d -> %d MHz)%c", arm, scePowerGetArmClockFrequency(), gpu, scePowerGetGpuClockFrequency(), 10);
            }
        }
    }
    red::cierra(); redApaga();
    gAudioRun = false;
    sceKernelWaitThreadEnd(th, nullptr, nullptr);
    bgio::flush();
    sceKernelExitProcess(0);
    return 0;
}
