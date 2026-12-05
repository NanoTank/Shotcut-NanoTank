# Exportoberfläche

Copyright (C) 2026 NanoTank.

## Bestandsaufnahme vor dem Umbau

- Presets mit Suche, Favoriten, Import, Speicherung und Reset setzen technische
  MLT-IDs und erweiterte Properties.
- Ausgabequelle, Container und Exportaktionen befinden sich im Encode-Dock.
  Das Dock nutzt Shotcuts Hauptfenster-Layout und dessen Zustandsspeicherung.
- Modus, Video, Audio, weitere Optionen und Metadaten liegen in den vorhandenen
  Reitern. Video unterstützt Abschalten und Stream-Copy, Codec, Bildgröße,
  Seitenverhältnis, Bildrate, Scan, Skalierung, Rate Control, GOP, B-Frames,
  Threads, Mehrpass, Hardware und Reframe.
- Globales Audio unterstützt Abschalten und Stream-Copy, Codec, Kanalzahl,
  Abtastrate, Rate Control, Qualität und Bitrate. Pro Ausgabe sind Name,
  Sprache, Standardspur, Exportfreigabe, Codec inklusive Copy, Bitrate, Kanäle,
  Kanalbelegung, Dispositionen, Shutter und Timeline-Quellen vorhanden.
  Hinzufügen und Entfernen gibt es im manuellen Modus. Die automatisch
  abgeleiteten Ausgaben folgen der Timeline-Reihenfolge.
- Untertitel, Kapitelmarken, Originalmetadaten, eigene Metadaten, Cover,
  Vorschau-Skalierung und freie MLT-Properties bleiben über die bisherigen
  Steuerelemente zugänglich.
- Der normale Misch-Export nutzt MLT. Benutzerdefinierte Spuren werden über
  das gespeicherte Routing gerendert oder einzeln kopiert. Die Copy-Prüfung
  analysiert das exportierte MLT-XML und prüft das Quellmedium mit FFprobe
  und FFmpeg. Explizites Routing ist unabhängig von Timeline-Mute.

## Bedienung

Der Reiter **Audio-Ausgabespuren** zeigt eine kompakte Spurliste mit den
wirksamen Einstellungen. Ein Klick auf eine Zeile wählt die Spur zum
Entfernen aus. Ein Doppelklick oder **Bearbeiten** öffnet die zugehörigen
Einstellungen in einem modalen Fenster. Die Checkbox der Spur steuert
ihre Ausgabe und erhält ihre Einstellungen. **Übernehmen** speichert
den Entwurf in einem Undo-Schritt. **Abbrechen** verwirft ihn.

Die globale Stream-Copy-Einstellung wirkt weiterhin auf alle aktiven
Audio-Ausgaben. Für eine Mischung aus Kopieren und Encodieren deaktiviert
man diese Einstellung und wählt den Modus pro Spur. Die automatische
Ausgabeordnung folgt weiterhin der Timeline. Manuelle Ausgabezuordnung,
Standardspur, Sprache, Dispositionen, Kanalbelegung und Shutter bleiben
erreichbar. Beim Wechsel in den Copy-Modus bleibt der individuelle Encoder
gespeichert. Die Ausgabeübersicht lässt sich im Exportdock aufklappen.
Die Warnungen der Vorabprüfung und die Exportaktion bleiben am Dockrand.
Das Export-Dock lässt sich abdocken und maximieren. Die Größe des
freischwebenden Docks bleibt in den Shotcut-Einstellungen gespeichert.

## Prüfverfahren

Die Vorabprüfung verwirft den Anzeigestatus sofort bei Änderungen und
bündelt Folgeänderungen mit einer kurzen Verzögerung. Sie prüft Stream-Copy
mit demselben Snapshot, denselben Routingregeln und derselben
FFmpeg-/FFprobe-Inspektion wie der Export. Ein Ergebnis aus einer früheren
Konfiguration wird verworfen. Erfolgreich geprüfte Copy-Quellen werden
auf Dateiänderungen überwacht. Beim Anlegen des Exportjobs wird der
Stream-Copy-Plan für den tatsächlichen Zielpfad erneut geprüft.

