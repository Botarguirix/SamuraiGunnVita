#include "red.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <map>
#include <random>
#include <thread>
#ifdef __vita__
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/rtc.h>
#elif defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

namespace red {

static const uint32_t kMarca = 0x31474753;   // "SGG1": cambiarla si cambia el protocolo o la logica del motor
static const int kHist = 256, kMaxEnvio = 40, kRetardo = 2;   // retardo: 2 pasos = 50 ms a 40 pasos/s
static const double kPerdidoMs = 8000;

#pragma pack(push, 1)
struct Boton { uint16_t b; int8_t ax[4]; };
struct Hola { uint32_t marca; uint8_t tipo; uint32_t datos, id; };                                                  // tipo 1
struct Inicio { uint32_t marca; uint8_t tipo; uint32_t datos, semilla; uint8_t n; uint32_t ids[4]; };               // tipo 2
struct Paso { uint32_t marca; uint8_t tipo; uint32_t semilla; uint8_t puesto, n; int32_t desde, pido[4], hPaso; uint64_t huella; Boton b[kMaxEnvio]; };   // tipo 3
#pragma pack(pop)

struct Dir { uint32_t ip = 0; uint16_t puerto = 0; bool operator==(const Dir& o) const { return ip == o.ip && puerto == o.puerto; } };   // orden de red
struct Visto { Dir d; double t = 0; };

static Opciones op; static uint32_t gDatos, gId, gSemilla; static bool gActiva = false; static std::string gMotivo;
static int gN = 0, gYo = 0; static uint32_t gIds[4];
static std::map<uint32_t, Visto> gVistos;      // id -> direccion
static double gCambio = 0; static size_t gAntes = 0; static bool gOtraVersion = false;
static Dir gDir[4]; static double gOido[4];
static Boton gB[4][kHist]; static int gHasta[4];    // hasta que paso (sin incluir) tengo los botones de cada uno
static int gPido[4][4];                             // gPido[p][q]: paso de q que le falta a p
static int gPaso = 0;
static uint64_t gHu[8]; static int gHuPaso[8]; static bool gDistinto = false;
static Boton gLocal; static bool gHayLocal = false;
static double gEspera = 0, gEsperaMax = 0; static int gEsperas = 0, gMuestras = 0;

static double ahora() {
#ifdef __vita__
    return sceKernelGetProcessTimeWide() / 1000.0;
#else
    using namespace std::chrono; return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
#endif
}
static void duerme(int us) {
#ifdef __vita__
    sceKernelDelayThread(us);
#else
    std::this_thread::sleep_for(std::chrono::microseconds(us));
#endif
}

// ---- transporte: un socket UDP sin bloqueo
#ifdef __vita__
static int gS = -1;
static bool abreSocket(std::string& err) {
    gS = sceNetSocket("samurai", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);
    if (gS < 0) { char b[64]; std::snprintf(b, sizeof b, "sceNetSocket 0x%08X", (unsigned)gS); err = b; return false; }
    int uno = 1; sceNetSetsockopt(gS, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &uno, sizeof uno); sceNetSetsockopt(gS, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &uno, sizeof uno);
    SceNetSockaddrIn a{}; a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = sceNetHtons((uint16_t)op.puerto);
    int r = sceNetBind(gS, (SceNetSockaddr*)&a, sizeof a);
    if (r < 0) { char b[64]; std::snprintf(b, sizeof b, "sceNetBind 0x%08X", (unsigned)r); err = b; sceNetSocketClose(gS); gS = -1; return false; }
    return true;
}
static int manda(const Dir& d, const void* p, int n) {
    SceNetSockaddrIn a{}; a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = d.puerto; a.sin_addr.s_addr = d.ip;
    return sceNetSendto(gS, p, n, 0, (SceNetSockaddr*)&a, sizeof a);
}
static int recibe(Dir& d, void* p, int n) {
    SceNetSockaddrIn a{}; unsigned l = sizeof a; int r = sceNetRecvfrom(gS, p, n, 0, (SceNetSockaddr*)&a, &l);
    d.ip = a.sin_addr.s_addr; d.puerto = a.sin_port; return r;
}
static uint16_t orden(int p) { return sceNetHtons((uint16_t)p); }
static uint32_t ipDe(const char* s) { uint32_t v = 0; sceNetInetPton(SCE_NET_AF_INET, s, &v); return v; }
static void cierraSocket() { if (gS >= 0) sceNetSocketClose(gS); gS = -1; }
#elif defined(_WIN32)
static SOCKET gS = INVALID_SOCKET;
static bool abreSocket(std::string& err) {
    WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); gS = socket(AF_INET, SOCK_DGRAM, 0);
    u_long nb = 1; ioctlsocket(gS, FIONBIO, &nb); int uno = 1; setsockopt(gS, SOL_SOCKET, SO_BROADCAST, (char*)&uno, sizeof uno);
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((uint16_t)op.puerto); a.sin_addr.s_addr = op.fijos.empty() ? INADDR_ANY : htonl(INADDR_LOOPBACK);
    for (auto& f : op.fijos) if (f.compare(0, 4, "127.")) a.sin_addr.s_addr = INADDR_ANY;   // solo pruebas en el mismo PC: ni se asoma a la red
    if (bind(gS, (sockaddr*)&a, sizeof a) != 0) { err = "bind " + std::to_string(WSAGetLastError()); closesocket(gS); gS = INVALID_SOCKET; return false; }
    return true;
}
static int manda(const Dir& d, const void* p, int n) {
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = d.puerto; a.sin_addr.s_addr = d.ip; return sendto(gS, (const char*)p, n, 0, (sockaddr*)&a, sizeof a);
}
static int recibe(Dir& d, void* p, int n) {
    for (;;) {
        sockaddr_in a{}; int l = sizeof a, r = recvfrom(gS, (char*)p, n, 0, (sockaddr*)&a, &l);
        if (r < 0 && WSAGetLastError() == WSAECONNRESET) continue;   // Windows avisa asi de un puerto cerrado: no es un error nuestro
        d.ip = a.sin_addr.s_addr; d.puerto = a.sin_port; return r;
    }
}
static uint16_t orden(int p) { return htons((uint16_t)p); }
static uint32_t ipDe(const char* s) { return inet_addr(s); }
static void cierraSocket() { if (gS != INVALID_SOCKET) closesocket(gS); gS = INVALID_SOCKET; }
#else
static bool abreSocket(std::string& err) { err = "sin red en este sistema"; return false; }
static int manda(const Dir&, const void*, int) { return -1; }
static int recibe(Dir&, void*, int) { return -1; }
static uint16_t orden(int p) { return (uint16_t)p; }
static uint32_t ipDe(const char*) { return 0; }
static void cierraSocket() {}
#endif

