# herramientas/zx — kit del analizador de Spectrum

No incluye programas de terceros: los descarga y compila `instalar.sh` la primera vez que se usa el agente en un proyecto, en `tmp/zx/` (borrable).

| Herramienta | Origen | Cómo |
|---|---|---|
| SkoolKit 10.1 | https://skoolkit.ca/ (PyPI `skoolkit`) | venv + pip |
| ZEsarUX | https://github.com/chernandezba/zesarux (rev `aa933d5`) | git clone + `./configure && make` en `src/` |
| Fuse, libspectrum, fuse-utils | https://fuse-emulator.sourceforge.net/ | del sistema (apt); si faltan, descarga y compila |

Uso: `herramientas/zx/instalar.sh && source tmp/zx/env.sh`.
`parches/`: parches propios sobre los fuentes originales (ahora ninguno).
`plantillas/`: scripts y documentos de un proyecto anterior (HeroQuest ZX 128K) como ejemplo de método; se copian a `analisis/<juego>/herramientas/` y se adaptan (nombres `hq_*`, rutas y direcciones son de ese juego).
