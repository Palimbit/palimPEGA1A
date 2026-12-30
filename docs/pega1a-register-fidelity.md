# PEGA1A: revisión del contrato de registros

Continuación de los pasos 1–5, sobre el commit
`26d76f70c7a821171594f06630673faa1ff50cce`. El núcleo sigue siendo experimental;
este cambio cierra un defecto concreto, no la fidelidad completa de PEGA1A.

## Corrección documentada

El [manual Amstrad, §1.11.5.4](https://www.seasip.info/AmstradXT/1640tech/section1.html#1.11.5.4)
limita el CRTC compatible MC6845 a los índices `00h–11h`; los índices
superiores no tienen efecto. Sus registros `10h/11h` son de lectura del lápiz.
Las tablas de MDA y Hercules presentan también ese conjunto compatible.

El código anterior permitía escribir `12h–18h` incluso con el bit 6 del
registro extendido activado. Eso modificaba estado EGA desde accesos que en
6845 debían quedar sin efecto. Ahora se mantienen dos límites de acceso:

| Modo | Índices | Escritura |
|---|---|---|
| EGA | `00h–18h` | Contrato EGA existente |
| Compatible 6845 | `00h–11h` | `00h–0Fh`; `10h/11h` son solo lectura |

La corrección conserva el contenido de los registros EGA inaccesibles y
permite escribirlos de nuevo al salir del modo compatible. No reduce memoria,
resoluciones ni funciones históricas.

## Desbloqueo y bancos: qué se sabe

El manual describe un registro de modo extendido de ocho bits en `3DB/3BB`
y dos lecturas sucesivas de `3D8/3B8` antes de escribirlo. Indica escoger los
puertos según el banco de vídeo. No especifica todos los detalles de consumo
de la clave, accesos intermedios, alias físicos o comportamiento del otro banco.

Se revisó la traza completa del arranque caliente guardado: 199.516 accesos de
E/S. Aparecen una escritura cero en `3DB`, una escritura cero en `3BB`, cuatro
escrituras cero en `3DF` y una lectura de `3DF`. No aparece una escritura no
nula al registro extendido. La ROM escribe los dos bancos con un mismo valor
de Misc Output, pero eso **no demuestra que ambos acepten la escritura**.

Esta traza observa al procesador ejecutando la ROM en el modelo FPGA. Sus
respuestas de lectura proceden del propio RTL; no son mediciones independientes
de silicio. Por tanto se conserva la política candidata de desbloqueo y banco,
con su incertidumbre explícita, en lugar de modificarla por analogía con otro
chip o porque un emulador interprete de otra forma la misma ROM.

`3DF` sigue pendiente. El texto del registro de índice gráfico menciona una
vez `3DF`, mientras la descripción del puntero y los nueve registros identifica
`3CF`: aparente errata que no justifica implementar un alias. Los accesos reales
del programa a `3DF` necesitan una explicación propia.

También se adquirió el manual de usuario de [Paradise AutoSwitch EGA](https://drive.google.com/file/d/1VhaOFGQhIsjRe-6AShDoKZTGhb5Dbw9p/view).
Es un escaneo de 37 páginas, con instalación, configuración, utilidad y
conectores. No ofrece la especificación de registros necesaria para cerrar
estas dudas. La asociación con PEGA1A procede de la identificación del
propietario de la tarjeta y queda marcada como inferida; no se trata como un
datasheet del chip ni como el manual de la placa Amstrad.

## Pruebas y procedencia

`sim/pega1a_register_contract_test.cpp` observa **33.412 casos y 889.878
comprobaciones**: ambos bancos y modos, 32 índices, los 256 valores de datos,
aislamiento de registros inválidos, vuelta a EGA, cursor/lápiz, alias del índice
y respuesta retenida. Las pruebas adicionales de clave describen la política
candidata; no convierten esa hipótesis en un hecho de hardware.

La prueba falla en el código anterior por escritura de índice reservado.
Después pasa; un mutante compilado que restaura el límite incorrecto reproduce
el mismo fallo. Pasan también la regresión planar de 3.976.983 comprobaciones,
el vídeo de 6.780.564 comprobaciones/2.774.560 píxeles y el diagnóstico SDRAM
con paridad, NMI y reset caliente de 24.576 ciclos.

Los nuevos ajustes E22/E55, hashes y resultados están en
`evidence/pega1a-register-fidelity-20261025/summary.json`. Son ajustes internos
con puertos virtuales, sin top físico, PLL/PHY, OSD o carga de usuario. E55 es
comparación de recursos. El ajuste MiSTer de la etapa anterior se conserva
como antecedente con fallo de hold, no se presenta como medición de este cambio.

| Dispositivo | LE | Registros | RAM interna | Setup mínimo | Hold mínimo |
|---|---:|---:|---:|---:|---:|
| E22, SiDi | 19.950 | 5.683 | 540.672 bits, 66/66 M9K | +1,703 ns | +0,147 ns |
| E55, comparación | 20.087 | 5.683 | 540.672 bits | +2,564 ns | +0,163 ns |

Tres esquinas internas pasan en ambos dispositivos a 48 MHz, con las
categorías de reloj/puertos sin restricciones a cero. La ocupación completa
de M9K en E22 sigue dejando pendiente la cabida de la plataforma de usuario.

No se repite aquí el arranque completo DOS: su evidencia anterior queda
vinculada a su commit y fuentes exactas. Las pruebas nuevas de este cambio
son las descritas arriba. No se ha programado hardware.

El PDF original, desensamblado local de 40100, análisis de traza y archivo
privado con fuentes/logs se conservan en el registro canónico `pc1640`, con
proveniencia, SHA y distribución local. No entran en Git. El desensamblado es
un análisis estático; no se traduce código de firmware a RTL.

Para repetir el contrato:

```powershell
python tools/run_pc1640_native.py --suite registers --output build/recheck-registers
python tools/run_pc1640_native.py --suite registers --negative legacy-crtc-range --output build/recheck-register-range
```
