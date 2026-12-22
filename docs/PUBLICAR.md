# Samurai Gunn para PS Vita · 0.1.0-alpha

Port **no oficial** de *Samurai Gunn* (Steam, App ID 239090, build 870919). El VPK **no trae nada del juego**: necesita los archivos de **tu copia de Steam**. Hecho con ayuda de IA. Sin relación con los autores del juego.

> **Versión de prueba.** Lo marcado con ✅ se vio en dos Vitas reales (PCH-1101, 3.65) con la build anterior. Este VPK añade el apagado del ad hoc al salir y **solo se ha probado en el emulador Vita3K**.

## Estado
| Cosa | Estado |
|---|---|
| Conversión del primer arranque (unos 2 min y medio) | ✅ |
| Menús y combate de 4 (luchadores simulados) a 40 fps, el tope del original | ✅ |
| Partida entre dos consolas por Wi-Fi | ✅ |
| **Partida por ad hoc** | ⬜ sin confirmar |
| Sonido (nadie lo ha escuchado), partida entera, guardado, Survival y demás modos, mandos 2–4 | ⬜ sin probar |

## ⚠️ Problemas conocidos
- **Ad hoc:** en la prueba, las consolas no recuperaron solas el Wi-Fi. Esta versión intenta arreglarlo, sin confirmar. Si te pasa: cierra el juego y activa el Wi-Fi en Ajustes, o reinicia la consola.
- Pausa de 0,3 a 0,7 s al entrar en un mapa.
- En red, si las consolas se desincronizan, solo queda anotado en el registro; no avisa en pantalla.

## Instalación
1. Vita con HENkaku/Ensō y `libshacccg.suprx` instalado.
2. Instala `samuraigunn.vpk`.
3. Copia, **sin convertir nada**, de `Steam/steamapps/common/Samurai Gunn/` a `ux0:data/samuraigunn/game/`: `data.win`, `m_vdrums.ogg`, `m_vkoto.ogg`, `m_vrapdrums.ogg`, `m_vshaker.ogg` y `m_vvoice.ogg`.
4. Deja unos 550 MB libres y abre la aplicación.

**Jugar en red:** al abrir la aplicación, mantén **R** (Wi-Fi) o **L** (ad hoc) en todas las consolas. Todas con la misma versión.

SHA-256 de `samuraigunn.vpk`: `e7673678a5de373341a68de607c94bcf078fca14a9c20078c04824bbed695c35`
