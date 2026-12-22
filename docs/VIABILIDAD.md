# Viabilidad: Samurai Gunn en PS Vita

**Viable.** Un solo camino, por decisión del usuario (22-12-2026): trabajar siempre desde el original; nada de rehacer el juego desde cero.

| Dato | Valor |
|---|---|
| Tienda, App ID, build | Steam · 239090 · 870919 |
| Archivo principal | `data.win`, 273 190 600 bytes, SHA-256 `6cb15b66819bc023578cffb15eaca52c118b186694ed3c938c48dff336457da6` |
| Ejecutable (no se usa) | SHA-256 `367b5e81ea76ae7917e94820ca23c8c272c396deb308cc8ce0280edce84f55e7` |
| Motor | GameMaker Studio 1.0.0.1499, bytecode 14 (interpretable, no es YYC) |
| Código | 604 bloques, 62 082 instrucciones, 165 scripts, 138 objetos, 68 salas |
| Funciones de GameMaker usadas | 359; sin implementar: **0** |
| Texturas | 2 páginas, 6 MB en memoria de vídeo (límite 112 MiB) |
| Sonido | 252 incrustados (249 WAV de 44,1 kHz y 3 canciones Ogg) y 5 `.ogg` sueltos |
| Resolución | El juego elige escala entera: 480×272 a ×2 exacto = 960×544 |
| Velocidad | **40 pasos por segundo** (`gameSpeed = 40` en el propio juego) |
| Shaders | 3, traducidos por el motor al cargar |
| DLL | `joydll` (mandos) y Steam: no hacen falta; se usa la API de mandos de GameMaker |

## Caminos
| Camino | Estado | Notas |
|---|---|---|
| Intérprete que lee `data.win` | **Elegido** | VPK sin nada del juego. En la Vita, combate de 4: lógica 6–8 ms y dibujo 2,5–3 ms de los 25 disponibles ✅ |
| Código traducido a nativo (AOT) | De reserva | El motor lo admite, pero ese VPK sería solo personal. Solo si la consola no llega a 40 |
| Rehacerlo desde cero | Descartado | Decisión del usuario |

## Riesgos abiertos
- **Rendimiento real:** el intérprete no se ha medido en la consola. Es la duda principal.
- **Canciones WAV de hasta 7 MB:** se leen enteras de la tarjeta; pueden tardar en empezar a sonar.
- **40 pasos en pantalla de 60 Hz:** el reparto de imágenes no es regular; en PC pasa lo mismo.
- **Ad hoc:** no existe en el juego original; añadido por el port, sin confirmar en consolas; por Wi-Fi sí funciona ✅ (`ADHOC.md`).