Einzelne Encoder-Muxer-Kombinationen und ihre grundlegenden Parameter
werden mit einem kurzen synthetischen FFmpeg-Test geprüft. Diese
Probe verwendet keine Projektmedien. Ein negatives oder nicht belastbares
Ergebnis ist ein Hinweis. Verlässlich nicht unterstützte reguläre
Videospuren in Audioformaten und vollständig deaktivierte Video- und
Audioausgabe sind blockierende Konflikte. Hardware, Zielpfad, reale
Renderparameter und Laufzeitfehler bleiben Gegenstand des Exports.
Bei automatisch aus dem Namen ermitteltem Format kann die endgültige
Containerprüfung erst erfolgen, wenn der Zieldateiname vorliegt.

Fehlgeschlagene Exportjobs zeigen das Ende des technischen Protokolls in
der Auftragsliste. **Fehlerdetails** öffnet das vollständige Protokoll,
**Fehlerdetails kopieren** kopiert es in die Zwischenablage. Die Meldungen
bleiben verfügbar, solange der Auftrag in der Liste steht.

## Abnahmebuild und Tests

Lokales Paket unter
`out/export-ux-review/Shotcut-NanoTank-Export-UX-dfc46034-x86_64.AppImage`.
SHA-256 `032d36a5876ed895eecd593299ddefc11833284b8ea1a8d38846db8a50824ec6`.
Die Prüfsumme und der Start im Extraktionsmodus mit isolierten
Anwendungsdaten sind bestätigt. Das Paket meldet Shotcut 26.11.15.

- SDK-CTest 11/11 und Paketierung bestätigt.
- Stream-Copy bei 25 und 30000/1001 fps. Container- und Encoder-Aliasse
  einschließlich Suche im Hardware-Dialog, Preset-Roundtrip, normale
  Mischung, Vorabstatus nach Timeline-Änderung, blockierter Copy-Konflikt
  und unveränderte Copy-Pakete geprüft.
- MP3 mit aktivem Video wurde blockiert. Die Korrekturaktion deaktivierte
  die Videoausgabe. FFprobe bestätigte genau eine MP3-Audiospur. Beim
  gemischten MKV bestätigte FFprobe H.264, FLAC, AAC, Opus und Kapitel.
- Manuelle Kapitelmarker bei beiden Bildraten sowie Kapitelimport für
  CFR und VFR am Paket geprüft.
- Mehrspurtests decken zehn Einträge, Spurwechsel, ein sichtbares
  Detailformular, Moduswechsel, gespeicherte Einstellungen, Dock-Größe,
  explizite Quellen trotz Timeline-Mute und das Kopieren der originalen
  Meldung eines absichtlich fehlgeschlagenen MLT-Exports ab.

Die Anwendungsregressionen liefen mit Qt Offscreen, QML-Interpreter und
isolierten Einstellungen. Zur manuellen Desktop-Abnahme gehören
Maximieren und Wiederherstellen, die engste praktische Dockbreite, Hell-
und Dunkelmodus sowie die vollständige deutsche und englische Darstellung.
Ein echter Hardware-Encode war in dieser Abnahme nicht Teil der Prüfung.

Berichte unter `test-work/reports/`.
Stream-Copy `e9d52d7345b4420db2e8829c0b421ff3` und
`c11f8c798eca4f208c7d2cbf0b4c097a`. Kapitelmarker
`33ea556d538846ae8ec589d93cb151e8` und
`4ae0d61dca894bbc85635636a11e6ba4`. Kapitelimport
`53911b7616494b19b187eaf57c7e000f` und
`cc5fc500416b40879c4e3cca22ecbc08`.

