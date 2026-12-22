# SamuraiGunnVita

Port de prueba para revisar la funcionalidad **ad hoc** en PS Vita, con *Samurai Gunn* (Steam, App ID 239090).

El VPK **no trae los datos del juego** (el icono y el LiveArea usan imágenes con su arte): es un motor compatible con GameMaker Studio 1 (código propio, el mismo de
[12B6Vita](https://github.com/Botarguirix/12B6Vita)) que lee los archivos originales de **tu copia de Steam**. Hecho con ayuda de IA.
No tiene relación con los autores del juego.

> **Versión 1.0 (22-12-2026):** 60 imágenes por segundo (lógica a 40, como el original), visto en Vitas reales. El ad hoc no está confirmado y los mandos reales 2–4 no se han probado.
> La partida en red (ad hoc y Wi-Fi) está programada y probada en PC y emulador: [docs/ADHOC.md](docs/ADHOC.md). Detalle: [docs/ROADMAP.md](docs/ROADMAP.md).

## Instalación
1. Vita con HENkaku/Ensō y `libshacccg.suprx` instalado (lo pide vitaGL).
2. Instala `samuraigunn.vpk` ([descargas](https://github.com/Botarguirix/SamuraiGunnVita/releases)).
3. Copia estos archivos de `Steam/steamapps/common/Samurai Gunn/`, **sin convertir nada**, a `ux0:data/samuraigunn/game/`:
   `data.win`, `m_vdrums.ogg`, `m_vkoto.ogg`, `m_vrapdrums.ogg`, `m_vshaker.ogg`, `m_vvoice.ogg`.
   No hacen falta el `.exe` ni las `.dll`.
4. Deja unos **550 MB libres**: 263 MB de los originales y otros 260 MB que prepara la propia consola la primera vez.
5. Abre la aplicación. El primer arranque muestra una barra de progreso; los siguientes van directos.

## Controles
| Vita | Acción |
|---|---|
| Stick izquierdo / cruceta | Moverse |
| X | Saltar, aceptar, unirse |
| Cuadrado | Espada |
| Círculo o R | Pistola |
| Triángulo | Atrás (en el título **cierra el juego**) |

**Varias consolas:** al abrir la aplicación, mantén pulsado L (ad hoc) o R (Wi-Fi) en todas.

Jugadores 2 a 4 en una sola consola: mandos emparejados en PS TV (o en Vita con un plugin de mandos).

## Compilar
VitaSDK y CMake; ver [docs/TESTING.md](docs/TESTING.md). Bibliotecas: vitaGL (LGPL-3.0), stb, libvorbis, zlib; fuentes SIL OFL 1.1.
