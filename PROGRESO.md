# Progreso - rediseno de interfaz (v1.1.0)

Rama de trabajo: `interfaz-pro`.

## Que se modifico
- `Source/PluginEditor.*` ahora solo ensambla; la interfaz vive en `Source/Ui/`:
  `Theme.h` (colores/formatos), `Look.*` (controles), `Spectrum.h` (analizador),
  `GraphView.*` (grafica, curvas, puntos), `BandPanel.*` (controles de la banda + medidores).
- Grafica estilo Pro-Q: rejilla cacheada, analizador entrada/salida/side chain con
  inclinacion 4.5 dB/oct, curva por banda, curva suma, puntos numerados con color propio.
- Bandas dinamicas: rombo de rango arrastrable, zona de recorrido, curva punteada del
  rango maximo, relleno de lo que trabaja en vivo, aro de actividad y cifra de GR junto al punto.
- Panel inferior: selector de banda (< >), tipo/canal/pendiente, frecuencia/ganancia/Q,
  umbral/rango/ataque/release, medidor de nivel (con umbral) y de GR.
- Redimensionable con proporcion fija (880 a 1980 px); el tamano se guarda en el proyecto.
- Raton: arrastre relativo, Shift = fino, Ctrl/Cmd+arrastre = Q, Alt+clic = activar/desactivar,
  doble clic en punto = ganancia 0, Supr = borrar, doble clic en perilla = valor por defecto.
- DSP (mismo sonido): coeficientes en cache cuando no cambian, detector solo si la banda
  es dinamica, fase lineal no disena filtros cruzados innecesarios.
- Estado: se guardan tamano, modo del analizador, escala dB y color de banda;
  los proyectos de la v1.0 se cargan igual.

## Que funciona (probado)
- `Tests/Tests.cpp` (ctest): filtros, cache de coeficientes, dinamica (fase minima y lineal),
  latencia, estado v1.0->v1.1, creacion/borrado de la interfaz. Pasan en Linux.
- VST3 compila en Linux (Release, LTO). Capturas en `docs/interfaz.png`.

## Que falta
- Confirmar el resultado de GitHub Actions en Windows (VST3 + instalador).
- Probar en un DAW real en Windows (no es posible desde este entorno).

## Siguiente paso
Revisar la ejecucion de Actions de la rama, instalar el VST3 y probar en el DAW.
