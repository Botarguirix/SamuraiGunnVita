# Samurai Gunn para PS Vita · 1.0.1

Port **no oficial** de *Samurai Gunn* (Steam, App ID 239090, build 870919). El VPK **no trae los datos del juego**: necesita los archivos de **tu copia de Steam**. El icono y el LiveArea usan imágenes con arte de *Samurai Gunn*. Hecho con ayuda de IA. Sin relación con los autores del juego.

## Novedades de la 1.0.1
- **Controls:** ya se pueden reasignar los botones del mando. Antes el menú se quedaba esperando y no se podía salir.
- El registro anota cada 10 segundos cuántos sonidos hay sonando, para investigar un fallo de audio (ver problemas conocidos).

## De la 1.0
- **60 imágenes por segundo.** El juego sigue calculando 40 pasos por segundo, como el original; entre medias se dibujan posiciones intermedias (la imagen va hasta unos 25 ms por detrás).
- Los duelos del monte Fuji y de la fortaleza ya no bajan a 48–57.
- Arreglado el sonido que se quedaba pegado después de un combate.
- LiveArea nuevo.

## Estado
✅ = visto en una Vita real (firmware 3.65).

| Cosa | Estado |
|---|---|
| Conversión del primer arranque (2 min y medio a 3) | ✅ (versiones anteriores) |
| Versus con 4 luchadores simulados a 59–60 imágenes por segundo | ✅ |
| Master of the House, Showdown Shogun y Survival a 60 (medido antes de los dos últimos arreglos) | ✅ |
| El sonido pegado tras el combate | ✅ arreglado |
| Reasignar botones en Controls | ✅ |
| Partida entre dos consolas por Wi-Fi, 2 minutos (0.1.2, sin las 60 imágenes) | ✅ |
| Opciones y estadísticas guardadas | ✅ |
| **Partida por ad hoc** | ⬜ sin confirmar |
| Red con las 60 imágenes, mandos reales 2–4 | ⬜ sin probar |

## ⚠️ Problemas conocidos
- **Audio:** alguna vez se ha notado desfasado o se ha quedado mudo tras un rato. No se ha vuelto a ver en la última prueba, pero no se conoce la causa. Si te pasa, se puede adjuntar `ux0:data/samuraigunn/save/vsrunner.log`.
- **Ad hoc:** en una prueba anterior, las consolas no recuperaron solas el Wi-Fi. Si te pasa: cierra el juego y activa el Wi-Fi en Ajustes, o reinicia la consola.
- Puede haber algún tirón suelto al entrar en un mapa. Varios mapas grandes no se han medido en la consola.

## Instalación
1. Vita con HENkaku/Ensō y `libshacccg.suprx` instalado.
2. Instala `samuraigunn.vpk`.
3. Copia, **sin convertir nada**, de `Steam/steamapps/common/Samurai Gunn/` a `ux0:data/samuraigunn/game/`: `data.win`, `m_vdrums.ogg`, `m_vkoto.ogg`, `m_vrapdrums.ogg`, `m_vshaker.ogg` y `m_vvoice.ogg`.
4. Deja unos 550 MB libres y abre la aplicación.

**Jugar en red:** al abrir la aplicación, mantén **R** (Wi-Fi) o **L** (ad hoc) en todas las consolas. Todas con la misma versión.

SHA-256 de `samuraigunn.vpk`: `c452c0931137996c8679fe0e140e7810b166fc0afd8656ae2b134238e0088287`