std::string gDetalle;
static void envia(const Dir& d, const void* p, int n) {
    static std::minstd_rand az{std::random_device{}()};
    if (op.perdida > 0 && (int)(az() % 100) < op.perdida) return;
    int r = manda(d, p, n); static int avisos = 0;
    if (r < 0 && avisos < 5) { avisos++; vs::logf("[red] envio fallido 0x%08X\n", (unsigned)r); char b[48]; std::snprintf(b, sizeof b, "red envio fallido 0x%08X", (unsigned)r); gDetalle = b; }
}

bool abre(const Opciones& o, uint32_t datos, std::string& err) {
    op = o; gDatos = datos;
#ifdef __vita__
    gDatos ^= 0x56495441;   // Vita y PC no se mezclan: las funciones matematicas pueden diferir en el ultimo bit
#endif
    gActiva = false; gVistos.clear(); gCambio = ahora(); gAntes = 0; gMotivo.clear(); gOtraVersion = false;
#ifdef __vita__
    SceRtcTick t{}; sceRtcGetCurrentTick(&t); uint32_t s = (uint32_t)(t.tick ^ (t.tick >> 32)) ^ (uint32_t)sceKernelGetProcessTimeWide(); gId = std::mt19937(s)();
    SceNetEtherAddr mac{}; if (sceNetGetMacAddress(&mac, 0) >= 0) for (int k = 0; k < 6; k++) gId = gId * 31 + mac.data[k];   // solo se mezcla: ni se envia ni se anota
#else
    gId = std::random_device{}();
#endif
    if (!gId) gId = 1;
    return abreSocket(err);
}
bool activa() { return gActiva; }
int jugadores() { return gN; }
int puesto() { return gYo; }
uint32_t semilla() { return gSemilla; }
std::string motivo() { return gMotivo; }

