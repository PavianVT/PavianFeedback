# PavianFeedback

Anti-Feedback fuer Live-Veranstaltungen. Zwei Programme aus einem gemeinsamen Kern:

- **PavianFeedbackApp** - Standalone-App (wie VoiceISO): Kanalliste, Ein-/Ausgang je Kanal
  am USB-Interface waehlen, Pegelanzeigen, grosser Intensitaets-Regler, Bypass/Aktiv,
  Anzeige der gerade abgesenkten Frequenzen + Ereignisprotokoll je Kanal.
- **PavianFeedbackPlugin** - VST3 fuer SuperRack Performer & Co. (1-8 Kanaele, Modus/Intensitaet/Bypass).

## Bauen (Windows)
Voraussetzungen: Visual Studio 2022 (Workload "Desktopentwicklung mit C++"), CMake, Git.

    cmake -B build -G "Visual Studio 17 2022"
    cmake --build build --config Release

Ergebnis:
- App:    build/PavianFeedbackApp_artefacts/Release/PavianFeedback.exe
- Plugin: build/PavianFeedbackPlugin_artefacts/Release/VST3/PavianFeedback.vst3

## Bauen (macOS / MacBook, Intel und Apple Silicon)
Voraussetzungen: Xcode Command Line Tools (`xcode-select --install`), CMake (`brew install cmake`).

    cmake -B build -G Xcode
    cmake --build build --config Release --target PavianFeedbackApp

Ergebnis: build/PavianFeedbackApp_artefacts/Release/PavianFeedback.app (Doppelklick zum Starten).
Beim ersten Start fragt macOS nach Zugriff auf das Mikrofon bzw. die Audio-Eingaenge - erlauben,
sonst kommt kein Signal an. Auf dem Mac nutzt die App CoreAudio (kein ASIO noetig, niedrige Latenz).
VST3-Plugin: --target PavianFeedbackPlugin_VST3 (landet in ~/Library/Audio/Plug-Ins/VST3).

## ASIO (nur Windows, fuer minimale Latenz)
1. Steinberg ASIO SDK herunterladen und entpacken.
2. Neu konfigurieren:  cmake -B build -DASIO_SDK_DIR="C:/SDKs/asiosdk"
3. In der App: Audio-Einstellungen -> Treibertyp "ASIO" -> Geraet waehlen -> Puffer 64 oder 32 Samples.
Ohne ASIO stehen WASAPI (Exclusive) und DirectSound zur Verfuegung.

## Struktur
- Dsp.h            Biquad + Notch-Bank (Audio-Thread, 0 Samples Latenz)
- Detector.h       FFT-Analyse (eigener Thread): Peaks + Persistenz
- Engine.h         Kanal-Engine, Modi (Lite/Standard/Stark), Analyse-Thread
- AppAudio.h       Audio-Callback der App (bis 16 Kanalzuege)
- Ui.h / MainComponent.*  Oberflaeche
- PluginProcessor.*       VST3

## Fertige Apps ohne eigenen Compiler (GitHub Actions)
1. Auf github.com ein neues (privates) Repository anlegen und den Inhalt dieses Ordners hochladen
   (inkl. des versteckten Ordners .github; falls er fehlt: Datei workflow-build.yml dort als
   .github/workflows/build.yml neu anlegen).
2. Tab "Actions" -> "Build PavianFeedback" -> "Run workflow".
3. Nach ca. 10-20 Minuten unter dem fertigen Lauf bei "Artifacts" herunterladen:
   PavianFeedback-macOS (App + VST3) bzw. PavianFeedback-Windows.
macOS: App nicht signiert -> beim ersten Start Rechtsklick -> "Oeffnen" (oder im Terminal:
`xattr -cr PavianFeedback.app`). Windows: SmartScreen -> "Weitere Informationen" -> "Trotzdem ausfuehren".
