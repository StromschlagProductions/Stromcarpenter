# STROMCARPENTER
Analog Horror Scoring System · 0.4.1 DEV · Windows x64

Ein eigenständiger VST3-Host für kurze Hörspielszenen. Die experimentelle Kompositionsfunktion lässt Astra über die lokale Codex-CLI einen eigenen MIDI-Übergang schreiben. Die Klangerzeugung übernehmen die geladenen Instrumente.

## Presets vorhören

- **Instrumente** öffnen und **Plugin öffnen** anklicken. Die Wiedergabe pausiert. Das Plugin lässt sich auf seiner eigenen Klaviatur spielen. Testton und Halteton sind dafür nicht erforderlich.
- Eine Slotnummer anklicken und auf der Klaviatur unter den acht Slots spielen. Die goldene Nummer ist das Ziel für die Rack-Klaviatur und externe MIDI-Eingänge. Beim Aktivieren eines Plugin-Fensters wechselt das Ziel mit.
- Für ein externes Keyboard unter **Audio / MIDI** den gewünschten MIDI-Eingang anhaken. Alle aktivierten Eingänge spielen denselben Slot auf Kanal 1. Anschlagstärke, Sustain, Pitchbend und Modulationsrad werden weitergegeben. Der Eingang wird über die Geräteeinstellungen gespeichert. Bei fehlendem Eingang prüfen, ob eine andere Anwendung ihn belegt.
- Vorhören funktioniert bei gestopptem Transport im Rack oder mit offenem Plugin-Fenster. Lautstärke, Solo und Mute der Musikspur gelten auch hier. Bei hängenden Noten im Rack **Panik** drücken. Während Wiedergabe und Komposition ist die externe MIDI-Zuspielung aus. Live gespielte Noten werden nicht als Komposition gespeichert.

## Erster Übergang mit Astra

1. Zwei bis drei Instrumente laden, etwa Bass, Fläche und einen hellen Synth. Jedes Preset mit **Testton** prüfen und bei Bedarf dessen Tonhöhe ändern. Alle belegten Slots stehen Astra zur Verfügung. Halteton ist dafür entbehrlich.
2. Schnitt setzen und Musikbereich einstellen (1 bis 120 Sekunden). Mit dem Mausrad am Mauszeiger zoomen, mit Umschalt+Rad verschieben. Die graue Fläche zeigt die Musikgrenzen.
3. Stimmung A und B nach Wunsch eintragen. Für genauere Regie im Musikbereich **+ Marker** klicken und die Anweisung eintragen.
4. **Komponieren** und die Übertragung bestätigen. Die App sendet bis zu sechs Sekunden Originalton direkt vor CUT A und nach CUT B, unabhängig von Mute und den Musikgrenzen, sowie pro geladenem Slot zwei Sekunden Testton. Sie übermittelt auch die Testtonhöhen, Stimmungen, Markertexte im Musikbereich, Zeitvorgaben und Intensitätskurve. Codex-Kontingent wird genutzt. Während der Aufnahme keine Presets verstellen. Abbrechen kann eine bereits erfolgte Übermittlung nicht zurückholen.
5. Sobald die Notenzahl erscheint, **Anhören** drücken. Die Noten steuern die Slots per Tonhöhe, Start, Dauer und Anschlagstärke. Die Kurve regelt die Lautstärke. Die Komposition hat Vorrang vor Haltetönen. Änderungen an der Musikdauer skalieren das Timing proportional. Nach größeren Änderungen erneut komponieren.
6. **Speichern** sichert die Noten in der Szene. Das Rack bleibt separat und global. Bei späterer Wiedergabe die gleichen Presets in den gleichen Slots verwenden. Vor einem neuen Versuch den bisherigen Stand separat speichern.

