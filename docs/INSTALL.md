# Instalar Peace Monitor (VST3)

## Windows
1. Descomprime `PeaceMonitor-VST3-Windows.zip`.
2. Copia la carpeta **`Peace Monitor.vst3`** en:
   `C:\Program Files\Common Files\VST3\`
3. Abre tu DAW y vuelve a escanear los plugins.

## macOS (Apple Silicon e Intel) - VST3 y AU
1. Descomprime `PeaceMonitor-VST3-AU-macOS.zip`. Trae dos plugins (instala uno o los dos):
   - **`Peace Monitor.vst3`** → `/Library/Audio/Plug-Ins/VST3/`
   - **`Peace Monitor.component`** (Audio Unit, para Logic Pro, GarageBand, etc.) → `/Library/Audio/Plug-Ins/Components/`
2. Los plugins no están firmados con un certificado de Apple Developer, así que macOS los pone en cuarentena.
   Abre Terminal y ejecuta una vez:
   ```
   sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Peace Monitor.vst3" "/Library/Audio/Plug-Ins/Components/Peace Monitor.component"
   ```
3. Abre tu DAW y vuelve a escanear los plugins (en Logic Pro: Plug-in Manager → Reset & Rescan Selection).

## Encontrarlo en tu DAW
| DAW | Dónde aparece |
|---|---|
| **Fender Studio Pro / Studio One** | Browser → Effects → *Peace Audio Labs* → Peace Monitor (categoría *Analyzer*). Si no aparece: Options → Locations → VST Plug-Ins → Reset Blocklist y reinicia. |
| **FL Studio** | Options → Manage plugins → *Find more plugins*. Luego Mixer → slot del Master → *Peace Audio Labs / Peace Monitor*. |

Colócalo como **último plugin** del bus master (después del limitador) para medir lo que realmente vas a exportar.
