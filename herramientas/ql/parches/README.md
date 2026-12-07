# parches/

Parches propios sobre el código original de las herramientas. `instalar.sh` aplica `parches/<herramienta>-*.patch` (`git apply`, relativos a la raíz del repo clonado) tras descargar y antes de compilar. **sQLux**: los `sqlux-*.patch` son la rama `profile` de `~/src/sQLux` expresada como parches contra SinclairQL/sQLux `6c54604`; la rama manda. Los parches nuevos de sQLux se proponen al usuario para llevarlos a esa rama (`git -C ~/src/sQLux apply`), y `QL_SQLUX_SRC=~/src/sQLux instalar.sh sqlux` construye directamente desde la rama.

Si algo cambia en un fuente de terceros, se guarda aquí como `<herramienta>-NN-descripcion.patch` con la razón en la cabecera del commit/primera línea; nunca copias del fuente.

| Parche | Sobre | Qué hace |
|---|---|---|
| `sqlux-01-perfil-volcado-teclas.patch` | SinclairQL/sQLux `6c54604` | `SQLUX_DUMP`/`SQLUX_DUMPBASE` + `SIGUSR1` vuelca la pantalla; `SQLUX_KEYS` + `SIGUSR2` pulsa/suelta teclas del QL; `SQLUX_PROF=fichero` perfila ciclos por dirección (el programa escribe en la ROM, direcciones 4-11, para marcar/volcar) |
| `sqlux-02-qsound-log.patch` | idem | `SQLUX_QSLOG=1`: escribe en stderr `QS <registro> <valor>` por cada escritura al AY de la QSound (para probar sonido sin audio) |
| `sqlux-03-raton-guion.patch` | idem | `SQLUX_MOUSE="ms:dx,dy,b;..."`: a esos milisegundos desde el arranque mueve el ratón emulado (QIMSI/QIMI/ICE/THOR) y fija los botones, para probar ratón sin intervención humana (de `QL_Mac/tools/sqlux_qmac.patch`; aplica tras los 01 y 02) |
| `sqlux-04-dump-descarta.patch` | idem (tras 01-03) | `DUMP 0` (escribir 0 en la direccion 5 de la ROM) descarta el perfil acumulado sin escribirlo: permite perfilar solo un tramo (`DUMP 0` antes, `DUMP k` despues) sin inflar el fichero |

Con `SPEED = 1.0` e `IPC_ROM = Hermes2_20_rom` sQLux se considera un QL a velocidad real, con la memoria contenida emulada (las medidas valen para el hardware). QIMI y Pointer Environment: sin probar en este proyecto.
