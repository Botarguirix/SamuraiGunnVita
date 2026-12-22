// Partida en red (ad hoc o Wi-Fi) por pasos sincronizados: cada consola ejecuta el juego entero con la misma semilla y solo
// viajan los botones. El juego original no tiene red: para el son 2 a 4 mandos conectados. Diseño: docs/ADHOC.md
#pragma once
#include "runtime.h"
#include <string>
#include <vector>

namespace red {

struct Opciones {
    bool adhoc = false;               // Vita: ad hoc. Si no, UDP por la red local
    int puerto = 27990;
    std::vector<std::string> fijos;   // pruebas: "ip:puerto" de los demas (si no, difusion)
    int minimo = 2;                   // jugadores para empezar
    int maximo = 4;                   // con este numero se empieza enseguida
    double esperaMs = 8000;           // sin cambios en la lista durante este tiempo: empieza
    int perdida = 0;                  // pruebas: % de paquetes que se tiran al enviar
};
bool abre(const Opciones& o, uint32_t huellaDatos, std::string& err);   // abre el socket y empieza a buscar
extern std::string gDetalle;   // lo ultimo que dijo la red durante la espera (el registro aun no esta abierto)
bool sala(std::string& texto, float& progreso);   // se llama en cada imagen; true = la partida puede empezar
bool activa();                        // hay partida en red en marcha
int jugadores(); int puesto();        // puesto: 0 = jugador 1
uint32_t semilla();
void prepara(vs::Game& g);            // antes de Game::init: modo determinista y mandos conectados
void restaura(vs::Game& g);           // principio de cada paso: devuelve a gpBtn el mando local
bool intercambia(vs::Game& g);        // justo antes de inputBeginFrame: envia lo local y espera a los demas; false = se perdio a alguien
std::string motivo();                 // por que termino
void cierra();                        // al salir: repite los ultimos botones para que nadie se quede esperando

} // namespace red
