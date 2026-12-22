# Partida en red: ad hoc y Wi-Fi

El juego original solo tiene multijugador local. El port hace creer al juego que hay 2 a 4 mandos conectados, y cada mando es una consola.

**Estado (22-12-2026): Wi-Fi ✅ visto en dos Vitas reales. Ad hoc ⬜: las dos consolas entran en el modo, pero la partida no se ha confirmado.**

## Cómo se usa
1. El mismo VPK y los mismos archivos del juego en todas las consolas.
2. Al abrir la aplicación, mantén pulsado **L** (ad hoc) o **R** (Wi-Fi, todas en la misma red) hasta que salga el aviso.
3. Espera: con 2 o 3 jugadores empieza tras 8 s sin cambios; con 4, enseguida. Si en 90 s no hay nadie, el juego sigue en modo local.
4. En los menús mandan todos los jugadores. Si uno elige QUIT, el juego se cierra en todas las consolas.

Las opciones y estadísticas de la partida en red van aparte (`save/red/`) y empiezan de cero cada vez; las tuyas no se tocan.

## Cómo funciona
| Parte | Diseño |
|---|---|
| Sincronización | Cada consola ejecuta el juego entero; solo viajan los botones (6 bytes por paso y jugador) |
| Retardo | 2 pasos = 50 ms a 40 pasos/s |
| Paquetes perdidos | Cada paquete repite todo lo que el otro no ha confirmado |
| Azar, hora y sonido | La semilla la reparte el anfitrión (el identificador más bajo); la hora y «¿sigue sonando?» se cuentan en pasos |
| Comprobación | Huella del estado cada 40 pasos; si difiere, el registro dice `[red] DESINCRONIZADO` y el paso. La partida se para en todas las consolas y sale un aviso |
| Desconexión | Tras 8 s sin noticias de alguien, aviso y fin de la partida |
| Transporte | UDP, puerto 27990. En ad hoc, el sistema activa la red (`sceNetCheckDialog`) y da la lista de consolas (`sceNetCtlAdhocGetPeerList`) |
| Volver al Wi-Fi | Al terminar se apaga el ad hoc y se espera hasta 30 s a que el Wi-Fi que había vuelva a tener dirección; `boot.txt` dice `wifi recuperado` o `wifi NO vuelve`, y en ese caso sale un aviso (⬜ sin probar en consola) |
| Mezcla | No se unen Vita y PC, ni versiones distintas de `data.win` |

Código: `motor/src/red.cpp` (común) y `redSistema`, `redSala`, `redPrepara` en `motor/src/main_vita.cpp`.

## Pruebas hechas
| Prueba | Resultado |
|---|---|
| PC, 2 copias, 3000 pasos | 60 de 60 huellas iguales |
| PC, 4 copias tirando el 10 % de los paquetes, 3000 pasos | 60 de 60 iguales |
| PC, 2 copias desde el menú (unirse y jugar), 5 % perdido, 4000 pasos | 80 de 80 iguales |
| PC, una copia se va | La otra avisa y termina |
| **Dos Vitas reales por Wi-Fi**, 2500 pasos, encontrándose solas | ✅ Huellas iguales, 40 fps; espera media 0,04 ms (al empezar, 5,2 ms) |
| **Dos Vitas reales por ad hoc** | ⬜ Llamadas del sistema con código 0; sale «se interrumpirá la conexión a Internet, ¿continuar?»; al decir **Sí** dejan el Wi-Fi. No se sabe aún si se encontraron |
| **Dos Vitas reales por Wi-Fi (0.1.2)**, 4 jugadores en `for_canyon`, 4800 pasos | ✅ Huellas iguales, 40 fps; una espera a la otra 4–13 ms de media, dentro de los 25 del paso |
| Una Vita real y Vita3K por Wi-Fi, 2400 pasos | ✅ Huellas iguales |
| Vita3K, dos emuladores por Wi-Fi, más de 1200 pasos | Huellas iguales |
| Vita3K, camino ad hoc | El sistema emulado lo acepta y la partida empieza (con la dirección del otro puesta a mano) |

Fallo encontrado así: en la Vita, el identificador de un shader era una dirección de memoria, distinta en cada consola. Ahora el juego recibe 0, 1, 2…

## Qué falta comprobar en consolas
1. Que al cerrar el juego la consola recupere su Wi-Fi (`redApaga`).
2. Que la lista de consolas llegue y que UDP viaje por ad hoc (**hipótesis**: en el emulador no se ha probado el descubrimiento).
3. Espera por paso real (`[red] … espera media`) con 2, 3 y 4 consolas; si pasa de 25 ms, subir `kRetardo`.
4. Una partida entera sin `DESINCRONIZADO`.
