# trazas/

* `cobertura.txt`: instrucciones ejecutadas, una por linea `banco direccion_hex` (banco `-1` = memoria fija 0x4000-0xBFFF; `0,1,3,4,6` = banco paginado en 0xC000 en ese instante). Origen: simulador Python puro instruccion a instruccion (`herramientas/sc_sim.py:PySys`), uniones de:
  * `sc_cobertura.py`: titulo + menus + arranque de **las 12 misiones** + seleccionar/mover marino + paneles de iconos + scroll;
  * `sc_bot.py`: bot aleatorio acotado (semilla fija) jugando 160-260 clics en las misiones 1, 3, 5, 8 (evita el icono 8 = abandonar).
* No cubierto (aprox.): turno completo de aliens, cartas de equipo/ordenes, final de mision con victoria, SAVE/LOAD, banco 1 (nunca se pagino en las sesiones).
* `02_codigo/*.ctl` usa esta cobertura para separar codigo (`c`) de datos (`b`); los huecos grandes sin cobertura quedan como `b` ("datos o codigo no cubierto") salvo que las notas manuales los definan.