Mehrspur-Export und -Import bei 25 und 30000/1001 fps bestanden. Berichte
in Laufreihenfolge: `5a3f9cffe8124744a3747ff913e0a35b`, `325620363db34c518a69f7e1ab5b0636`, `ef8aa3a3907842a9a66269333fdbacbf`, `974912b13cbe468d87fae4f3ed5fcb47`.

## Qt-Lebensdauerfix und endgültiger Abnahmebuild

Der ursprüngliche Dump konnte mit den Bibliotheken aus dem entpackten
AppImage symbolisiert werden. Der Hauptthread erreichte beim Loslassen
der Maustaste `QAbstractItemView::mouseReleaseEvent` über
`QListView::mouseReleaseEvent`. Der betroffene Empfänger war
`codecSearchResults`. Ein gezielter GDB-Repro mit Verarbeitung der
verzögerten Löschung nach dem Ausblenden des Popups stürzte am gleichen
virtuellen Aufruf ab.

Die Auswahl übernimmt den Eintrag und schließt sein Popup erst nach dem
Maus- oder Tastaturereignis. Veraltete Anfragen für ein geschlossenes
Popup oder einen entfernten Eintrag werden verworfen. Der Regressionstest
löst aus dem Aktivierungssignal verzögerte Löschungen aus und prüft
Lebensdauer, Popup-Schließung und technische Codec-ID.

Endgültiges Paket
`out/export-ux-review/qt-fix/Shotcut-NanoTank-Export-UX-Qt-Fix-ff2a0f6d-x86_64.AppImage`.
SHA-256 `0869c6774c531c675fbf698ae873b277578dc2c9f6917ffdfbf563baa916e23b`.
SDK-CTest 11/11. Stream-Copy mit dem Popup-Regressionsfall und realen
Exporten bei 25 und 30000/1001 fps bestanden, Berichte
`7e48abaa966042f481e28179d34c4aed` und `a8aae4cbc4464a6aa5b35df1fe6dd8f6`.
Kapitelmarker bei beiden Bildraten sowie CFR- und VFR-Kapitelimport
bestanden, Berichte `f3552996325d48c083a52da284e7e0e1`,
`cbd6a3bbd92b4fa58d83f6c0815d2120`, `099ba6b110ca481fbf56450ae829d079` und
`98242fc0f56649bbbfa09470e0c1f`.

Mehrspur-Export und -Import bei 25 und 30000/1001 fps bestanden. Berichte `b9a0d48745a54c74bdc2950cf20c86ad`, `3b2e0e75279b4b4aa57b121e607d86fd`, `b71cf7d2550b4266853250849eb8f493`, `41a9ca1e665046d4bd5fee0dad1a30f9`.

Mehrspur-Wiedergabe mit zwei, drei und sechs Quellstreams bestanden. Berichte `b8dd3668a37d42d2a1689cc6e328c761`, `a0eb8f0da9ac40e7aa66736db52ebdec`, `c82f7af830194782b2c666d9c91561f6`.

## Layout-Nachbesserung für die manuelle Abnahme

Container, Video, Anzahl der Audio-Ausgabespuren und Kapitel stehen in
einem kompakten Raster. Die Spurliste wächst bis zu einer begrenzten Höhe.
Der Prüfstatus hat einen eigenen Bereich mit Theme-Symbolen. Der grüne
Haken und die kurze Erfolgsmeldung stehen über dem zurückhaltend
formatierten Hinweis auf spätere Prüfungen. Warnungen und Konflikte
behalten ihre Meldungen und vorhandenen Links.

AppImage unter out/export-ux-review/layout/Shotcut-NanoTank-Export-UX-Layout-513bb351-x86_64.AppImage.
SDK-CTest 11/11. Die Stream-Copy-Anwendungsprüfung bestand im hellen und
dunklen Theme, einschließlich Ausgabeübersicht, getrenntem Statushinweis,
deutscher Erfolgsmeldung im Übersetzungskatalog und echten Testexporten.
Berichte acb3fed267534afea49d6a811282aa20 und e1efe8722c294b05984773cf41691ccb.
