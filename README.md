# PANDA 86: vocal strip "todo en uno" (prototipo 0.1)

C++17 + JUCE 8. Formatos: VST3 y Standalone (AU si se compila en macOS).

## Estructura
    CMakeLists.txt
    Source/
      PluginProcessor.{h,cpp}   parámetros, estado, audio, aplicación de AUTO-DRIFT
      Engine.h                  cadena en serie
      dsp/Biquad.h              filtros
      dsp/PitchCorrector.h      detector YIN + desplazador síncrono con el periodo
      dsp/ToneShaper.h          paso alto, anti-barro dinámico, presencia, aire, excitador
      dsp/Chorus.h              chorus estéreo con anchura M/S
      dsp/DuckingReverb.h       reverb (juce::Reverb) con pre-delay y ducking
      dsp/Dynamics.h            compresor "óptico" y limitador de seguridad
      dsp/AutoDrift.h           análisis de 5 s
      ui/                       tablero retro, relojes, tacómetro
    Tests/DspTests.cpp          pruebas de la cadena sin DAW
    Assets/                     fuente Orbitron (SIL OFL)
    .github/workflows/          compilación Windows en GitHub Actions

## Compilar en Windows
Requisitos: Visual Studio 2022 (carga "Desarrollo para el escritorio con C++"), CMake 3.22+, Git.

    cmake -B build
    cmake --build build --config Release

Copia `build\Panda86_artefacts\Release\VST3\PANDA 86.vst3` (la carpeta entera) a
`C:\Program Files\Common Files\VST3\`. En FL Studio: Options > Manage plugins > Find installed plugins.

Sin instalar nada: sube el proyecto a un repositorio de GitHub y descarga el artefacto
"PANDA86-VST3-Windows" desde la pestaña Actions.

## Uso
1. Insértalo en el canal de la voz. Elige tonalidad y escala.
2. Dale play en la parte cantada y pulsa AUTO-DRIFT (escucha 5 s de audio).
3. Retoca con los relojes. Doble clic devuelve un control a su valor inicial.

## Límites del prototipo
- Autotune solo para señal monofónica (una voz o un instrumento sin acordes), sin corrección de formantes.
- Latencia aproximada de 9 ms, informada al DAW.
- El excitador no usa sobremuestreo.
- AUTO-DRIFT usa reglas heurísticas (niveles y bandas), no un modelo entrenado. No detecta la tonalidad.

## Licencias
JUCE 8 tiene doble licencia (AGPLv3 o comercial, con nivel gratuito bajo cierto límite de ingresos):
revísala antes de distribuir. Proyecto sin relación con Toyota ni con Initial D; no uses sus marcas al publicarlo.
