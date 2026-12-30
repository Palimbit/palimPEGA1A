# PEGA1A: atributos monocromos, fuentes y paleta

Revisión sobre `e81fac01f115027f35aea73bfa7b0a8f45052edb`. Estado experimental:
el contrato se contrasta con documentación y simulación, sin observación de
un chip físico. No se reduce la memoria ni se elimina ningún modo para caber.

## Vídeo inverso monocromo

El [manual Amstrad, §1.11.1.2](https://www.seasip.info/AmstradXT/1640tech/section1.html#1.11.1.2)
define los atributos monocromos y la doble función del bit 7: parpadeo o fondo
intensificado en vídeo inverso. El bit 3 no intensifica el primer plano cuando
el carácter es inverso o está en blanco. En EGA, la selección de parpadeo está
en el controlador de atributos; en MDA/Hercules, en el bit 5 del control de modo.

La rama inversa anterior dejaba el fondo en blanco normal y no aplicaba el
ocultamiento por parpadeo. La prueba nueva reproduce ese defecto antes de
corregir. Ahora, con el cursor desactivado en el ensayo:

| Atributo inverso | Parpadeo desactivado | Parpadeo activado |
|---|---|---|
| `70h/78h` | Tinta negra, fondo blanco normal | Igual, sin solicitar parpadeo |
| `F0h/F8h` | Tinta negra, fondo blanco intenso | Tinta negra visible/oculta sobre fondo blanco normal |

Se verifica el índice de color y los tres componentes RGB normalizados.
Se conserva la prioridad que tenía el cursor en la rama inversa. Este ensayo
no resuelve la interacción física cursor/parpadeo, ni el subrayado en su línea
activa. El cambio funcional se limita a la rama inversa; los demás atributos
y los modos gráficos conservan su implementación.

## Selección de fuentes y noveno punto

El [registro de selección de caracteres, §1.11.3.16](https://www.seasip.info/AmstradXT/1640tech/section1.html#1.11.3.16)
incluye una tabla donde atributo 3 a uno selecciona A y a cero selecciona B.
El párrafo precedente lo describe al revés. Se conserva la tabla como contrato
de prueba, señalando la contradicción; no se presenta como una medida de silicio.

Se recorren las 16 combinaciones A/B, con mapas en planos 2 y 3, patrones
distintos y los dos valores del selector de atributo. Cuando A y B coinciden,
se comprueba que el atributo 3 vuelve a actuar como intensidad. No hizo falta
cambiar el RTL de direccionamiento para pasar esta matriz.

Una prueba separada del modo EGA compara caracteres `BFh/C0h/DFh/E0h` con
la extensión del noveno punto activada y desactivada: solo el intervalo
`C0h–DFh` repite el último punto. No se extrapola ese control EGA a los modos
compatibles sin documentación adicional.

## Protección de paleta

El bit 5 extendido protege paleta y overscan. Se amplía el contrato de registros
para ambos bancos: 32 índices y 256 valores, con protección activa/inactiva.
Se comprueba que solo quedan bloqueados los índices `00h–0Fh` y `11h`, que
siguen operativos modo, planos/diagnóstico, panning, índice/fase y desbloqueo.
Este comportamiento ya estaba implementado; aumenta su cobertura.

La máscara exacta del bloqueo de temporización (bit 4) sigue siendo una
hipótesis pendiente y no se ha cambiado. Tampoco cambian las hipótesis de
desbloqueo, bancos, alias, `3DF`, conmutación automática o 132 columnas.

## Pruebas y alcance

- Texto: **58 casos, 24.012 comprobaciones y 8.352 píxeles**. Incluye tabla de
  fuentes, noveno punto y atributos en EGA monocromo, MDA y texto Hercules,
  con ambos planos de fuente y fases de parpadeo visibles/ocultas.
- El reloj de servicio, la memoria de fuentes y las fases 0/16 se suministran
  en la interfaz del renderizador. No se mide aquí la frecuencia de parpadeo
  ni se fuerza un estado interno del chip.
- Registros: **66.180 casos y 1.676.606 comprobaciones**, incluido el contrato
  anterior del CRTC y la nueva matriz de protección de paleta.
- Cuatro controles negativos compilados: inverso anterior, omisión de parpadeo,
  intercambio A/B e ignorar la protección de paleta. Cada uno falla por su causa.
- Regresión IGA: **6.780.564 comprobaciones, 2.774.560 píxeles y 16 imágenes
  idénticas byte a byte** a la revisión anterior. Usa fuentes propias de prueba,
  cargadas por el acceso CPU real de la IGA.
- La prueba de presión usa controlador/modelo SDRAM y dos cuadros EGA350 bajo
  tráfico de sistema. Se conserva el resultado exacto en el resumen.

Se guardan también los intentos fallidos del banco y del entorno: tipos del
modelo C++ al preparar la prueba, un selector de mutación no unívoco y falta
de espacio al compilar cabeceras. Ninguno cuenta como control negativo válido.
La repetición SDRAM usa `VM_PARALLEL_BUILDS=0`, una opción de Make de Verilator
que compila el modelo agregado sin cabeceras precompiladas. Se mantienen RTL,
comprobaciones, configuración y optimización; los comandos exactos quedan
registrados. Solo se retiraron cachés regenerables dentro del build propio.

Fuentes compiladas, hashes, fallos y nuevos ajustes E22/E55 se conservan en
`evidence/pega1a-text-fidelity-20261025/summary.json` y en el archivo privado
del registro `pc1640`. Los ajustes incluyen el controlador SDRAM con puertos
virtuales. No incluyen top físico, PLL/PHY, pines ni plataforma de usuario.
El ajuste MiSTer anterior no se presenta como medición de estas fuentes.

| Dispositivo | LE | Registros | RAM interna | Setup mínimo | Hold mínimo |
|---|---:|---:|---:|---:|---:|
| E22, SiDi | 19.976 | 5.683 | 540.672 bits, 66/66 M9K | +1,628 ns | +0,143 ns |
| E55, comparación | 20.100 | 5.683 | 540.672 bits, 66/260 M9K | +1,316 ns | **−0,847 ns** |

Tres esquinas internas pasan en E22; E55 falla hold y se conserva como tal.
Ambos tienen las categorías de reloj/puertos sin restricciones a cero. La
ocupación completa de M9K en SiDi mantiene pendiente el ajuste de plataforma.

No se ejecuta firmware ni software histórico nuevo en esta revisión. El
arranque DOS permanece ligado a `26d76f7`; la revisión actual se valida con
los bancos descritos. Se mantienen SiDi primero y MiSTer si no cabe la
plataforma completa, sin recortar funciones históricas.

```powershell
python tools/run_pc1640_native.py --suite text --output build/recheck-text
python tools/run_pc1640_native.py --suite text --negative mono-inverse --output build/recheck-inverse
python tools/run_pc1640_native.py --suite text --negative mono-blink --output build/recheck-blink
python tools/run_pc1640_native.py --suite text --negative font-table --output build/recheck-font-table
python tools/run_pc1640_native.py --suite registers --negative palette-lock --output build/recheck-palette
```
