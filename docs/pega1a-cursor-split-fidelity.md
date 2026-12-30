# PEGA1A: cursor EGA, pantalla partida y subrayado

Revisión experimental sobre `448b3f9a52efa94fd437ac4f7798e5aab371782d`.
Contrato documental y simulación; no hay medidas de una PEGA1A física.
Se mantienen la memoria y todos los modos históricos.

## Dos correcciones del renderizador

El [manual Amstrad, registros de cursor y pantalla partida](https://www.seasip.info/AmstradXT/1640tech/section1.html)
documenta el desplazamiento EGA de cero a tres caracteres mediante los bits
6:5 de CRTC 0Bh. El renderizador ignoraba esos bits. Ahora suma ese valor a la
dirección del cursor en EGA, con aritmética de16 bits. No introduce ese
significado en el CRTC compatible 6845. Se comprueban ambos bancos EGA,
los modos compatibles, dirección sin/con desbordamiento, apagado y fases
externas de cursor. Los límites verticales y la cadencia física de parpadeo
no se cualifican; se elige una fila interior del cursor.

La prueba con origen distinto de cero descubrió otro defecto: el comparador
de pantalla partida usaba CRTC 17h en lugar de18h. El bit alto de Overflow
ya era correcto. Se corrige el índice; el reinicio del origen y de la fila
de fuente se comprueba a ambos lados del corte. El convenio de corte en la
línea siguiente al valor comparado sigue pendiente de contraste físico.
No se cambian los demás significados todavía provisionales de CRTC 17h.

## Cobertura y controles

El banco de texto recorre9.942 casos, 4.275.060 comprobaciones y 1.431.648 píxeles:
58 casos anteriores, 160 de cursor, 8.192 de subrayado y 1.532 de pantalla partida.
Para subrayado se cruzan32 ubicaciones con 32 filas, 16 atributos documentados,
planos 2/3 y selección/fase de parpadeo; un glifo vacío propio aísla la línea.
Incluye bits altos del registro de subrayado, sin efecto. El RTL de subrayado
no necesitó cambios. No se extrapola esta matriz a la interacción con cursor
ni al subrayado fijo del modo6845.

La matriz de pantalla partida usa los 512 valores del comparador, las líneas
anterior/igual/siguiente que admite el renderizador, un origen no nulo y
CRTC 17h independiente. Comprueba direcciones de memoria y fila de fuente.
Cuatro controles negativos compilados restauran los dos defectos o alteran
el subrayado: cursor, comparador en banco de texto, subrayado y comparador en
la IGA completa. Cada fallo debe corresponder a su causa concreta.

Se añaden dos cuadros IGA completos, programados por su interfaz de E/S:
gráficos 640×350 con corte 260/origen 80 y texto con corte 133/origen 40.
La prueba IGA pasa 7.717.530 comprobaciones y 3.222.560 píxeles. Sus 16 imágenes
anteriores son idénticas byte a byte; se conservan las dos imágenes nuevas.
La prueba con controlador y modelo SDRAM pasa 727.796 comprobaciones,
448.001 píxeles activos y 125.951 escrituras; separación máxima de refresco 347 ciclos.
Usa un diagnóstico 8086 propio, sin firmware histórico. La opción nueva
`--aggregate` hace reproducible la compilación sin cabeceras precompiladas
empleada ayer, manteniendo RTL y optimización.

Se conservan todos los intentos: los primeros fallos de dirección descubren
el registro incorrecto; la primera matriz hasta 511 tenía un total de cuadro 366
y envolvía la línea 366 a cero. Se corrige ese parámetro del banco a 1024.
Un primer mutante de comparador falló por dirección antes de la condición
esperada de fila; no se cuenta como control cualificado hasta repetir con
su diagnóstico específico. Fuentes y resultados exactos quedan en el resumen.

## Ajuste y límites

El ajuste E22 actual usa **19.970 LE, 5.683 registros y 66/66 M9K**.
Pasan las tres esquinas internas a 48 MHz, con setup mínimo +1,777 ns y hold
mínimo +0,109 ns. La comparación E55 **pasa** sus tiempos internos; se conserva el resultado completo. Son ajustes
con puertos virtuales del core y controlador SDRAM, sin top físico,PLL/PHY,
pines,OSD ni transporte. No prueban la cabida de la plataforma completa.
MiSTer no se vuelve a medir en esta revisión. Se mantiene SiDi primero y
MiSTer si la plataforma completa supera sus recursos, sin quitar funciones.

El arranque DOS histórico sigue ligado a 26d76f7. No se repite ni se presenta
como validación del código actual. Siguen pendientes bancos/desbloqueo,
protección de tiempos, ColorDontCare, alias físicos, 3DF/autoswitch, 132 columnas,
PAL y temporización, parpadeo compatible 6845 y plataforma física.

```powershell
python tools/run_pc1640_native.py --suite text --output build/recheck-cursor-text
python tools/run_pc1640_native.py --suite text --negative cursor-skew --output build/recheck-cursor-negative
python tools/run_pc1640_native.py --suite text --negative line-compare --output build/recheck-split-negative
python tools/run_pc1640_native.py --suite text --negative underline-row --output build/recheck-underline-negative
python tools/run_pc1640_native.py --suite video --output build/recheck-split-raster
python tools/run_pc1640_native.py --suite video --negative line-compare-raster --output build/recheck-split-raster-negative
python tools/run_pc1640_native.py --suite sdram --sdram-test pressure --aggregate --output build/recheck-cursor-sdram
```

| Dispositivo | LE | Registros | M9K | Setup mínimo | Hold mínimo |
|---|---:|---:|---:|---:|---:|
| EP4CE22F17C8 | 19,970 | 5,683 | 66/66 | +1.777 ns | +0.109 ns |
| EP4CE55F23C8 | 20,121 | 5,683 | 66/260 | +1.634 ns | +0.146 ns |

Los informes conservan todas las esquinas, avisos y categorías sin restricciones.
