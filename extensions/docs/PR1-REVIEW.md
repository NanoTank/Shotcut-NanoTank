# Prüfung des ursprünglichen Entwurfs

Quelle: `NanoTank/ShotcutPlugins` PR #1, Commit
`2091421fe7676e2843eaf71b9d3dcb84db68d7c3`, Branch
`feature/p0-native-transition`. Der Entwurf wurde nicht als getestete Integration
übernommen und nicht nach `main` gemergt.

Übernommen wurden die Registrierung als `mlt_service_transition_type`, die
Video-only-Kennzeichnung, die framebezogene Wechselpunktlogik und die Idee,
für P0 einen der beiden geliehenen Frames zurückzugeben. Der letzte Punkt ist
in MLT zulässig: Das Framework berücksichtigt das zurückgegebene Frame bei der
Video-Maskierung. Keine Frame-Freigabe oder Bufferkopie ist für diesen reinen
Schnitt erforderlich. Zwei synthetische Video-/Tonclips wurden tatsächlich
über einen Tractor gerendert und dekodiert; der Audio-Mix wurde zusätzlich mit
dem normalen Luma-Übergang byteweise verglichen.

Gefundene Lücken und Korrekturen:

- Die Tests verwenden `assert()`. Im vorgesehenen `RelWithDebInfo`-Build schaltet
  `NDEBUG` diese Prüfungen aus und verursacht im Zeitlogiktest zudem einen
  Buildfehler wegen unbenutzter Parameter und `-Werror`. Die eigenen Tests
  kompilieren deshalb ausdrücklich mit `-UNDEBUG`.
- Die ursprünglichen Tests prüfen nur Frame-Zeiger. Hinzu kommen echte
  FFV1/PCM-Exporte, dekodierte Bildfarben, Wechselindizes, Audiovergleich,
  zufällige Seeks, wiederholter Dienstewechsel und XML-Klone.
- System-Header 7.36.1 plus AppImage-Laufzeit 7.41.0 waren kein hinreichender
  allgemeiner ABI-Nachweis. Der Fork verwendet getrennte konsistente Umgebungen;
  für die AppImage stammen die Header aus ihrem exakten MLT-Quellcommit.
- Die Shotcut-UI, der sichere Dienstewechsel und der Übergangs-Lebenszyklus
  fehlten vollständig. Sie wurden im Fork ergänzt und in der echten Anwendung
  getestet, einschließlich der beiden gefundenen Restore-/Serialisierungsfehler.
- Ein C++-Test verwarf zunächst den von `Mlt::Factory::init()` zurückgegebenen
  Repository-Wrapper. Der Test nutzt jetzt die C-Initialisierung und verliert
  diesen Wrapper nicht.

Der isolierte native Transition-Test zeigte mit Valgrind keine Speicherfehler
und keine verbleibenden Allokationen. Ein breiterer, früherer System-Graph-Test
meldete dagegen unter anderem uninitialisierte Werte im MLT-XML-Modul und Leaks
beim Laden weiterer Module. Dieser Gesamtlauf wird ausdrücklich nicht als
speicherfehlerfrei ausgewiesen. P0 selbst allokiert keine Bildbuffer; P1 erfordert
neue Speicher- und Pixeltests.