static void anuncia() {
    Hola h{kMarca, 1, gDatos, gId};
    for (auto& f : op.fijos) { size_t c = f.find(':'); envia({ipDe(f.substr(0, c).c_str()), orden(c == std::string::npos ? op.puerto : std::atoi(f.c_str() + c + 1))}, &h, sizeof h); }
    if (op.fijos.empty()) envia({0xFFFFFFFFu, orden(op.puerto)}, &h, sizeof h);
#ifdef __vita__
    if (op.adhoc) {   // ademas, a cada consola que el sistema ve en la red ad hoc
        static char buf[1024]; unsigned l = sizeof buf; int r = sceNetCtlAdhocGetPeerList(&l, buf); static int ult = -99999;
        int k = 0; if (r >= 0 && l >= sizeof(SceNetCtlAdhocPeerInfo)) for (auto* p = (SceNetCtlAdhocPeerInfo*)buf; p && k < 16; p = p->next, k++) envia({p->inet_addr.s_addr, orden(op.puerto)}, &h, sizeof h);
        int e = r < 0 ? r : k; if (e != ult) { ult = e; vs::logf("[red] consolas en la red ad hoc: %d (0x%08X)\n", k, (unsigned)r); char b[64]; std::snprintf(b, sizeof b, "red consolas ad hoc %d (0x%08X)", k, (unsigned)r); gDetalle = b; }
    }
#endif
}

static void empieza(uint32_t sem, int n, const uint32_t* ids) {
    gSemilla = sem; gN = n; gYo = -1; const double t = ahora();
    for (int k = 0; k < n; k++) { gIds[k] = ids[k]; if (ids[k] == gId) gYo = k; else gDir[k] = gVistos[ids[k]].d; gOido[k] = t + 20000; }   // cada consola carga el juego a su ritmo
    std::memset(gB, 0, sizeof gB); std::memset(gHuPaso, -1, sizeof gHuPaso); gPaso = 0; gDistinto = false; gHayLocal = false;
    for (int p = 0; p < 4; p++) { gHasta[p] = kRetardo; for (int q = 0; q < 4; q++) gPido[p][q] = kRetardo; }
    gActiva = true;
}

bool sala(std::string& texto, float& progreso) {
    const double t = ahora(); static double ult = 0, ultIni = 0;
    if (t - ult > 200) { ult = t; anuncia(); }
    char b[1500]; Dir d; int r;
    while ((r = recibe(d, b, sizeof b)) > 0) {
        if (r == (int)sizeof(Hola)) {
            Hola h; std::memcpy(&h, b, sizeof h); if ((h.marca ^ kMarca) & 0xFFFFFF || h.tipo != 1 || h.id == gId) continue;
            if (h.marca != kMarca || h.datos != gDatos) { gOtraVersion = true; continue; }
            gVistos[h.id] = {d, t};
        } else if (r == (int)sizeof(Inicio)) {
            Inicio i; std::memcpy(&i, b, sizeof i); if (i.marca != kMarca || i.tipo != 2 || i.datos != gDatos || i.n < 2 || i.n > 4) continue;
            bool yo = false, todos = true; for (int k = 0; k < i.n; k++) { if (i.ids[k] == gId) yo = true; else if (!gVistos.count(i.ids[k])) todos = false; }
            if (yo && todos) { empieza(i.semilla, i.n, i.ids); return true; }   // si falta la direccion de alguien, se espera a oirlo: el anfitrion repite
        }
    }
    for (auto it = gVistos.begin(); it != gVistos.end();) if (t - it->second.t > 2500) it = gVistos.erase(it); else ++it;
    std::vector<uint32_t> ids{gId}; for (auto& v : gVistos) ids.push_back(v.first);
    std::sort(ids.begin(), ids.end()); if (ids.size() > 4) ids.resize(4);
    static uint32_t suma = 0; uint32_t s = 0; for (uint32_t i : ids) s = s * 31 + i;
    if (s != suma) { suma = s; gCambio = t; }
    const int n = (int)ids.size(); const double falta = (n >= op.maximo ? 1500 : op.esperaMs) - (t - gCambio);
    progreso = n < op.minimo ? 0.f : (float)std::min(1.0, 1 - falta / op.esperaMs);
    texto = "Jugadores encontrados: " + std::to_string(n) + (n < op.minimo ? "\nAbre el juego igual en las otras consolas." : "\nEmpieza en " + std::to_string(std::max(0, (int)(falta / 1000) + 1)) + " s");
    if (gOtraVersion) texto += "\nHay una consola con otra version del port o del juego.";
    if (n >= op.minimo && falta <= 0 && ids[0] == gId && t - ultIni > 0) {   // el de numero mas bajo es el anfitrion
        ultIni = t; Inicio i{}; i.marca = kMarca; i.tipo = 2; i.datos = gDatos; i.semilla = std::mt19937(gId ^ (uint32_t)(t * 1000))(); i.n = (uint8_t)n; for (int k = 0; k < n; k++) i.ids[k] = ids[k];
        empieza(i.semilla, n, i.ids); return true;   // intercambia() repite el aviso a quien aun no haya entrado
    }
    return false;
}

