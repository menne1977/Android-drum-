# DTM Titan Drums

Großes Drumset zum Spielen auf dem Tablet (Xiaomi Redmi Pad 2) – als Android-App und als HTML-Datei.

**Set:** 2 Bassdrums, Snare (mit Rimshot am Rand), 3 Toms, 2 Stand-Toms, Hi-Hat (zu / halb / offen + Pedal), Ride (Fläche + Glocke), 4 Crashes, 2 Splashes, China links und rechts.

**Raum:** Trocken, Raum, Studio, Halle, Kathedrale + Hall-Regler.

## APK holen
Jeder Push auf `main` baut die App automatisch (GitHub Actions).
Download: **Releases → „latest“ → `DTM-Titan-Drums.apk`**.

## Eigene Sounds
Mixer & Sounds → beim Instrument „WAV laden“. Hi-Hat hat 4 Plätze (zu, halb, offen, Pedal), Ride 2 (Fläche, Glocke), Snare 2 (Fell, Rimshot). Die Dateien bleiben im Gerät gespeichert.

## Füße
| Weg | Was |
|---|---|
| ESP32-C3 Pedal-Box | Ordner `esp32c3/DTM_Fusspedale` – Hall-Sensoren an 2 Kick-Pedalen + Hi-Hat, meldet sich als Bluetooth-Tastatur „DTM Pedale“ |
| Bluetooth-Fußschalter | im Menü „Füße“ Tasten anlernen |
| USB-MIDI | nur in Chrome (Noten 36/35, CC4 = Hi-Hat) |

ESP-Tasten: Bass L = A/S/D (leise/mittel/laut), Bass R = J/K/L, Hi-Hat H = zu, G = halb.

## Aufbau
- `app/src/main/assets/index.html` – das komplette Drumset (läuft auch allein im Browser / HTML-Viewer)
- `app/src/main/java/.../MainActivity.java` – WebView-Hülle (Vollbild, Querformat, Datei-Auswahl für WAVs)
- `esp32c3/` – Firmware für die Fußpedale

## Samples
Die echten Drum-Sounds stammen aus **Big Rusty Drums** von Karoryfer Samples (CC0 1.0, gemeinfrei),
https://github.com/sfzinstruments/karoryfer.big-rusty-drums – je Instrument mehrere Anschlagstufen und Wechsel-Samples,
Close- und Overhead-Mikros gemischt, als Opus komprimiert. Die einzelnen Dateien liegen auch in `samples/`.
Tom 1, Crash 3/4, Splash 1/2 und China R sind umgestimmte Varianten der vorhandenen Trommeln/Becken.
