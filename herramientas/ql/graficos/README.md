# qlgfx: PNG → gráficos del QL

Programa propio (Python, Pillow + numpy) basado en el conversor de QL_SCUMM (`qlassets/`, formato QLA1, cuantizador con
tramados, QL-PNG/QL-Manual) y en los métodos de QL_XCom (escala con relación de aspecto, tiles isométricos, paquetes con
directorio). Nada de terceros: es código nuestro, no necesita `instalar.sh` salvo para Pillow/numpy (`instalar.sh` crea el venv).

Ficheros: `qlgfx.py` (órdenes), `lab_rooms.py` (de QL_SCUMM: tramados NONE/ORD/ATK/FLOYD en CIELAB y escritor de `.xcf`; único cambio: opción `resample`), `xcfwrite.py` (solo `.ora`; el `.xcf` de `lab_rooms` se comprobó abriéndolo
con GIMP 3.0.4: capas, nombres y visibilidad correctos), `qlassets/` (núcleo QLA1 + cuantizador), `tests/test_graficos.py`.

Flujo: `init` → `importar-zx` → `convertir` → `variantes` → `gimp` → (retoque en GIMP) → `manual-desde-ora` → `codificar` → `paquetes` → `makefile`.
`construir` hace de `convertir` a `paquetes`. Cada orden: `--help`. Configuración y ejemplos en el `assets.json` que genera `init`.

Tramados (sintaxis `lab_rooms`): `NONE`, `ORD[=N|=WxH][:A]`, `ATK[=N]`, `FLOYD[=N]`. Los nombres antiguos (`atkinson`, `floyd-steinberg`, `ordered4`) se aceptan como alias. `encode`/QLA1 sigue siendo `qlassets`.
Lector C (QLA1/QLBD, dibujo con máscara): `herramientas/ql/plantillas/qla1.c/.h`, probado contra la codificación de Python en ambos modos (`tests/test_qla1_c.py`; compila con gcc `-std=c89 -pedantic -Werror`; compilado con qcc y ejecutado en sQLux (`SPEED=1.0`, `IPC_ROM=Hermes2_20_rom`, Minerva 1.98) con máscara en Mode 4 y 8: la pantalla coincide byte a byte con la codificación de Python, salvo el cursor de la consola (`tests/test_qla1_sqlux.sh`, ~1 min). Sin probar en QL real ni con Gold Card).
Prueba: `python3 -I herramientas/ql/graficos/tests/test_graficos.py` (convierte, aspecto 256×192→256×256/512×256, retoque en capa, paquete, Makefile idempotente, plan isométrico).

No probado: GIMP 2.x (solo 3.0.4); abrir el `.xcf` en GIMP *no* se hace por lote en el test. Orden de las capas en `.xcf`: la superior primero (como GIMP).
Para abrir por lote en GIMP 3: `gimp-console -i --batch-interpreter=python-fu-eval -b "..." --quit` (sin `--quit` se queda en segundo plano).
