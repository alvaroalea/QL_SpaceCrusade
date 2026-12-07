100 REMark Space Crusade QL - boot (LRUN flp1_boot / LRUN win1_boot)
110 REMark El idioma y el raton se eligen en los menus del juego; si L$ y/o M$ ya estan definidas, no los pregunta.
120 D$ = "flp1_" : F = 0
130 WHEN ERRor
140   F = 0
150   CONTINUE
160 END WHEN
170 F = 1 : OPEN_IN #9, "flp1_spacecrusade" : IF F : CLOSE #9
180 IF NOT F
190   F = 1 : OPEN_IN #9, "win1_spacecrusade" : IF F : CLOSE #9 : D$ = "win1_"
200 END IF
210 WHEN ERRor
220 END WHEN
230 EXEC_W D$ & "spacecrusade"
240 MODE 4