Die Kompositionsanweisung in Score.h verdichtet ausgewählte Verfahren aus den STROMSCORE-Archiven [John Carpenter](https://github.com/StromschlagProductions/Stromscore-vst/tree/e4212777/docs/research/john-carpenter) und [Dark Synth](https://github.com/StromschlagProductions/Stromscore-vst/tree/e4212777/docs/research/dark-synth). Die App lädt keine Vorlagen oder fremden MIDI-Dateien. WAV-Export ist noch offen.

## Szenenwechsel ausprobieren

1. Hörspiel laden. In der Wellenform auf das Ende von Szene A klicken.
2. Unten die Pause einstellen. Ein Klick auf **Sekunden** wechselt zu ganzen Takten im 4/4-Takt mit BPM. **Schnitt** fügt die Pause ein. Spätere Änderungen mit **Übernehmen** bestätigen.
3. Bereits vorhandene Stille lässt sich auslassen. Den mintfarbenen Strich **CUT B** nach rechts bis zum hörbaren Beginn von B ziehen und loslassen. Die ausgesparte Zeit steht beim Ziehen unten. B rückt beim Loslassen an das Ende der gewählten Pause. **CUT A** nach links ziehen, um zusätzlich das Ende von A zu kürzen. Zum Korrigieren jeweils in Gegenrichtung ziehen. **Schnitt weg** stellt die Originalaufnahme wieder her.
4. Die goldenen Griffe **MUSIC IN** und **MUSIC OUT** steuern die Überlappungen. Vorgabe sind bis zu vier Sekunden vor und acht Sekunden nach der Pause. Links steht die Musikdauer mit allen drei Anteilen.
5. Im Instrumentenrack einen Halteton aktivieren. Zurück in der Timeline **Anhören** drücken. **Loop** wiederholt den Musikbereich. Ohne Halteton ist die Pause still.
6. **Speichern** hält den Schnitt und die beiden Stimmungen in einer .carpenter-Datei fest. Die Stimmungen und Markertexte fließen beim nächsten Komponieren ein. Pro Datei ist ein Schnitt möglich. Die Audiodatei bleibt unverändert. Der Astra-Test verwendet weiterhin das Original inklusive eventuell übersprungener Stille.

Logo und Selawik Bold stammen aus Stromclip. Die Lizenz der Schrift liegt als OFL.txt bei.

## Astra-Test (experimentell)

Nach dem Entpacken die EXE starten und oben **Astra-Test** öffnen. Die App prüft zuerst den gespeicherten Pfad und sucht danach im installierten Codex-Store-Paket. Den angezeigten Programmpfad prüfen. Falls nötig über **CLI wählen** die installierte Codex-Kommandozeile (codex.exe) auswählen. Der manuelle Pfad wird unter %APPDATA%/StromCarpenter/codex-path.txt gespeichert. Die Desktop-Oberfläche selbst ist kein CLI-Ersatz.

1. **Signaltest** sendet eine neue sieben Sekunden lange Test-WAV mit sechs zufällig kurzen oder langen Signalen an OpenAI. Die Folge bleibt im Prüfprogramm. Die Rückmeldung zeigt Soll und Antwort. Bei einem Fehler den Text im Ergebnisfeld kopieren. Ein einzelner Treffer ist noch kein Beleg für musikalische Qualität.
2. **Szene hören** ist optional. Erst eine kurze eigene WAV laden, Musikbereich markieren und den Testdialog neu öffnen. Der Button sendet die ersten maximal zwölf Sekunden ab dem angezeigten Musikstart zur Analyse, ohne Instrumente und unabhängig von Mute. Die Datei wird für den Test in mono mit 24 kHz aufbereitet. Zeiten in der Antwort beziehen sich auf den Ausschnitt. Nur Material verwenden, für das die Übertragung erlaubt ist.

Jeder Klick startet einen separaten lokalen Codex App Server über Standard-Ein- und Ausgabe. Die App prüft die aktive ChatGPT-Anmeldung, das Modell mit Audioeingang sowie die isolierte Sitzung und erwartet eine strukturierte Antwort. Kein Ausweichen auf API-Schlüssel oder ein älteres Modell. Codex-Nutzung zählt zum bestehenden Kontingent. Verfügbarkeit hängt von Version, Anmeldung und Freischaltung ab. Die App liest keine Token-Dateien. Die temporäre Test-WAV wird bei regulärem Testende gelöscht. Abbrechen kann eine bereits erfolgte Übertragung nicht zurückholen. Keine Änderungen an anderen Codex-Sitzungen oder Studio Pro.

Die isolierte Sitzung wird mit einer explizit leeren Umgebungsliste gestartet. Im Fehlerfall zeigt die App den Codex-Fehlertext an. Vor der Weitergabe auf persönliche Angaben prüfen.

Der Windows-Selbsttest spielt das Protokoll mit einem lokalen Testprozess ohne Netzwerk durch. Er prüft keine echte Astra-Anmeldung. Er prüft die Kompositionsantwort mit einer einzelnen Testnote.

## Erste Hörprobe

1. Im [Windows-Build](https://github.com/StromschlagProductions/Stromcarpenter/actions/workflows/windows.yml) den letzten erfolgreichen Lauf öffnen und unter **Artifacts** das ZIP herunterladen. Bei GitHub anmelden, entpacken und STROMCARPENTER.exe starten. Der Entwicklungsbuild ist unsigniert.
2. Unter **Audio / MIDI** den Windows-Ausgang prüfen. Bei belegtem Gerät Studio One für diesen ersten Versuch schließen. ASIO ist im Build deaktiviert.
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
- Marker durch Ziehen am Namen verschieben. Darunter lassen sich Name und Anweisung eintragen. Marker außerhalb der Musikgrenzen werden nicht an Astra geschickt.
- Klick in die Intensitätskurve fügt einen Punkt ein. Zum Verschieben ziehen, zum Löschen rechts klicken. Die Positionen sind relativ zum Musikbereich.
- Mit + und − die Ansicht um die Abspielposition vergrößern oder verkleinern. Mausrad zum Scrollen.
- Vor dem Öffnen einer neuen Szene oder Schließen die Szene speichern. Es gibt keine automatische Szenensicherung. Die Datei .carpenter enthält Marker, Kurve und den absoluten Audio-Dateipfad. Die Aufnahme am ursprünglichen Ort belassen. Browserprojekte im Format .strom werden nicht importiert.

## Lokale Daten

Das Rack gilt für alle Szenen. Bei regulärem Schließen werden die Plugin-Zustände unter %APPDATA%/StromCarpenter gesichert. Dort liegen auch der Instrumentenkatalog und die Audiokonfiguration. Bei unvollständiger Wiederherstellung bleibt das vorherige Rack geschützt. **Rack sichern** ersetzt es bewusst und legt dann eine Sicherung an. Nach einem Absturz beim Wiederherstellen startet die App einmal ohne Rack. Bei Bedarf vor dem Start rack.xml umbenennen.

Das Programm enthält keine Plugins, Audiodateien, Lizenzschlüssel oder eingebettete KI-Modelle. Geladene Instrumente laufen im Hauptprozess und können eigene Lizenz- oder Netzwerkdienste verwenden. Nur die Suche ist prozessgetrennt. Kein WAV- oder MIDI-Export, keine DAW-Synchronisation. Loop und Halteton sind für Hörproben gedacht.

## Entwicklung

Visual Studio 2022 mit C++-Desktoptools, Git und CMake ab 3.22. CMake lädt JUCE 8.0.6. Lizenzbedingungen des [JUCE-Projekts](https://github.com/juce-framework/JUCE/blob/8.0.6/LICENSE.md) beachten.

    cmake -S . -B build -A x64
    cmake --build build --config Release --parallel 3

Die CI startet die EXE mit --selftest und prüft Unicode, Skalierung, Mauskoordinaten, Kurvenwerte, Formatregistrierung und den VST3-Formatnamen. Sie lädt keine kommerziellen Instrumente. Praktische Tests mit Audiogerät und installierten Plugins sind separat erforderlich.
