# Samurai Gunn para PS Vita · 0.1.2-alpha

Port **no oficial** de *Samurai Gunn* (Steam, App ID 239090, build 870919). El VPK **no trae nada del juego**: necesita los archivos de **tu copia de Steam**. Hecho con ayuda de IA. Sin relación con los autores del juego.

> **Versión de prueba.** Lo marcado con ✅ se vio en Vitas reales (firmware 3.65) con este mismo VPK, salvo que se diga otra cosa, y **con jugadores simulados**: todavía no la ha jugado nadie con sus manos.

## Novedades
- La cámara de final de ronda ya se ve bien. En la 0.1.1 un recuadro tapaba parte de la imagen y el resto se quedaba congelado.
- Los mandos 2 a 4 ya pueden unirse aunque las opciones se guardaran jugando con uno solo.
- Mucha menos espera al entrar en un mapa: 0,05 s en `for_canyon` (antes 0,2–0,4) y 0,5 s en el duelo del monte Fuji (antes casi 5).
- Al salir de una partida ad hoc, el juego espera a que vuelva el Wi-Fi y avisa si no vuelve (sin confirmar en consola).

## Estado
| Cosa | Estado |
|---|---|
| Conversión del primer arranque (2 min y medio a 3) | ✅ |
| Versus, Master of the House, Showdown Shogun y Survival con 4 luchadores simulados, a 40 fps, el tope del original | ✅ (tres de ellos, con la build anterior) |
| Partida entre dos consolas por Wi-Fi, 2 minutos | ✅ |
| Opciones y estadísticas guardadas | ✅ |
| **Partida por ad hoc** | ⬜ sin confirmar |
| Sonido (nadie lo ha escuchado), mandos reales 2–4, partidas con personas | ⬜ sin probar |

## ⚠️ Problemas conocidos
- **Ad hoc:** en una prueba anterior, las consolas no recuperaron solas el Wi-Fi. Si te pasa: cierra el juego y activa el Wi-Fi en Ajustes, o reinicia la consola.
- Tirones sueltos de 30 a 140 ms en combate. Varios mapas grandes no se han medido en la consola.

## Instalación
1. Vita con HENkaku/Ensō y `libshacccg.suprx` instalado.
2. Instala `samuraigunn.vpk`.
3. Copia, **sin convertir nada**, de `Steam/steamapps/common/Samurai Gunn/` a `ux0:data/samuraigunn/game/`: `data.win`, `m_vdrums.ogg`, `m_vkoto.ogg`, `m_vrapdrums.ogg`, `m_vshaker.ogg` y `m_vvoice.ogg`.
4. Deja unos 550 MB libres y abre la aplicación.

**Jugar en red:** al abrir la aplicación, mantén **R** (Wi-Fi) o **L** (ad hoc) en todas las consolas. Todas con la misma versión.

SHA-256 de `samuraigunn.vpk`: `9156d533d961a5808a0ba4b832aa33c95457b8b8daf16409bf0feebef1f09e35`
