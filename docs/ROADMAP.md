# Samurai Gunn PS Vita — Roadmap

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC o Vita3K · ⬜ sin probar · ⚠️ estimación.

## Qué falta
| Lo puede hacer la IA | Solo el usuario | Abierto |
|---|---|---|
| Programar el modo ad hoc y probarlo en PC | Dar permiso y turno para una consola (73, 74, 75 o 76, compartidas con otros ports) | Rendimiento real del intérprete |
| Menú MODS propio (el heredado está apagado: tiene trucos de otros juegos) | Oír si el sonido es correcto | |

## Hitos
| # | Hito | Estado |
|---|---|---|
| H0 | Viabilidad y camino elegido | hecho |
| H1 | PC: arranca, menú, unirse y combate | 🖥️ |
| H2 | VPK arranca (conversión incluida) | 🖥️ Vita3K · ⬜ consola |
| H3 | Partida completa jugable | ⬜ (combate con mandos simulados: 🖥️; no se ha terminado una partida entera) |
| H4 | 40 pasos por segundo en zonas pesadas | ⬜ consola |
| H5 | Ad hoc entre varias Vitas | ⬜ sin empezar |
| H6 | VPK público | ⬜ |

## Qué se ha visto
| Cosa | Estado |
|---|---|
| Las 68 salas cargan y aguantan 600–1000 frames con 4 mandos simulados, sin cierres | 🖥️ PC |
| Título, créditos, elegir modo, unirse de 1 a 4 jugadores, elegir personaje, combate | 🖥️ PC |
| Primer arranque: conversión en ~4 s, resultado idéntico al de PC | 🖥️ Vita3K |
| Combate de 4 en `for_canyon`, 40 de 40 pasos | 🖥️ Vita3K |
| Sonido: hay señal en título y combate; **nadie lo ha escuchado todavía** | 🖥️ PC |
| Guardado de opciones y estadísticas; modos Survival y demás; mandos reales 2–4 | ⬜ |

## Última build
| Fecha | VPK (SHA-256) | RAM pico | VRAM pico | fps | Relojes | Estado |
|---|---|---|---|---|---|---|
| 22-12-2026 | `0fb3cec7…bb070b0` | 7,4 MB de heap (Vita3K) | 6 MB de texturas + superficies | 40/40 (Vita3K) | 444/222 pedidos | 🖥️ |

## Fallos resueltos
| Síntoma | Causa | Arreglo |
|---|---|---|
| El mando no hacía nada | El juego solo activa mandos cuyo nombre contiene «XBOX» | El motor da el nombre de XInput |
| Letras sin la fila superior | Textos centrados en medio píxel, muestreo sin filtro | Desvío de −0,01 px en los tres caminos de dibujo |
| Agua, llamas y flechas sin animar | Faltaba la variable antigua `image_single` | Añadida, con `background_hspeed` y otras |
| Tres canciones mudas | Son Ogg dentro de `data.win`, extraídas como `.wav` | Se mira la cabecera |
| Vita3K colgado en el primer dibujo | El logo de arranque de vitaGL no termina en el emulador | vitaGL compilada sin logo (`tools/vitagl.sh`) |

## Plan del modo ad hoc
Cada consola ejecuta la partida completa y solo se envían los botones de cada jugador (*lockstep*). Requisitos: misma semilla de azar,
mismos pasos y comprobar cada cierto tiempo que las partidas coinciden (huella). Primero en PC con dos ventanas, después en dos Vitas.
