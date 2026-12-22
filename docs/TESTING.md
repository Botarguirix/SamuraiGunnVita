# Pruebas de Samurai Gunn

`work/` y `build/` no se suben. `work/datos2/vsdata` es la conversión hecha en PC solo para probar en PC; nunca va a la Vita.

## PC
```
cmake -S motor -B build/pc -G Ninja -DVS_AOT=OFF && cmake --build build/pc
build/pc/vsconv all <data.win> <salida>
build/pc/vsrunner <vsdata> "<carpeta de Steam>" <partidas> [--turbo --det 1 --frames N --shot FRAME archivo.bmp --warp SALA FRAMES DESTINO]
```
| Herramienta | Cómo se activa | Para qué |
|---|---|---|
| Mandos simulados | PC `VS_PADS=N VS_PADDESDE=FRAME`; Vita `save/pads.txt` con `N FRAME` | Partidas sin jugadores, siempre iguales |
| Salto de sala | PC `--warp`; Vita `save/warp.txt` con `rm_title 20 for_canyon` | Llegar a una sala |
| Partida en red | PC `tools/red_pc.sh`; Vita `save/red.txt` con `adhoc\|wifi PUERTO JUGADORES [ip:puerto…]` | Sin pulsar L o R al abrir |
| Dos Vitas emuladas | `tools/vita3k.ps1 -Perfil 2` a la vez que el normal | Necesita `work/vita3k/storage2` y `config2.yml` |
| Menú con guion | PC `VS_BOTON="420:0,440:13,450:0"` (frame:botón; 0 = X, 13 = abajo) | Entrar en cada modo |
| Variables | PC `VS_GLOBAL="550:endpoints=2"`, `VS_MIRA="pkills,gameover,pwins"` | Acortar la partida y comprobar que **avanza**: que se vea combate no basta |
| Estado completo | PC `VS_VUELCA=DESDE:CADA:HASTA` | Instancias y variables por frame |
| Cuelgues | PC `VS_VIGIA=1` | Dice en qué script se ha quedado |
| Avería de red | PC `VS_REDROMPE=PASO` | Finge una desincronización |
| Menú y marcador en la Vita | Vita `save/guion.txt`: `420 6 b 0` (frame, duración, botón), `global 550 endpoints 1`, `mira pkills` | Recorre los modos y anota muertes y ganador en el registro |
| Vuelta al Wi-Fi | Vita `save/reinicia` junto con `red.txt` | **Obligatorio al probar ad hoc a distancia**: si el Wi-Fi no vuelve en 30 s, la consola se reinicia (necesita Ensō) |
| Cierre solo | Vita `save/fin.txt` con un frame | Imprescindible en ad hoc: sin Wi-Fi no se puede cerrar desde el PC |
| Volcado de estado | PC `VS_VUELCO=PASO`; Vita `save/vuelco.txt` | `estado.txt`: comparar dos consolas con `diff` |
| Imagen del juego | Vita `save/captura.txt` con `FRAME CADA` | `save/capN.bmp`; en Vita3K sale vacía |
| Grabar sonido | PC `VS_GRABASON=archivo` (sin `--det`, que lo apaga) | Comprobar que hay señal |
| 60 imágenes | PC `VS_60=1` (dibuja dos imágenes por paso); en la Vita es lo normal, `save/40fps` lo apaga | Las huellas deben salir iguales que sin ello |
| Atajo del suelo | PC `VS_SUELO=0` lo apaga | Comparar capturas con `--shot` |
| Perfil en la Vita | `save/sampler` (contenido distinto cada vez: si no, la subida no se escribe) | Qué script y función gastan el tiempo |
| `tools/faltan.py` | con `data.win` | Funciones de GameMaker sin implementar |
| Vigilante del arranque | siempre, en `save/boot.txt` | Si el inicio pasa de 15 s, dice en qué función está |

## Vita (compilar) y Vita3K
```
bash tools/vitagl.sh        # una vez; necesita el código de vitaGL en work/vitagl
VITASDK=... cmake -S motor -B build/vita -G Ninja -DVS_AOT=OFF -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
cmake --build build/vita    # build/vita/samuraigunn.vpk
pwsh tools/vita3k.ps1 -Tag combate -Segundos 60 -Cada 5 -Pruebas 'warp.txt=rm_title 20 for_canyon;pads.txt=4 0'
```
Perfil aislado en `work/vita3k`. **Los fps de Vita3K no valen como medida de la consola.** Allí vitaGL informa mal de la memoria libre,
y por eso el registro marca `[VMEM-bound]` sin que falte memoria.

## Ciclo en la Vita (pedir antes permiso y turno)
1. `tools/va.sh system snapshot` → IP y `foreground`.
2. `tools/deploy.sh` → sube con nombre único, instala, lanza.
3. Cerrar la app y `tools/baja_log.sh NOMBRE [red]` (nunca leer los registros con el juego abierto). En red, el registro va en `save/red/`.
4. Si se cierra sola: bajar el `ux0:data/psp2core-*.psp2dmp` y `python tools/volcado.py <volcado> build/vita/vsvita`.

Con varias consolas: `VITA=76 tools/deploy.sh` (una configuración por consola en `tools/local.env`).

Antes de publicar: `python tools/privacidad.py build/vita/samuraigunn.vpk <tu usuario>` (el correo de `Quantico` es del autor de la fuente).
