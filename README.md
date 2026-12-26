# TMF STUDIOS COROS — Dj. Nelson "El Niño"

Versión 0.1.0. Proyecto C++17 / JUCE 9 / CMake.

## Estado real

| | |
|---|---|
| Compilado y probado en Linux (VST3 y Standalone, instrumento y FX) | Sí, 61 pruebas automáticas pasan |
| Compilado en Windows | **No.** Este paquete no trae `.vst3` ni `.exe` de Windows |
| Flujo de GitHub y `compilar_windows.bat` | Escritos, **sin ejecutar todavía** |
| Probado en FL Studio o Cubase Pro 16 | **No** |
| Probado con una voz real grabada | **No** (solo señales sintéticas) |

## Cómo obtener el plugin de Windows

**Opción A, sin instalar nada (GitHub).**
1. Crea un repositorio en github.com.
2. Sube todo el contenido de esta carpeta, incluida `.github` (con GitHub Desktop es lo más seguro).
3. Abre la pestaña *Actions*, entra en *Compilar Windows* y espera a que termine.
4. Descarga el archivo `TMF-STUDIOS-COROS-Windows-x64`.

**Opción B, en tu PC.** Instala Visual Studio 2022 Community (carga "Desarrollo para el escritorio con C++"),
CMake y Git. Haz doble clic en `compilar_windows.bat`. La primera vez descarga JUCE.

Si algo falla, copia el primer error y lo corregimos.

## Instalación

Copia las carpetas `TMF STUDIOS COROS.vst3` y `TMF STUDIOS COROS FX.vst3` a `C:\Program Files\Common Files\VST3\`.

- **FL Studio:** *Options > Manage plugins > Find installed plugins*. El instrumento va en el Channel Rack; el FX, en un slot del mixer de la pista de voz.
- **Cubase Pro 16:** *Studio > VST Plug-in Manager* y vuelve a escanear. El instrumento va en una pista de instrumento; el FX, como insert de la pista de voz.

## Los dos plugins

- **TMF STUDIOS COROS** (instrumento): toca coros por MIDI y procesa archivos importados.
- **TMF STUDIOS COROS FX** (efecto): armoniza en vivo la voz de la pista. Latencia de 2744 muestras a 48 kHz (unos 57 ms), que el DAW compensa al reproducir. No sirve para monitorizar mientras cantas.

## Uso rápido

1. Importa o arrastra una voz **sola, seca y afinada** (WAV, AIFF, FLAC, OGG, MP3; máximo 10 minutos).
2. Se estima el tono y la escala (mayor o menor). Revísalo: la estimación puede fallar.
3. Elige el modelo de acordes y los intervalos. Pulsa ▶. El segundo botón deja oír solo la voz principal.
4. **Crear Voces** guarda el coro (con la voz) en `Documentos\TMF STUDIOS COROS\Renders`.
5. El engranaje abre: capas, vocales, ADSR, filtros, modulación, interpretación, efectos y presets.

## Cómo está hecho

- Armonías: detección de tono YIN y desplazamiento TD-PSOLA, que conserva los formantes.
- Instrumento MIDI: **síntesis** fuente-filtro (diente de sierra con aire y 5 formantes). No usa muestras de cantantes.
- Secciones (SOPRANO ... FEMALE): cada una tiene su escala de formantes, octava, afinación, panorama y nivel. Los cantantes se reparten entre las secciones activas y los intervalos.
- Reverb FDN propia (Hall, Cathedral, Chamber, Plate), delay, chorus, saturación, limitador a -0,3 dBFS.

## Límites conocidos

- El sonido del instrumento MIDI es sintético. Un coro realista necesita grabaciones de cantantes (propias o con licencia).
- El ajuste individual es **por sección**, no por cada intervalo generado.
- La armonía sigue una sola tonalidad; no detecta cambios de acorde ni de tono dentro de la canción.
- Con voces ruidosas, con reverb o varias a la vez, la detección de tono falla o salta de octava.
- En modo voz el ADSR se dispara por el nivel de la señal; Portamento, Legato y Polyphony solo afectan al MIDI.
- Los "micrófonos" (U87, C12...) son curvas de ecualización aproximadas, no emulaciones medidas.
- El proyecto del DAW guarda la **ruta** del archivo de voz, no el audio.
- "Exportar WAV" (pestaña Presets) detiene la interfaz unos segundos mientras renderiza.
- Rendimiento medido en la máquina de compilación: el peor caso (9 secciones, 48 cantantes, 16 notas) usa 64 % de un núcleo.
- No hay instalador.

## Licencia de JUCE

JUCE se distribuye bajo AGPLv3 o licencia comercial. Si vas a vender o distribuir el plugin sin publicar el código, revisa la licencia en juce.com.

## Compilar las pruebas

    TMFTests <carpeta_salida> "<ruta al .vst3>"
