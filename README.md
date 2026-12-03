# PEACE MONITOR
**Professional Mastering Analyzer** · VST3 (Windows y macOS) y AU (macOS) · by **Peace Audio Labs**
*Designed by Nacho Peace*

Peace Monitor es un analizador y monitor de mastering transparente: **no modifica el audio** (salvo que actives *Mono* para escuchar la compatibilidad mono). Está pensado para Fender Studio Pro, Studio One y FL Studio, y para cualquier DAW compatible con VST3.

---

## Mediciones

| Área | Qué mide | Norma / detalle |
|---|---|---|
| Loudness | LUFS **Integrated**, **Short-Term** (3 s), **Momentary** (400 ms), máximos, **LRA** | ITU-R BS.1770-4, EBU R128, EBU Tech 3341 / 3342 |
| Nivel | **RMS** L / R / estéreo en **dBFS**, ventana de 300 ms, calibración **AES17** (opcional: modo puro) y medidor **Dynamic** (pico − RMS) | AES17: una senoide a 0 dBFS marca 0 dBFS RMS |
| Picos | **Sample Peak** y **True Peak** (sobremuestreo ×4 hasta 48 kHz, ×2 hasta 96 kHz) y **PLR** | BS.1770-4, Annex 2 |
| Estéreo | **Correlación** global, **correlación en 4 bandas** (Linkwitz-Riley 24 dB/oct), **Stereo Width**, **Mid/Side**, balance L/R, **Vectorscope**, historial de 20 s | Frecuencias de cruce ajustables en *Settings* |
| Espectro | **Spectrum Analyzer** FFT 8192 en tiempo real: L/R, Mid/Side o suma; slope, velocidad, suavizado por octavas, curva de picos y lectura de frecuencia, nota y nivel al pasar el ratón | |
| Tonal | **Tonal Balance** con curvas de referencia por género y resumen por banda | Referencias orientativas |
| Monitor | **Peak Hold**, **alertas de correlación negativa**, **alerta de True Peak**, **Mono**, **Reset Analysis**, reset automático al dar Play | |
| Objetivos | Spotify, Apple Music, YouTube, Amazon Music, TIDAL, Deezer, Podcast, EBU R128, ATSC A/85, Club/CD y **Custom** (LUFS y techo True Peak configurables) | |

Bandas de correlación por defecto: **Low 20–120 Hz · Low Mid 120–500 Hz · High Mid 500 Hz–2 kHz · High 2–20 kHz**.

### Verificación
El motor DSP pasa las pruebas de referencia (en 44.1, 48 y 96 kHz) en cada compilación:
- EBU Tech 3341, casos 1, 2, 3 y 5 (Integrated, Short-Term y Momentary dentro de ±0.1 LU)
- EBU Tech 3342, caso 1 (LRA = 10 LU)
- True Peak de una senoide a fs/4 con fase de 45° (sample peak −3.01 dBFS → true peak 0.0 dBTP)
- Correlación +1 / −1 / 0, width 0 / 100 / 200 %, separación por bandas

---

## Descargar el plugin compilado
Cada vez que se sube código a GitHub, **GitHub Actions** compila el plugin automáticamente:
1. En el repositorio, ve a la pestaña **Actions** → *Build Peace Monitor* → la última ejecución en verde.
2. Al final, en **Artifacts**, descarga `PeaceMonitor-VST3-Windows` o `PeaceMonitor-VST3-macOS`.
3. Sigue [docs/INSTALL.md](docs/INSTALL.md).

Para publicar una versión con descargas fijas, crea un tag: `git tag v1.0.0 && git push origin v1.0.0`. Se creará una *Release* con los dos ZIP.

## Compilar en tu ordenador (opcional)
Requisitos: CMake ≥ 3.22 y Visual Studio 2022 (Windows) o Xcode (macOS). JUCE se descarga solo.
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
# resultado: build/PeaceMonitor_artefacts/Release/VST3/Peace Monitor.vst3
```

## Tu firma manuscrita
La esquina superior derecha muestra *DESIGNED BY Nacho Peace* en tipografía caligráfica. Para usar **tu firma real**, guarda un PNG con fondo transparente (unos 600×160 px, trazo claro) como `Resources/signature.png` y sube el cambio: la compilación lo detecta y lo usa en lugar del texto.

## Estructura
```
Source/dsp/        Motor de medición (C++ puro, sin dependencias, probado en Tests/)
Source/gui/        Interfaz: tema, vistas, paneles y LookAndFeel
Source/References.h  Objetivos por plataforma y curvas por género
Resources/fonts/   Licencias de Barlow y Great Vibes (las fuentes se descargan al compilar)
.github/workflows/ Compilación Windows + macOS (universal arm64/x86_64)
```

## Licencias
- Código de Peace Monitor © Peace Audio Labs
- [JUCE](https://juce.com) se usa como framework. JUCE 8 es de código abierto (AGPLv3) y también tiene licencias comerciales. Antes de **vender o distribuir** el plugin con código cerrado, revisa qué licencia de JUCE te corresponde en juce.com.
- Tipografías Barlow y Great Vibes: SIL Open Font License 1.1 (se descargan del repositorio oficial de Google Fonts al compilar).
- VST es una marca registrada de Steinberg Media Technologies GmbH.
