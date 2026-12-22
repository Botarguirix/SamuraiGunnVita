#!/usr/bin/env bash
# Compila vitaGL (github.com/Rinnegatamante/vitaGL, LGPL-3.0, commit ee07531) sin el logo de arranque en work/vitagl.
# Motivo: el primer dibujo espera al hilo del logo y en Vita3K no termina nunca (cuelgue en el primer glClear, 22-12-2026).
# Si work/vitagl no existe hay que clonarla antes (descarga: pedir permiso). motor/CMakeLists.txt la usa si esta.
D=$(cd "$(dirname "$0")/../work/vitagl" && cygpath -m "$PWD")
exec env -u TMP -u TEMP /c/msys64/usr/bin/bash -lc "export VITASDK=/c/vitasdk PATH=/c/vitasdk/bin:\$PATH; cd '$D' && make NO_DEBUG=1 NO_SPLASHSCREEN=1 -j6 > ../vitagl.log 2>&1; ls -la libvitaGL.a"
