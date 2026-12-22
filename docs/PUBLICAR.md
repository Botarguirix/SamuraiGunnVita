# Samurai Gunn para PS Vita · 0.1.1-alpha

Port **no oficial** de *Samurai Gunn* (Steam, App ID 239090, build 870919). El VPK **no trae nada del juego**: necesita los archivos de **tu copia de Steam**. Hecho con ayuda de IA. Sin relación con los autores del juego.

> **Versión de prueba.** Lo marcado con ✅ se vio en dos Vitas reales (PCH-1101, 3.65) con una build anterior. **Este VPK solo se ha probado en el PC y en el emulador Vita3K**.

## Novedades
- **Las espadas ya matan.** En la 0.1.0 los golpes no hacían nada y las partidas no terminaban. Afectaba también a los ninjas de Survival y al selector de mapas.
- Arreglado un cuelgue al empezar una partida de 4 desde el menú.
- Menos espera al entrar en un mapa (sin medir aún en la consola).
- En red, si las consolas dejan de ir iguales, la partida se para y lo dice.

## Estado
| Cosa | Estado |
|---|---|
| Conversión del primer arranque (unos 2 min y medio) | ✅ |
| Menús y combate de 4 (luchadores simulados) a 40 fps, el tope del original | ✅ |
| Partida entre dos consolas por Wi-Fi | ✅ |
| **Partida por ad hoc** | ⬜ sin confirmar |
| Los cuatro modos de principio a fin y el guardado | 🖥️ solo en PC |
| Sonido (nadie lo ha escuchado), mandos 2–4 | ⬜ sin probar |

## ⚠️ Problemas conocidos
- **Ad hoc:** en la prueba, las consolas no recuperaron solas el Wi-Fi. Esta versión intenta arreglarlo, sin confirmar. Si te pasa: cierra el juego y activa el Wi-Fi en Ajustes, o reinicia la consola.
- Pausa al entrar en un mapa (0,3 a 0,7 s medidos en la 0.1.0).

## Instalación
1. Vita con HENkaku/Ensō y `libshacccg.suprx` instalado.
2. Instala `samuraigunn.vpk`.
3. Copia, **sin convertir nada**, de `Steam/steamapps/common/Samurai Gunn/` a `ux0:data/samuraigunn/game/`: `data.win`, `m_vdrums.ogg`, `m_vkoto.ogg`, `m_vrapdrums.ogg`, `m_vshaker.ogg` y `m_vvoice.ogg`.
4. Deja unos 550 MB libres y abre la aplicación.

**Jugar en red:** al abrir la aplicación, mantén **R** (Wi-Fi) o **L** (ad hoc) en todas las consolas. Todas con la misma versión.

SHA-256 de `samuraigunn.vpk`: `00aba8d3dd231837ec768165d3860e0a65acd062fc05d32a8a40bd35603903a7`
