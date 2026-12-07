# parches/

Parches propios sobre el código fuente original de las herramientas externas. `instalar.sh` aplica `parches/<herramienta>-*.patch` (formato `diff -u`, `-p1`, relativo a la raíz de la herramienta) tras descargar y antes de compilar.

Estado: **ninguno**. Con SkoolKit 10.1, ZEsarUX (rev `aa933d5`) y Fuse 1.6 no ha hecho falta parchear nada. Si el agente tiene que modificar el código de una herramienta, lo guarda aquí como `<herramienta>-NN-descripcion.patch` (con una línea de cabecera: qué arregla y por qué) y nunca como copia del fuente.
