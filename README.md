# STROMCARPENTER
Analog Horror Scoring System · 0.2.2 DEV · Windows x64

Ein eigenständiger VST3-Host für kurze Hörspielszenen. Die Version dient zum Testen von Instrumenten, Timing und Lautstärkeverläufen. Sie erzeugt noch keine Kompositionen.

## Erste Hörprobe

1. Im [Windows-Build](https://github.com/StromschlagProductions/Stromcarpenter/actions/workflows/windows.yml) den letzten erfolgreichen Lauf öffnen und unter **Artifacts** das ZIP herunterladen. Bei GitHub anmelden, entpacken und STROMCARPENTER.exe starten. Der Entwicklungsbuild ist unsigniert.
2. Unter **Audiogerät** den Windows-Ausgang prüfen. Bei belegtem Gerät Studio One für diesen ersten Versuch schließen. ASIO ist im Build deaktiviert.
3. **Instrumente / 8** öffnen und **VST3 suchen** wählen. Die Suche prüft die systemweiten und benutzerspezifischen Standardordner. **+ Ordner** durchsucht einen zusätzlichen Ordner. Nur vertrauenswürdige Ordner auswählen. Der Scanner lädt Plugins in einem separaten Prozess und überspringt Kandidaten nach 60 Sekunden. Falls eine Lizenzabfrage erscheint, diese am PC beachten.
4. In Slot 01 über **Instrument wählen** einen bereits installierten 64-Bit-VST3-Synthesizer auswählen. Unter **Plugin öffnen** ein einfaches, lang ausklingendes Preset einstellen. Die Abhörlautstärke zunächst niedrig halten. **Testton** sendet für ca. 1,6 Sekunden eine Note. Über die Notenbezeichnung kann man die Tonhöhe wechseln.
5. Für die Wiedergabe **Halteton** einschalten. **Rack sichern** drücken und die Instrumentenansicht mit **Instrumente / 8** wieder zuklappen. Das Rack lässt sich auch ohne Hörspiel auf einer 30-Sekunden-Zeitleiste ausprobieren.
6. Eine kurze WAV-, AIFF-, FLAC- oder MP3-Datei hineinziehen. In die Wellenform klicken und **Start setzen** sowie **Ende setzen** verwenden oder an den goldenen Rändern ziehen. Mit **Play** abspielen. Die gewählten Instrumente halten jeweils eine Note. Die Kurve steuert deren gemeinsame Lautstärke. Ein perkussives Preset kann schon vor dem Ende verstummen.
7. App schließen und neu starten. Klang, Tonhöhe und Halteton prüfen. Die Wiederherstellung hängt vom gespeicherten Plugin-Zustand und den verfügbaren Lizenzen und Samples ab.

## Hörspiel und Musik mischen

Die beiden Regler links sind auch im Rack verfügbar. Doppelklick stellt 0 dB wieder her. Ganz links ist die Spur stumm. S schaltet solo, M schaltet stumm und hat Vorrang. Testton und Halteton laufen beide über Musik. Szenen speichern beide Regler und Schalter. Alte Szenen starten bei 0 dB.

Die Spurpegel zeigen das Signal nach Lautstärke und Schaltern. OUT zeigt beide Ausgangskanäle. Bei rotem CLIP die Spuren leiser stellen. Die Anzeige ist ein Spitzenwertmesser ohne Limiter.

## Fenstergröße und Schrift

An der goldenen Ecke unten rechts ziehen. Hauptfenster und Audioeinstellungen skalieren ihre Inhalte stufenlos. Die Hauptfenstergröße bleibt in window.txt erhalten. Die Zoomtasten ändern weiterhin nur den Zeitausschnitt. Externe VST3-Editoren bestimmen ihre eigenen Größen und Zoomfunktionen.

## Bedienung

- Leertaste startet und pausiert. L schaltet den Loop im Musikbereich, M setzt einen Marker. Nach Texteingaben zuerst in die Timeline klicken.
- Marker durch Ziehen am Namen verschieben. Darunter lassen sich Name und Anweisung eintragen. Anweisungen sind bislang Notizen.
- Klick in die Intensitätskurve fügt einen Punkt ein. Zum Verschieben ziehen, zum Löschen rechts klicken. Die Positionen sind relativ zum Musikbereich.
- Mit + und − die Ansicht um die Abspielposition vergrößern oder verkleinern. Mausrad zum Scrollen.
- Vor dem Öffnen einer neuen Szene oder Schließen die Szene speichern. Es gibt keine automatische Szenensicherung. Die Datei .carpenter enthält Marker, Kurve und den absoluten Audio-Dateipfad. Die Aufnahme am ursprünglichen Ort belassen. Browserprojekte im Format .strom werden nicht importiert.

## Lokale Daten

Das Rack gilt für alle Szenen. Bei regulärem Schließen werden die Plugin-Zustände unter %APPDATA%/StromCarpenter gesichert. Dort liegen auch der Instrumentenkatalog und die Audiokonfiguration. Bei unvollständiger Wiederherstellung bleibt das vorherige Rack geschützt. **Rack sichern** ersetzt es bewusst und legt dann eine Sicherung an. Nach einem Absturz beim Wiederherstellen startet die App einmal ohne Rack. Bei Bedarf vor dem Start rack.xml umbenennen.

Das Programm enthält keine Plugins, Audiodateien, Lizenzschlüssel oder KI-Anbindung. Geladene Instrumente laufen im Hauptprozess und können eigene Lizenz- oder Netzwerkdienste verwenden. Nur die Suche ist prozessgetrennt. Kein WAV- oder MIDI-Export, keine DAW-Synchronisation. Loop und Halteton sind für Hörproben gedacht.

## Entwicklung

Visual Studio 2022 mit C++-Desktoptools, Git und CMake ab 3.22. CMake lädt JUCE 8.0.6. Lizenzbedingungen des [JUCE-Projekts](https://github.com/juce-framework/JUCE/blob/8.0.6/LICENSE.md) beachten.

    cmake -S . -B build -A x64
    cmake --build build --config Release --parallel 3

Die CI startet die EXE mit --selftest und prüft Unicode, Skalierung, Mauskoordinaten, Kurvenwerte, Formatregistrierung und den VST3-Formatnamen. Sie lädt keine kommerziellen Instrumente. Praktische Tests mit Audiogerät und installierten Plugins sind separat erforderlich.
