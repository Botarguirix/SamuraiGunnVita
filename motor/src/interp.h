// 60 imagenes por segundo con un juego que calcula a 40 (ver interp.cpp)
#pragma once
namespace vs {
class Game;
namespace interp {
extern bool gSinEfectos;   // en una imagen extra: ni sonidos
void antesDePaso(Game& g);                       // justo antes de Game::step: guarda donde estaba todo
void dibuja(Game& g, double a, bool extra);      // Game::draw con posiciones entre el paso anterior (a=0) y el ultimo (a=1)
}
}