static int gEntrado = 0;   // bits: quien ha mandado ya algun paso
void prepara(vs::Game& g) {
    g.det = true; g.detSeed = gSemilla; g.in.gpConnected = true; gEntrado = 0;
    for (int p = 1; p < 4; p++) g.in.extra[p - 1].con = p < gN;
    vs::logf("[red] partida de %d jugadores; esta consola es el jugador %d; semilla %08x; retardo %d pasos\n", gN, gYo + 1, gSemilla, kRetardo);
}

static Boton leeLocal(vs::Game& g) {
    Boton q{}; for (int k = 0; k < 16; k++) if (g.in.gpBtn[k]) q.b |= 1u << k;
    for (int k = 0; k < 4; k++) q.ax[k] = (int8_t)std::max(-127.f, std::min(127.f, g.in.gpAxis[k] * 127.f)); return q;
}
static void pon(const Boton& q, bool* b, float* ax) { for (int k = 0; k < 32; k++) b[k] = k < 16 && (q.b >> k & 1); for (int k = 0; k < 4; k++) ax[k] = q.ax[k] / 127.f; }

void restaura(vs::Game& g) { if (gActiva && gHayLocal) pon(gLocal, g.in.gpBtn, g.in.gpAxis); }

static void mandaPasos() {
    for (int p = 0; p < gN; p++) if (p != gYo) {
        if (gYo == 0 && !(gEntrado >> p & 1)) {   // aun en la sala: repetir el inicio
            Inicio i{}; i.marca = kMarca; i.tipo = 2; i.datos = gDatos; i.semilla = gSemilla; i.n = (uint8_t)gN; for (int k = 0; k < gN; k++) i.ids[k] = gIds[k]; envia(gDir[p], &i, sizeof i);
        }
        if (!(gEntrado >> p & 1)) { Hola h{kMarca, 1, gDatos, gId}; envia(gDir[p], &h, sizeof h); }   // que siga viendo mi direccion
        Paso m{}; m.marca = kMarca; m.tipo = 3; m.semilla = gSemilla; m.puesto = (uint8_t)gYo;
        int d = std::max(gPido[p][gYo], gHasta[gYo] - kHist / 2), n = std::max(0, std::min(kMaxEnvio, gHasta[gYo] - d));
        m.desde = d; m.n = (uint8_t)n; for (int k = 0; k < n; k++) m.b[k] = gB[gYo][(d + k) % kHist];
        for (int q = 0; q < 4; q++) m.pido[q] = gHasta[q];
        int h = 0; for (int k = 1; k < 8; k++) if (gHuPaso[k] > gHuPaso[h]) h = k;
        m.hPaso = gHuPaso[h]; m.huella = gHu[h];
        envia(gDir[p], &m, (int)(sizeof m - (kMaxEnvio - n) * sizeof(Boton)));
    }
}
static void recibePasos() {
    char b[1500]; Dir d; int r; const int cab = (int)(sizeof(Paso) - kMaxEnvio * sizeof(Boton));
    while ((r = recibe(d, b, sizeof b)) > 0) {
        if (r < cab || r > (int)sizeof(Paso)) continue;
        Paso m{}; std::memcpy(&m, b, r);
        if (m.marca != kMarca || m.tipo != 3 || m.semilla != gSemilla || m.puesto >= gN || m.puesto == gYo || m.n > kMaxEnvio || r != cab + m.n * (int)sizeof(Boton)) continue;
        const int p = m.puesto; if (!(d == gDir[p]) || m.desde < 0) continue;
        gEntrado |= 1 << p; gOido[p] = ahora();
        for (int q = 0; q < 4; q++) gPido[p][q] = std::max(gPido[p][q], std::min(m.pido[q], gHasta[q]));
        for (int k = 0; k < m.n; k++) if (m.desde + k == gHasta[p] && gHasta[p] < gPaso + kHist / 2) gB[p][gHasta[p]++ % kHist] = m.b[k];
        if (m.hPaso >= 0) for (int k = 0; k < 8; k++) if (gHuPaso[k] == m.hPaso && gHu[k] != m.huella && !gDistinto) {
            gDistinto = true; vs::logf("[red] DESINCRONIZADO con el jugador %d en el paso %d\n", p + 1, m.hPaso);
        }
    }
}

