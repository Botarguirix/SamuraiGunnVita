# Samurai Gunn PS Vita — Roadmap

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC o Vita3K · ⬜ sin probar · ⚠️ estimación.

## Qué falta
| Lo puede hacer la IA | Solo el usuario | Abierto |
|---|---|---|
| Terminar la prueba ad hoc: el sistema activa el modo, pero la partida no se ha confirmado | Mirar las dos consolas tras la prueba ad hoc | ¿Viaja el UDP normal por ad hoc en la Vita? |
| Netplay entre dos consolas con las 60 imágenes | Jugarlo con las manos y decir si el mando se nota lento | |
| Medir en consola la entrada a `fort_clamp`, `cem_crossing` y los demás mapas durante una partida | | |
| Menú MODS propio (el heredado está apagado: tiene trucos de otros juegos) | Oír si el sonido es correcto | |

## Hitos
| # | Hito | Estado |
|---|---|---|
| H0 | Viabilidad y camino elegido | hecho |
| H1 | PC: arranca, menú, unirse y combate | 🖥️ |
| H2 | VPK arranca (conversión incluida) | ✅ dos consolas (PCH-1101) |
| H3 | Partida completa jugable | ✅ 0.1.2 en consola: Versus, Master of the House, Showdown Shogun y Survival con 4 mandos simulados · ⬜ con personas |
| H4 | 40 pasos por segundo en zonas pesadas | ✅ `for_canyon`, `for_bamboohouse`, `cem_crossing`, `mount_climb` y duelos · ⬜ resto de mapas |
| H5 | Ad hoc entre varias Vitas | Wi-Fi: ✅ dos consolas · ad hoc: ⬜ sin confirmar |
| H6 | VPK público | 1.0.1: `PUBLICAR.md` |

## Qué se ha visto
| Cosa | Estado |
|---|---|
| 60 imágenes por segundo con la lógica a 40 (posiciones intermedias; hasta ~25 ms más de retraso): cuatro modos a 59–60 | ✅ una consola, sin publicar |
| Duelos: `showdownfuji` 59 (antes 51–57; el primer segundo 54) y `showdownfortress` 58–60 | ✅ (del Fuji solo 2 s medidos) |
| Con las 60 imágenes la partida sale igual que sin ellas (huellas) | 🖥️ PC |
| Primer arranque: convierte los archivos de Steam en 2 min 20 s – 2 min 34 s y entra solo en el juego | ✅ |
| Título, elegir modo, unirse 4, combate de 4 (`cem_crossing`): imagen correcta, 40 de 40, lógica 6–8 ms de 25, dibujo 2,5–3 ms | ✅ |
| Partida por Wi-Fi entre dos consolas (0.1.2): 4800 pasos (2 min) a 40 fps, huellas iguales hasta el final | ✅ |
| Partida por Wi-Fi entre una consola y Vita3K: 2400 pasos, huellas iguales | ✅ |
| Entrada a un mapa con la 0.1.2: `for_canyon` 49 ms, `for_bamboohouse` 49–62 ms, `showdownfuji` 533 ms (antes 183–384, 239–267 y 4900 ms) | ✅ medido |
| Versus: muertes, marcador, duelo final y otro mapa | ✅ |
| Master of the House, Showdown Shogun y Survival: rondas, cámara de final de ronda, marcador, duelo y fin de partida | ✅ |
| Aviso en pantalla si las consolas dejan de ir iguales (3 copias, avería provocada) | 🖥️ PC |
| Las 68 salas cargan y aguantan 600–1000 frames con 4 mandos simulados, sin cierres | 🖥️ PC |
| Título, créditos, elegir modo, unirse de 1 a 4 jugadores, elegir personaje, combate | 🖥️ PC |
| Primer arranque: conversión en ~4 s, resultado idéntico al de PC | 🖥️ Vita3K |
| Combate con 4 mandos simulados en `for_canyon`, 40 de 40 pasos | 🖥️ Vita3K (por registro; la imagen con mandos no se ha visto) |
| La misma sala sin mandos simulados: imagen correcta | 🖥️ Vita3K |
| Partida en red de 2 y 4: ver `ADHOC.md` | 🖥️ PC · 🖥️ Vita3K (2, por registro) |
| Shader de la sangre: compila en la consola; el efecto no se ha mirado de cerca | ⬜ |
| Sonido: hay señal en título y combate; **nadie lo ha escuchado todavía** | 🖥️ PC |
| Guardado de opciones y estadísticas: siguen ahí al reabrir | ✅ |
| Mandos reales 2–4 | ⬜ |

