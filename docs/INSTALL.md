# Instalar Peace Monitor (VST3)

## Windows
1. Descomprime `PeaceMonitor-VST3-Windows.zip`.
2. Copia la carpeta **`Peace Monitor.vst3`** en:
   `C:\Program Files\Common Files\VST3\`
3. Abre tu DAW y vuelve a escanear los plugins.

## macOS (Apple Silicon e Intel)
1. Descomprime `PeaceMonitor-VST3-macOS.zip`.
2. Copia **`Peace Monitor.vst3`** en:
   `/Library/Audio/Plug-Ins/VST3/` (todos los usuarios) o `~/Library/Audio/Plug-Ins/VST3/`
3. El plugin no está firmado con un certificado de Apple Developer, así que macOS lo pone en cuarentena.
   Abre Terminal y ejecuta una vez:
   ```
   sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Peace Monitor.vst3"
   ```
4. Abre tu DAW y vuelve a escanear los plugins.

## Encontrarlo en tu DAW
| DAW | Dónde aparece |
|---|---|
| **Fender Studio Pro / Studio One** | Browser → Effects → *Peace Audio inc.* → Peace Monitor (categoría *Analyzer*). Si no aparece: Options → Locations → VST Plug-Ins → Reset Blocklist y reinicia. |
| **FL Studio** | Options → Manage plugins → *Find more plugins*. Luego Mixer → slot del Master → *Peace Audio inc. / Peace Monitor*. |

Colócalo como **último plugin** del bus master (después del limitador) para medir lo que realmente vas a exportar.
