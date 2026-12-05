# La Pauta Q1 Dinamico (VST3, Windows)

## Compilar en GitHub (recomendado)
1. Crea un repositorio y sube TODO el contenido de esta carpeta, incluida `.github`.
2. Entra en Actions > "Compilar VST3 Windows" y espera a que quede en verde.
3. Descarga el artefacto `LaPautaQ1-VST3`.
4. Copia la carpeta `La Pauta Q1 Dinamico.vst3` a `C:\Program Files\Common Files\VST3\`.
5. Reescanea los plugins en tu DAW.

## Compilar en tu PC
Visual Studio 2022 (C++), CMake y Git:

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release

## Uso
- Doble clic: banda nueva (sin limite). Arrastrar: frecuencia y ganancia.
- Rueda: Q. Clic derecho sobre el punto: borrar.
- Canal: Estereo, L, R, Mid o Side.
- Dinamica: umbral, rango (negativo recorta, positivo realza), ataque y release.
  Funciona en campana y shelves.
- Side chain: activa "Side chain" en la banda y envia otra pista a la entrada
  sidechain del plugin desde tu DAW.

## Fase lineal
Casilla "Fase lineal" arriba. Anade 2559 muestras de latencia (unos 53 ms a 48 kHz),
que el DAW compensa. Usa mas CPU y es menos precisa en filtros muy estrechos o cortes
en graves. Para grabar o monitorear en vivo, dejala apagada.
Si combinas bandas L/R con bandas Mid/Side, en este modo se aplican primero las L/R.

Los controles de las bandas se guardan con el proyecto, pero no son automatizables
desde el DAW.

JUCE tiene su propia licencia: revisala antes de vender el plugin.