## Última build
| Fecha | VPK (SHA-256) | RAM pico | VRAM pico | fps | Relojes | Estado |
|---|---|---|---|---|---|---|
| 22-12-2026 | 0.1.0-alpha `e7673678…ed695c35` | 28,5 MB de heap | 6 MB de texturas; quedan 64 MB libres | 40/40 | 444/222 | ⚠️ publicada con el fallo de las espadas |
| 22-12-2026 | 0.1.1-alpha `00aba8d3…603903a7` | sin medir | sin medir | 40/40 (Vita3K) | 444/222 pedidos | 🖥️ PC y Vita3K; publicada como prueba |
| 22-12-2026 | 0.1.2-alpha `9156d533…f1f09e35` | 28 MB de heap (hasta 51 reservados); 117 MB libres | 6 MB de texturas; quedan 69 MB libres | 40/40; tirones sueltos de 30–140 ms | 444/222 | ✅ cuatro modos y Wi-Fi en consola; publicada como prueba |
| 22-12-2026 | 1.0 `3b899a93…3aae6375` | 21 MB de heap (39 reservados) | 6 MB de texturas; quedan 67 MB libres | 59–60 imágenes, 40 pasos | 444/222 | publicada; instalada en la 75 |
| 22-12-2026 | 1.0.1 `c452c093…e0088287` | sin medir de nuevo | sin medir de nuevo | 59–60 (medido en la 1.0) | 444/222 | publicada |

## Fallos resueltos
| Síntoma | Causa | Arreglo |
|---|---|---|
| En Controls, al reasignar un botón el menú se quedaba parado | Los scripts probaban los botones 0–19, que no existen; solo Enter cancelaba | Se prueban los `gp_` (`vsd.cpp`) · ✅ |
| Sonido pegado después del combate | Al soltar un emisor no se paraban sus sonidos en bucle (viento y roce de los samuráis) | `audio_emitter_free` los para · ✅ oído en consola |
| El duelo del monte Fuji bajaba de 60 imágenes | Repintaba ~900 bloques en la textura del suelo en cada paso | Solo se repinta si cambian los bloques o la cámara (`suelo.cpp`); capturas idénticas en PC · ✅ |
| El mando no hacía nada | El juego solo activa mandos cuyo nombre contiene «XBOX» | El motor da el nombre de XInput |
| Letras sin la fila superior | Textos centrados en medio píxel, muestreo sin filtro | Desvío de −0,01 px en los tres caminos de dibujo |
| Agua, llamas y flechas sin animar | Faltaba la variable antigua `image_single` | Añadida, con `background_hspeed` y otras |
| Tres canciones mudas | Son Ogg dentro de `data.win`, extraídas como `.wav` | Se mira la cabecera |
| **Las espadas no mataban a nadie**, ni había ninjas en Survival ni selector de mapa | Un `with` sin destinatarios dentro de otro `with` cerraba también el de fuera (intérprete, `vaot` y `vsaot`) | Se corrige al cargar el código (`vsd.cpp`), una vez para los tres |
| Cuelgue al empezar una partida de 4 desde el menú en `for_canyon` | El HUD recibía el número de una instancia de la sala; faltaba un punto de salida y el juego lo buscaba sin fin | Lo creado al vuelo se numera por encima de todas las salas |
| Pausa al entrar en un mapa | Índice de tiles rehecho por cada pieza; espera a la tarjeta al guardar | Se añade solo la pieza nueva; escribe otro hilo |
| Casi 5 s parado al entrar en `showdownfuji` (1600 bloques de nieve) | La rejilla de choques se rehacía entera por cada bloque, y `collision_point` no la usaba | Se actualiza solo lo que cambia, se descarta por caja y `collision_point` la usa siempre · ✅ 0,53 s; partidas idénticas |
| La Vita se cerraba al arrancar, siempre en el mapa 35 | Una superficie por miniatura de mapa: la GPU solo admite 48 destinos de dibujo | La miniatura se queda solo con la textura; tope de 46 con aviso |
| Tirones de 25–260 ms en combate | Se abría cada sonido al sonar por primera vez para ver si era Ogg | Lista hecha al convertir (`snd/ogg_dentro.txt`) |
| Conversión parada en 0 % dos minutos | El progreso no contaba los sonidos | Barra con «Sonidos del juego N/252» |
| Al acercarse la cámara al final de una ronda, un recuadro tapaba parte de la imagen y el resto se quedaba congelado | La superficie del juego no tomaba el tamaño pedido (480×272) y el puerto no se estiraba hasta llenarla, como en GMS 1 | `surface_resize` guarda el tamaño aunque aún no exista; los puertos se escalan (`fn_draw.cpp`) · ✅ |
| Con 2 a 4 mandos ya conectados al abrir, solo podía unirse el jugador 1 | Las opciones guardadas con un solo mando dejan a los demás con el teclado | En el título, si a un mando no le toca jugador, se lanza la autoconfiguración del juego (`mandosConfigura`) · ✅ |
| Tras la prueba ad hoc, consola sin Wi-Fi | El port no apagaba el ad hoc y, si no había nadie, esperaba un botón | `redApaga` (⬜ sin confirmar) |
| Vita3K colgado en el primer dibujo | El logo de arranque de vitaGL no termina en el emulador | vitaGL compilada sin logo (`tools/vitagl.sh`) |

## Corrección (22-12-2026)
El primer commit decía «combate de 4 a 40/40» en Vita3K. En esa prueba los mandos simulados no llegaron a activarse por un fallo de
`tools/vita3k.ps1` (juntaba todos los archivos de prueba en uno). Arreglado y repetido con los 4 mandos: 40 de 40 pasos.