void cierra();
bool intercambia(vs::Game& g) {
    if (!gActiva) return true;
    gLocal = leeLocal(g); gHayLocal = true;
    static const int vuelco = std::getenv("VS_VUELCO") ? std::atoi(std::getenv("VS_VUELCO")) : -1; if (gPaso == vuelco) g.vuelcaEstado(g.saveDir + "/estado.txt");   // pruebas: comparar dos consolas
    if (gPaso % 40 == 0) { int k = gPaso / 40 % 8; gHu[k] = g.stateHash(); gHuPaso[k] = gPaso;
        static const int rompe = std::getenv("VS_REDROMPE") ? std::atoi(std::getenv("VS_REDROMPE")) : -1; if (rompe >= 0 && gPaso >= rompe) gHu[k] ^= 1; }   // pruebas: finge una desincronizacion
    if (gHasta[gYo] == gPaso + kRetardo) gB[gYo][gHasta[gYo]++ % kHist] = gLocal;
    recibePasos(); mandaPasos();
    const double t0 = ahora(); double rep = t0;
    for (;;) {
        bool falta = false; const double t = ahora();
        for (int p = 0; p < gN; p++) if (p != gYo && gHasta[p] <= gPaso) {
            falta = true;
            if (t - gOido[p] > kPerdidoMs) { gMotivo = "Se ha perdido la conexion con el jugador " + std::to_string(p + 1) + "."; vs::logf("[red] %s (paso %d)\n", gMotivo.c_str(), gPaso); gActiva = false; cierraSocket(); return false; }
        }
        if (!falta || gDistinto) break;
        duerme(500); recibePasos();
        if (ahora() - rep > 15) { rep = ahora(); mandaPasos(); }
    }
    if (gDistinto) {   // cada consola va ya por su lado: seguir seria jugar dos partidas distintas. cierra() manda la huella a los demas durante 0,5 s
        gMotivo = "Las consolas han dejado de ir iguales y la partida en red se ha parado. Vuelve a abrir el juego en todas para empezar otra.";
        cierra(); return false;
    }
    const double e = ahora() - t0; if (gPaso > 80) { gEspera += e; gEsperaMax = std::max(gEsperaMax, e); gEsperas += e > 5; gMuestras++; }
    if (gPaso % 1200 == 1199 && gMuestras) { vs::logf("[red] paso %d: espera media %.2f ms, peor %.1f ms, pasos con mas de 5 ms: %d de %d%s\n", gPaso, gEspera / gMuestras, gEsperaMax, gEsperas, gMuestras, gDistinto ? " | DESINCRONIZADO" : " | huellas iguales"); gEspera = gEsperaMax = 0; gEsperas = gMuestras = 0; }
    // lo unico que entra al juego es lo recibido: ni teclado, ni pantalla tactil, ni mando directo
    auto& in = g.in; std::memset(in.phys, 0, sizeof in.phys); for (bool& m : in.mb) m = false; in.mx = in.my = 0; in.wheel = 0; in.gpConnected = true;
    pon(gB[0][gPaso % kHist], in.gpBtn, in.gpAxis);
    for (int p = 1; p < 4; p++) { auto& x = in.extra[p - 1]; x.con = p < gN; pon(p < gN ? gB[p][gPaso % kHist] : Boton{}, x.btn, x.ax); }
    gPaso++; return true;
}

void cierra() {
    if (!gActiva) return;
    for (double t = ahora(); ahora() - t < 500;) { recibePasos(); mandaPasos(); duerme(20000); }
    gActiva = false; cierraSocket();
}

} // namespace red
