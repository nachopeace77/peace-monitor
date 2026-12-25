// Peace Monitor - Peace Audio Labs
// Interface language (English / Spanish).
// The interface is written in English; tr() returns the Spanish text when Spanish is selected.
// Only plain C++ statics live here (an int and a std::unordered_map): nothing that owns
// JUCE or OS resources, so nothing can hang when the plugin is unloaded.
#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <string>
#include <unordered_map>

namespace lang
{
enum Language { english = 0, spanish = 1 };

inline std::atomic<int>& current() noexcept   { static std::atomic<int> v { -1 }; return v; }   // -1 = not chosen yet
inline std::atomic<int>& changeCount() noexcept { static std::atomic<int> v { 0 }; return v; }

inline bool isChosen() noexcept  { return current().load() >= 0; }
inline bool isSpanish() noexcept { return current().load() == spanish; }

inline void set (int language) noexcept
{
    if (current().exchange (language) != language)
        ++changeCount();
}

/** Language of the operating system (used the first time, before the user chooses). */
inline int systemLanguage()
{
    const auto l = juce::SystemStats::getUserLanguage().toLowerCase();
    return l.startsWith ("es") ? spanish : english;
}

struct Entry { const char* en; const char* es; };

inline constexpr Entry kTable[] = {
    // ---- header / tabs
    { "MAIN", "PRINCIPAL" },
    { "SPECTRUM", "ESPECTRO" },
    { "TONAL BALANCE", "BALANCE TONAL" },
    { "STEREO", "EST\303\211REO" },
    { "SETTINGS", "AJUSTES" },
    { "Settings", "Ajustes" },
    { "PROFESSIONAL MASTERING ANALYZER", "ANALIZADOR PROFESIONAL DE MASTERING" },
    { "DESIGNED BY", "DISE\303\221ADO POR" },
    { "VERSION", "VERSI\303\223N" },

    // ---- monitor control / reset
    { "RESET ANALYSIS", "REINICIAR AN\303\201LISIS" },
    { "Clears all loudness, peak, correlation and tonal measurements", "Borra todas las mediciones de loudness, picos, correlaci\303\263n y balance tonal" },
    { "Monitor Control", "Control de monitoreo" },
    { "TARGET", "TARGET" },   // footer switch: same word as the Target box of the meters
    { "Target", "Objetivo" },
    { "Loudness Target", "Objetivo de loudness" },
    { "True Peak Limit", "L\303\255mite de True Peak" },
    { "RMS Target", "Objetivo RMS" },
    { "RMS target, same calibration as the RMS meter (gold line on the meter)", "Objetivo RMS, con la misma calibraci\303\263n del medidor RMS (l\303\255nea dorada en el medidor)" },
    { "Loudness target and true-peak ceiling of the delivery platform", "Objetivo de loudness y techo de true peak de la plataforma de destino" },

    // ---- footer
    { "Sums the output to mono to check mono compatibility (metering is unaffected)", "Suma la salida a mono para comprobar la compatibilidad mono (la medici\303\263n no cambia)" },
    { "On: peak markers hold the maximum until Reset. Off: markers fall back after 2 s", "Encendido: los marcadores de pico retienen el m\303\241ximo hasta Reiniciar. Apagado: bajan despu\303\251s de 2 s" },
    { "About Peace Monitor", "Acerca de Peace Monitor" },
    { "TRUE PEAK OVER LIMIT", "TRUE PEAK SOBRE EL L\303\215MITE" },
    { "PHASE ALERT", "ALERTA DE FASE" },
    { "NEGATIVE CORRELATION", "CORRELACI\303\223N NEGATIVA" },
    { "DIGITAL CLIP", "CLIP DIGITAL" },
    { "NEW VERSION", "NUEVA VERSI\303\223N" },
    { "AVAILABLE", "DISPONIBLE" },
    { "DOWNLOAD", "DESCARGAR" },
    { "MASTERING REFERENCE", "REFERENCIA DE MASTERING" },

    // ---- bands
    { "LOW", "GRAVES" },
    { "LOW MID", "MEDIOS BAJOS" },
    { "HIGH MID", "MEDIOS ALTOS" },
    { "HIGH", "AGUDOS" },
    { "BASS", "GRAVES" },
    { "LO-MID", "MED-BAJ" },
    { "HI-MID", "MED-ALT" },

    // ---- about overlay
    { "Loudness per ITU-R BS.1770-4 and EBU R128 (Tech 3341 / 3342).\n"
      "True peak with 4x oversampling (2x at 88.2/96 kHz).\n"
      "Transparent analysis: the audio is never modified unless Mono is on.",
      "Loudness seg\303\272n ITU-R BS.1770-4 y EBU R128 (Tech 3341 / 3342).\n"
      "True peak con sobremuestreo 4x (2x a 88.2/96 kHz).\n"
      "An\303\241lisis transparente: el audio nunca se modifica, salvo con Mono activado." },
    { "Click anywhere to close", "Haz clic en cualquier lugar para cerrar" },

    // ---- meters
    { "INTEGRATED", "INTEGRADO" },
    { "SHORT-TERM", "CORTO PLAZO" },
    { "MOMENTARY", "MOMENT\303\201NEO" },
    { "MAX L / R", "M\303\201X L / R" },
    { "MAX", "M\303\201X" },
    { "TARGET", "OBJETIVO" },
    { "LIMIT", "L\303\215MITE" },
    { "DYN", "DIN" },

    // ---- stereo
    { "Stereo Vectorscope", "Vectorscopio est\303\251reo" },
    { "Balance", "Balance" },
    { "Width", "Ancho" },
    { "Correlation", "Correlaci\303\263n" },
    { "4-Band Correlation", "Correlaci\303\263n en 4 bandas" },
    { "Stereo Image", "Imagen est\303\251reo" },
    { "Min", "M\303\255n" },
    { "Stereo Width", "Ancho est\303\251reo" },
    { "Correlation & Width History", "Historial de correlaci\303\263n y ancho" },
    { "WIDTH", "ANCHO" },
    { "CORRELATION", "CORRELACI\303\223N" },
    { "now", "ahora" },

    // ---- spectrum / tonal
    { "Spectrum Analyzer", "Analizador de espectro" },
    { "SUM", "SUMA" },
    { "Tonal Balance", "Balance tonal" },
    { "Waiting for audio...", "Esperando audio..." },
    { "Genre reference curve for the tonal balance", "Curva de referencia del g\303\251nero para el balance tonal" },
    { "Display", "Visualizaci\303\263n" },
    { "Channels", "Canales" },
    { "Speed", "Velocidad" },
    { "Smoothing", "Suavizado" },
    { "Slope", "Pendiente" },
    { "Slope tilts the display around 1 kHz.\n4.5 dB/oct makes a typical master look flat.",
      "La pendiente inclina la vista en 1 kHz.\nCon 4.5 dB/oct un master t\303\255pico\nse ve plano." },
    { "Hover the graph to read frequency, note and level.", "Pasa el mouse sobre el gr\303\241fico para ver frecuencia, nota y nivel." },
    { "Double-click to clear the dashed peak curve.", "Doble clic para borrar la curva de picos punteada." },
    { "Balance Summary", "Resumen del balance" },
    { "Reference", "Referencia" },
    { "Bass", "Graves" },
    { "Low Mid", "Medios bajos" },
    { "High Mid", "Medios altos" },
    { "High", "Agudos" },
    { "IN RANGE", "EN RANGO" },
    { "TOO MUCH", "DEMASIADO" },
    { "TOO LITTLE", "MUY POCO" },
    { "Typical loudness for this style", "Loudness t\303\255pico de este estilo" },
    { "Integrated", "Integrado" },
    { "Loudness range", "Rango de loudness" },
    { "Your mix:", "Tu mezcla:" },
    { "Reference curves and loudness ranges are approximate guides taken from typical commercial releases. "
      "Trust your ears and your references.",
      "Las curvas de referencia y los rangos de loudness son gu\303\255as aproximadas tomadas de lanzamientos comerciales t\303\255picos. "
      "Conf\303\255a en tus o\303\255dos y en tus referencias." },

    // ---- parameter choices
    { "Left / Right", "Izquierda / Derecha" },
    { "Stereo Sum", "Suma est\303\251reo" },
    { "Fast", "R\303\241pido" },
    { "Medium", "Medio" },
    { "Slow", "Lento" },
    { "Off", "Apagado" },
    { "1/12 Octave", "1/12 de octava" },
    { "1/6 Octave", "1/6 de octava" },
    { "1/3 Octave", "1/3 de octava" },
    { "AES17 (sine = peak)", "AES17 (seno = pico)" },
    { "Pure (no compensation)", "Puro (sin compensaci\303\263n)" },
    { "Fast (10 / s)", "R\303\241pido (10 / s)" },
    { "Slow (2 / s)", "Lento (2 / s)" },
    { "Classic (analog / bx style)", "Cl\303\241sico (anal\303\263gico / estilo bx)" },
    { "Energy (Pearson)", "Energ\303\255a (Pearson)" },
    { "Custom", "Personalizado" },
    { "EBU R128 Broadcast", "EBU R128 Broadcast (TV)" },
    { "EDM / Electronic", "EDM / Electr\303\263nica" },
    { "Acoustic / Jazz", "Ac\303\272stico / Jazz" },
    { "Orchestral / Film", "Orquestal / Cine" },

    // ---- settings
    { "4-Band Correlation Crossovers", "Crossovers de correlaci\303\263n (4 bandas)" },
    { "Loudness Targets", "Objetivos de loudness" },
    { "Spectrum & Tonal Balance", "Espectro y balance tonal" },
    { "Stereo & Monitoring", "Est\303\251reo y monitoreo" },
    { "Low  |  Low Mid", "Graves  |  Medios bajos" },
    { "Low Mid  |  High Mid", "M. bajos  |  M. altos" },
    { "High Mid  |  High", "Medios altos  |  Agudos" },
    { "Restore Default Crossovers", "Restaurar crossovers de f\303\241brica" },
    { "Default bands: 20-120 Hz, 120-500 Hz,\n500 Hz-2 kHz and 2-20 kHz (Linkwitz-Riley 24 dB/oct).",
      "Bandas de f\303\241brica: 20-120 Hz, 120-500 Hz,\n500 Hz-2 kHz y 2-20 kHz (Linkwitz-Riley 24 dB/oct)." },
    { "Platform / Target", "Plataforma / objetivo" },
    { "Custom Target", "Objetivo personal." },
    { "Custom TP Limit", "L\303\255mite TP personal." },
    { "Reset on Play", "Reiniciar al reproducir" },
    { "Number Refresh", "Refresco de n\303\272meros" },
    { "Custom values apply when the target is set to \"Custom\".", "Los valores personales se usan cuando el objetivo es \"Personalizado\"." },
    { "Genre Reference", "Referencia de g\303\251nero" },
    { "Phase Alert Below", "Alerta de fase bajo" },
    { "Scope Auto Gain", "Ganancia auto. scope" },
    { "Mono Monitoring", "Monitoreo en mono" },
    { "RMS Calibration", "Calibraci\303\263n RMS" },
    { "Correlation Mode", "Modo de correlaci\303\263n" },
    { "RMS Meter Scale", "Escala del medidor RMS" },
    { "Target Lines", "L\303\255neas de objetivo" },
    { "Shows or hides the gold target / limit line of every meter (LUFS, RMS and True Peak)", "Muestra u oculta la l\303\255nea dorada de objetivo / l\303\255mite de todos los medidores (LUFS, RMS y True Peak)" },
    { "Meter scale: 0 to -24 dB or 0 to -48 dB", "Escala del medidor: 0 a -24 dB o 0 a -48 dB" },
    { "Target: shows or hides the gold target line inside the meter", "Target: muestra u oculta la l\303\255nea dorada del objetivo dentro del medidor" },
    { "Limit: shows or hides the gold true peak limit line inside the meter", "Limit: muestra u oculta la l\303\255nea dorada del l\303\255mite de true peak dentro del medidor" },
    { "Hold: peak markers hold the maximum until Reset. Off: they fall back after 2 s", "Hold: las marcas de pico retienen el m\303\241ximo hasta reiniciar. Apagado: bajan despu\303\251s de 2 s" },
    { "INT", "INT" },
    { "SHORT", "CORTO" },
    { "MOM", "MOM" },
    { "Float: the dynamic band floats between peak and RMS. Off: it hangs from 0 dB", "Float: la franja de din\303\241mica flota entre el pico y el RMS. Apagado: cuelga desde 0 dB" },
    { "0 to -24 dB", "0 a -24 dB" },
    { "0 to -48 dB", "0 a -48 dB" },
    { "RMS meter scale: 0 to -24 dB or 0 to -48 dB", "Escala del medidor RMS: 0 a -24 dB o 0 a -48 dB" },
    { "Loudness: ITU-R BS.1770-4 K-weighting and gating, EBU R128 momentary (400 ms), short-term (3 s), "
      "integrated and loudness range (EBU Tech 3342).\n"
      "Peaks: sample peak and true peak (4x oversampling up to 48 kHz, 2x up to 96 kHz).\n"
      "RMS: 300 ms window in dBFS, AES17 calibration (a sine reads its peak value) + Dynamic (peak - RMS).\n"
      "Stereo: correlation, 4-band correlation, width, mid/side and vectorscope.",
      "Loudness: ponderaci\303\263n K y gating ITU-R BS.1770-4, EBU R128 moment\303\241neo (400 ms), corto plazo (3 s), "
      "integrado y rango de loudness (EBU Tech 3342).\n"
      "Picos: sample peak y true peak (sobremuestreo 4x hasta 48 kHz, 2x hasta 96 kHz).\n"
      "RMS: ventana de 300 ms en dBFS, calibraci\303\263n AES17 (un seno marca su valor de pico) + Dynamic (pico - RMS).\n"
      "Est\303\251reo: correlaci\303\263n, correlaci\303\263n en 4 bandas, ancho, mid/side y vectorscopio." },
    // ---- insight panels
    { "Loudness History", "Historial de loudness" },
    { "Punch & Dynamics", "Pegada y din\303\241mica" },
    { "Peaks & Clips", "Picos y clips" },
    { "VU Meter", "V\303\272metro" },
    { "Vectorscope", "Vectorscopio" },
    { "Close the vectorscope", "Cerrar el vectorscopio" },
    { "Show the vectorscope here again", "Volver a mostrar el vectorscopio aqu\303\255" },
    { "Click to change the 0 VU calibration", "Clic para cambiar la calibraci\303\263n de 0 VU" },
    { "Short-term", "Corto plazo" },
    { "Momentary", "Moment\303\241neo" },
    { "PSR  (peak / short-term)", "PSR  (pico / corto plazo)" },
    { "Squashed", "Aplastado" },
    { "Loud", "Fuerte" },
    { "Punchy", "Con pegada" },
    { "Very dynamic", "Muy din\303\241mico" },
    { "PLR  (whole song)", "PLR  (toda la canci\303\263n)" },
    { "Dynamic L / R", "Din\303\241mica L / R" },
    { "True peak overs", "Excesos de true peak" },
    { "Digital clips", "Clips digitales" },
    { "Max true peak", "True peak m\303\241ximo" },
    { "Limit", "L\303\255mite" },
    { "Last over at", "\303\232ltimo exceso en" },
    { "Time analysed", "Tiempo analizado" },
    // ---- tutorial
    { "Show only this meter (large)", "Mostrar solo este medidor (grande)" },
    { "Back to the full view", "Volver a la vista completa" },
    { "FULL VIEW", "VISTA COMPLETA" },
    { "RESET", "REINICIAR" },
    { "Show in this panel", "Mostrar en este panel" },
    { "Click to choose what this panel shows", "Haz clic para elegir qu\303\251 muestra este panel" },
    { "Panels you can switch", "Paneles intercambiables" },
    { "Click the title of either of these two panels (the small gold arrow) to choose what it shows. Your choice is saved with the project.", "Haz clic en el t\303\255tulo de cualquiera de estos dos paneles (la flechita dorada) para elegir qu\303\251 muestra. Tu elecci\303\263n se guarda con el proyecto." },
    { "What each panel shows", "Qu\303\251 muestra cada panel" },
    { "Tonal Balance and Monitor Control as you just saw. Loudness History: the loudness of the last 3 minutes. Punch & Dynamics: tells you if the master is squashed or punchy. Peaks & Clips: counts the true peak overs and clips.", "Balance tonal y Control de monitoreo, como acabas de ver. Historial de loudness: el loudness de los \303\272ltimos 3 minutos. Pegada y din\303\241mica: te dice si el master est\303\241 aplastado o con pegada. Picos y clips: cuenta los excesos de true peak y los clips." },
    { "Back", "Atr\303\241s" },
    { "Next", "Siguiente" },
    { "Skip tour", "Saltar" },
    { "Start", "Empezar" },
    { "Quick tour", "Recorrido r\303\241pido" },
    { "View Tutorial", "Ver tutorial" },
    { "Welcome to Peace Monitor", "Bienvenido a Peace Monitor" },
    { "This short tour shows what each part of the plugin does. You can skip it at any time and open it again from Settings.", "Este recorrido corto te muestra para qu\303\251 sirve cada parte del plugin. Puedes saltarlo cuando quieras y volver a verlo desde Ajustes." },
    { "Pages", "P\303\241ginas" },
    { "Switch between the Main view, the big Spectrum, Tonal Balance, Stereo and Settings.", "Cambia entre la vista Principal, el Espectro grande, el Balance tonal, Est\303\251reo y Ajustes." },
    { "Loudness (LUFS)", "Loudness (LUFS)" },
    { "Integrated: the loudness of the whole song (what the streaming platforms measure). Short-term: the last 3 seconds. Momentary: the last 0.4 seconds. The gold line is your target.", "Integrado: el loudness de toda la canci\303\263n (lo que miden las plataformas de streaming). Corto plazo: los \303\272ltimos 3 segundos. Moment\303\241neo: los \303\272ltimos 0.4 segundos. La l\303\255nea dorada es tu objetivo." },
    { "RMS and Dynamic", "RMS y din\303\241mica" },
    { "RMS level of the left and right side (AES17, like bx_meter). The gold columns in the middle show the dynamic (peak minus RMS): long columns mean punch, very short columns mean a very compressed master. The gold line is your RMS target.", "Nivel RMS del lado izquierdo y derecho (AES17, como el bx_meter). Las columnas doradas del centro muestran la din\303\241mica (pico menos RMS): columnas largas significan pegada; columnas muy cortas, un master muy comprimido. La l\303\255nea dorada es tu objetivo RMS." },
    { "The real peak level, including the peaks between samples. If it goes over the limit of your platform the number turns red and a warning appears at the bottom.", "El nivel de pico real, incluidos los picos entre muestras. Si pasa el l\303\255mite de tu plataforma, el n\303\272mero se pone rojo y aparece un aviso abajo." },
    { "Vectorscope, balance and correlation", "Vectorscopio, balance y correlaci\303\263n" },
    { "The cloud shows the stereo image. Balance tells you if one side is louder. Correlation close to +1 is safe in mono; below 0 means phase problems.", "La nube muestra la imagen est\303\251reo. El balance te dice si un lado suena m\303\241s fuerte. Una correlaci\303\263n cerca de +1 es segura en mono; por debajo de 0 hay problemas de fase." },
    { "4-band correlation", "Correlaci\303\263n en 4 bandas" },
    { "Correlation of each frequency band. The lows should stay close to +1 so the bass stays solid in mono.", "La correlaci\303\263n de cada banda de frecuencias. Los graves deben quedarse cerca de +1 para que el bajo se mantenga firme en mono." },
    { "Spectrum", "Espectro" },
    { "Frequency content of your mix. Hover the graph to read frequency, note and level. The Spectrum page has a bigger view and its settings.", "El contenido de frecuencias de tu mezcla. Pasa el mouse sobre el gr\303\241fico para ver frecuencia, nota y nivel. La p\303\241gina Espectro tiene una vista m\303\241s grande y sus ajustes." },
    { "Tonal balance", "Balance tonal" },
    { "Compares your mix with the chosen genre. The grey band is the typical range; arrows mark the bands with too much or too little energy.", "Compara tu mezcla con el g\303\251nero elegido. La franja gris es el rango t\303\255pico; las flechas marcan las bandas con demasiada o muy poca energ\303\255a." },
    { "Monitor control", "Control de monitoreo" },
    { "Choose the platform: it sets the loudness target and the true peak limit. RMS target is your own RMS goal; the gold text shows the RMS your mix needs to reach the platform loudness. Reset Analysis clears every measurement.", "Elige la plataforma: define el objetivo de loudness y el l\303\255mite de true peak. El objetivo RMS es tu propia meta de RMS; el texto dorado muestra el RMS que necesita tu mezcla para llegar al loudness de la plataforma. Reiniciar an\303\241lisis borra todas las mediciones." },
    { "Mono, Peak Hold and About", "Mono, Peak Hold e informaci\303\263n" },
    { "Mono sums the output to check mono compatibility (only what you hear changes, never the meters). Peak Hold keeps the highest peaks until Reset. The i button shows information about Peace Monitor.", "Mono suma la salida para comprobar la compatibilidad mono (solo cambia lo que escuchas, nunca los medidores). Peak Hold retiene los picos m\303\241s altos hasta Reiniciar. El bot\303\263n i muestra informaci\303\263n de Peace Monitor." },
    { "Language, crossovers, targets, display options, updates and this tutorial live here. Enjoy your mastering!", "Aqu\303\255 est\303\241n el idioma, los crossovers, los objetivos, las opciones de visualizaci\303\263n, las actualizaciones y este tutorial. \302\241Disfruta tu mastering!" },
    { "Check for updates", "Buscar actualizaciones" },
    { "Check Now", "Buscar ahora" },
    { "Checking for updates...", "Buscando actualizaciones..." },
    { "Could not check for updates (offline?).", "No se pudo comprobar (\302\277sin conexi\303\263n?)." },
    { "Automatic update check is off.", "B\303\272squeda autom\303\241tica desactivada." },
    { "Up to date", "Al d\303\255a" },
    { "New version", "Nueva versi\303\263n" },
    { "available", "disponible" },
    { "version", "versi\303\263n" },
};

inline juce::String upperAccents (const juce::String& s)
{
    auto u = s.toUpperCase();
    static constexpr const char* pairs[][2] = {
        { "\xc3\xa1", "\xc3\x81" }, { "\xc3\xa9", "\xc3\x89" }, { "\xc3\xad", "\xc3\x8d" },
        { "\xc3\xb3", "\xc3\x93" }, { "\xc3\xba", "\xc3\x9a" }, { "\xc3\xb1", "\xc3\x91" },
        { "\xc3\xbc", "\xc3\x9c" } };
    for (auto& p : pairs)
        u = u.replace (juce::String (juce::CharPointer_UTF8 (p[0])), juce::String (juce::CharPointer_UTF8 (p[1])));
    return u;
}

/** Spanish text for an English UI string (also matches the UPPER CASE form). */
inline const char* lookupSpanish (const juce::String& en)
{
    static const std::unordered_map<std::string, const char*> map = []
    {
        std::unordered_map<std::string, const char*> m;
        for (auto& e : kTable)
            m.emplace (e.en, e.es);
        return m;
    }();
    static const std::unordered_map<std::string, std::string> upper = []
    {
        std::unordered_map<std::string, std::string> m;
        for (auto& e : kTable)
            m.emplace (juce::String (e.en).toUpperCase().toStdString(),
                       upperAccents (juce::String::fromUTF8 (e.es)).toStdString());
        return m;
    }();

    const auto key = en.toStdString();
    if (auto it = map.find (key); it != map.end()) return it->second;
    if (auto it = upper.find (key); it != upper.end()) return it->second.c_str();
    return nullptr;
}

/** Upper case that also handles Spanish accents (a plain toUpperCase leaves them lower case). */
inline juce::String upper (const juce::String& s)
{
    return isSpanish() ? upperAccents (s) : s.toUpperCase();
}

/** Translates an English UI string to the selected language. */
inline juce::String tr (const juce::String& en)
{
    if (! isSpanish() || en.isEmpty())
        return en;
    if (auto* s = lookupSpanish (en))
        return juce::String::fromUTF8 (s);
    return en;
}
} // namespace lang

using lang::tr;
