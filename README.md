# Aurora EQ

Ecualizador paramétrico de 8 bandas al estilo de los EQ "modernos" (curva interactiva + analizador de espectro), escrito en C++ con JUCE 8. Genera **VST3**, **AU** (solo en macOS) y una versión **Standalone**.

![captura](screenshot.png)

## Funciones

- 8 bandas, cada una con 7 tipos: Campana, Low Shelf, High Shelf, Low Cut, High Cut, Notch y Band Pass
- Low/High Cut con pendientes de 6, 12, 18, 24, 36 y 48 dB/oct (Butterworth en cascada; el Q agrega resonancia)
- Analizador FFT en tiempo real: la entrada se ve como una línea tenue y la salida como un área rellena, con una inclinación de +4,5 dB/oct
- Parámetros suavizados (sin clics ni zipper noise al automatizar) y biquads en doble precisión
- Todos los parámetros se pueden automatizar desde el DAW y se guardan con el proyecto
- Rango de visualización de ±6, ±12, ±24 o ±30 dB y ventana redimensionable

## Uso de la pantalla

| Acción | Resultado |
|---|---|
| Doble clic en zona vacía | Crea una banda (cerca de 20 Hz crea un Low Cut, por encima de 15 kHz un High Cut) |
| Arrastrar un nodo | Cambia frecuencia y ganancia (con **Shift** el ajuste es fino) |
| Rueda del mouse sobre un nodo | Cambia el Q |
| Clic derecho sobre un nodo | Menú con tipo, pendiente y eliminar |
| Doble clic o Alt+clic sobre un nodo | Elimina la banda |

El panel inferior muestra las perillas de la banda seleccionada.

## Compilar

Hace falta **CMake 3.22 o más nuevo** y un compilador de C++17. JUCE se descarga solo la primera vez que configurás el proyecto.

### Windows (Visual Studio 2022)
```bat
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```
Copiá `build\AuroraEQ_artefacts\Release\VST3\Aurora EQ.vst3` a `C:\Program Files\Common Files\VST3\`.

### macOS (Xcode)
```bash
cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release
```
Copiá el `.vst3` a `~/Library/Audio/Plug-Ins/VST3/` y el `.component` a `~/Library/Audio/Plug-Ins/Components/`.

### Linux
```bash
sudo apt install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### Sin instalar nada: GitHub Actions
Subí la carpeta a un repositorio de GitHub. El workflow `.github/workflows/build.yml` compila Windows y macOS automáticamente, y los plugins aparecen en la pestaña **Actions** como artefactos descargables.

> Si ya tenés JUCE descargado, podés agregar `-DJUCE_DIR=/ruta/a/JUCE` al configurar para no descargarlo de nuevo.

## Estructura del código

```
Source/
  EQDsp.h            Diseño de filtros (RBJ + Butterworth) y biquads. Sin JUCE, fácil de testear.
  PluginProcessor.*  Parámetros, suavizado y procesamiento de audio
  SpectrumFifo.h     Cola sin bloqueos del hilo de audio a la interfaz
  SpectrumAnalyzer.h FFT de 4096 puntos con ventana Hann y suavizado
  EQGraph.*          Pantalla interactiva (rejilla, espectro, curvas, nodos)
  PluginEditor.*     Ventana principal y panel de controles
  Theme.h            Colores y LookAndFeel
```

## Ideas para seguir

- Modo **Mid/Side** o un canal por banda (L/R/M/S)
- **EQ dinámico**: un detector de envolvente por banda que module la ganancia
- **Fase lineal** con convolución FFT (agrega latencia, que se informa con `setLatencySamples`)
- Sobremuestreo (`juce::dsp::Oversampling`) para que las campanas no se deformen cerca de Nyquist
- Presets y A/B
- Ajuste automático de ganancia de salida (auto-gain)

## Licencia

JUCE se distribuye con licencia AGPLv3 o comercial. Para vender el plugin necesitás una licencia comercial de JUCE (es gratuita por debajo de cierto nivel de ingresos; los detalles están en juce.com). El SDK de VST3 se distribuye bajo la licencia MIT.
