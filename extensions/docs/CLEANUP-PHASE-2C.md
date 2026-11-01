# NanoTank Cleanup Phase 2C – Automatik als Standard

Copyright (C) 2026 NanoTank.

Phase 2B wurde auf ausdrücklichen Wunsch vollständig lokal als `26fb18a`
gesichert. Phase 2C arbeitet ausschließlich auf `feature/nanotank-cleanup`.
Kein Push, Merge, Release oder Eingriff in die produktive Installation.
Phase 2C ist ausdrücklich manuell abgenommen; dieser lokale Abschlusscommit
sichert den unveränderten Funktionsstand. Die dokumentierten VFR-/MLT-Grenzen
sind akzeptiert und bleiben wirksam. Eine optionale RIFE-Anbindung benötigt
einen separaten Auftrag und eine gemeinsame Architekturentscheidung.

## Standardworkflow

1. Clip auswählen → NanoTank Cleanup. Der neue Standardtab **Video bereinigen**
   öffnet eine kompakte Zusammenfassung.
2. **Clip analysieren** untersucht weiterhin die tatsächlich decodierte
   Originaldatei vollständig. Die Zusammenfassung unterscheidet regelmäßige
   Wiederholungen, vorsichtige VFR-Vorschläge, nicht entscheidbare Ruhe-/Near-
   Befunde, unauffällige Messungen und nicht freigegebene Formate.
3. **Video automatisch bereinigen** führt genau die Empfehlung aus. Eine
   qualifizierte regelmäßige Kadenz nutzt den bestehenden Phase-2A-CFR-Pfad;
   kurze unregelmäßige/AAC-Wiederholungen nutzen den bestehenden Phase-2B-VFR-
   Pfad ausschließlich nach ausdrücklicher experimenteller Bestätigung mit
   Vorgabe Nein. Geänderte Analyseschwellen verlangen ebenfalls Bestätigung.
4. Ergebnis **ansehen**, ausdrücklich **übernehmen** oder **verwerfen**.
   Es erfolgt niemals eine automatische Timeline-Änderung.

Die Automatik benutzt einen frischen vollständigen Vorschlagsplan. Offene
Inspektor-Entwürfe, manuelle Bildentscheidungen, dort gewählte Bereiche und das
manuelle CFR-Muster werden **nicht** unbemerkt auf die automatische Aktion
übertragen. Die ausgeführte Analyse bleibt maßgeblich; Schwellenänderungen
wirken erst nach ausdrücklicher erneuter Analyse.

Separater Speicherort je automatischem Ergebnis:
`AppLocalDataLocation/nanotank-cleanup/results/<UUID>/` mit Datei, vollständigem
Reparaturbericht und Frame-Zuordnung. Der Ort ist persistent, kein Cache und
kein Originalverzeichnis. Eine neue Verarbeitung überschreibt nichts.
**Verwerfen** verwirft das Ergebnis als Werkstatt-/Timeline-Kandidat; die
separate Prüfdatei und ihre technischen Nachweise bleiben ausdrücklich erhalten.
Keine stillschweigende Dateilöschung und keine Übernahme solcher Benutzer-
ergebnisse durch die interne Cache-/Testbereinigung.

**Erweiterte Einstellungen anzeigen/ausblenden** öffnet einen begrenzten
scrollbaren Bereich mit sämtlichen bisherigen Phase-2B-Funktionen:
Frame-Inspektor, Einzelentscheidungen, lokale Undo/Redo-Entwürfe, Bereiche,
Schwellen, experimentelle Muster, kurze gecachte Vorschauen und Dateiausgabe.
Der bestehende Analyse-/AspectRepair-Tab einschließlich Details/Rohbericht/
Kopieren/Export bleibt erhalten. Seine Analyse und Korrektur sind unverändert.
Allgemeine Format-/Wiedergabegrenzen werden nicht als erwiesener Clipfehler
verkauft. Ungeprüfte Kompatibilität heißt **Nicht untersucht**.

## Tatsächlicher Ergebnisvergleich

**Ergebnis ansehen** decodiert das Original und die tatsächlich erzeugte
Ergebnisdatei am selben ursprünglichen Zeitpunkt. Es zeigt keinen bloß erneut
berechneten Entwurf. Der Worker prüft vorab Quell-, Ergebnis- und Mapping-
Prüfsummen. Ausgabezeiten werden zusätzlich direkt aus der erzeugten Datei
gelesen und mit Prüfsumme gecacht. Die idealen rationalen Zeiten älterer CFR-
Berichte ersetzen niemals die realen, gegebenenfalls auf Millisekunden
quantisierten Container-PTS. Ein eigener Zeitgrenzfall (NUT 30→24, Originalbild
5 bei 1/6 s) prüft genau diesen Unterschied. Bei VFR wird das letzte Ausgabebild mit PTS ≤ Originalzeitpunkt
verwendet; bei CFR die tatsächlich geltende ausgegebene Bildzeit. Native
Zeitpunkte bleiben Brüche; deutsche Dezimaldarstellung ist reine UI.

Positionssynchrone Einzelbildnavigation und ausdrückliches **Bild anzeigen**
verwenden gecachte PNGs. Keine dauernde Neuberechnung beim Ändern von Feldern.
VFR wird für diese Sichtkontrolle direkt mit FFmpeg decodiert, ohne den bekannten
MLT-Vorgriff zu übernehmen. Für bildkompatible CFR-Dateien ist zusätzlich das
Öffnen im Shotcut-Player direkt erreichbar. VFR lässt sich weiterhin bewusst
über die bisherigen erweiterten Werkzeuge im Player öffnen; das ist keine
Freigabe einer präzisen VFR-Wiedergabe.

## VFR-/MLT-Untersuchung

Die neue ausführbare Komponente `nanotank-cleanup-verify` verwendet die
**tatsächlich mitgelieferten MLT-Bibliotheken und Module**, eigene Producer und
ein explizites Profil mit den unveränderten FPS-Zählern/Nennern des Projekts.
Der Vergleich erfolgt im Originalpixelraster als kanonisches MLT-RGB-Bild,
unabhängig von Preview Scaling und Proxys. Er ist keine pauschale Exportfreigabe
für beliebige Farb-/Filterprofile. Die vollständigen nativen Dateiframe-Hashes
werden davon getrennt weiterhin im Reparaturworker geprüft. Vollständige Bildauswahl im Projekttakt, gleicher MLT-Längenbereich,
zusätzlich sechs unabhängige Wiederöffnungs-/Seek-Positionen. Bei einem
Audiostream außerdem fortlaufende decodierte MLT-Audioframes und Toneinstiege
nach diesen Sprüngen. Die Dateisamples und Paketzeitpunkte waren zuvor bereits
im Reparaturworker vollständig geprüft. Mehrere Audiostreams erhalten keine
Timeline-Freigabe durch diesen neuen Pfad.

Alle Abweichungspositionen werden vollständig protokolliert, nicht abgeschnitten.
Kompatibilitätsberichte werden als separate `*.compatibility-<UUID>.json`
neben dem Ergebnis gespeichert und in den vollständigen Cleanup-Rohbericht
übernommen. Vor und nach der Prüfung erneute Quell-/Ergebnis-Prüfsummen.
MLT-Ersatzbilder/-ton gelten nicht als erfolgreicher Vergleich. Begrenzte
Decoderthreads und ein Bildcache pro Producer; kein Array voller Videoframes.
Eigenständiger abbrechbarer Prozess statt blockierender Prüfung im UI-Thread.

**Befund zur Bildauswahl:** Im gepinnten
`src/modules/avformat/producer_avformat.c` berechnet MLT einen gerundeten
Quellindex aus Projektposition und Quell-FPS. Decodierte Bilder vor diesem
Index werden verworfen; der nächste Index wird akzeptiert. Bei ausgelassenen
VFR-Zeitpunkten kann das bereits das **nachfolgende** Bild sein, obwohl das
vorangegangene noch gehalten werden müsste. Die neue Prüfung reproduziert
das an mehreren konkreten Positionen und Projektraten. Auch eine CFR-
Reparatur kann bei abweichender Projekt-FPS eine andere gerundete Auswahl
liefern. Eine bestandene Prüfung ist deshalb profilgebunden.

Keine Änderung am globalen avformat-Decoder, am MLT-Kern, am gepinnten
Timeremap-Overlay oder an den früheren RIFE-Rundungskorrekturen. **Die VFR-
Einschränkung ist untersucht und eingegrenzt, nicht global behoben.** Unabhängig
von einzelnen positiven Positionen bleiben VFR-Dateien im neuen Workflow für
Timeline-Übernahme gesperrt. Eine spätere Lösung benötigt eine eigene eng
qualifizierte PTS-/Haltezeit-Auswahl samt vollständiger Decoderregression.

## Übernahmevertrag

- Nur expliziter Button; Originaldatei bleibt unverändert.
- CFR muss vollständige Bild-/Längenprüfung im aktuellen Projekttakt und die
  fortlaufende MLT-Tonprüfung bestehen. Abweichende Bildauswahl, unbekannte
  Prüfung, mehrere Audiostreams, Proxy-/erzwungene FPS und experimentelle
  Inhaltseingriffe erhalten keine normale Freigabe.
- Bei gleichem fortlaufendem Ton, aber unterschiedlichen Toneinstiegen nach
  einem Sprung, ist CFR-Übernahme **nur experimentell mit weiterer ausdrücklicher
  Bestätigung** möglich. Vorgabe Nein, Abweichungspositionen bleiben sichtbar
  im Bericht. Unveränderte Dateisamples sind kein Beweis identischer MLT-Seeks. Verglichen
  werden Daten, Format, Rate, Kanal- und Sampleanzahl der MLT-Rückgabe. Eine
  Nichtidentität ist noch kein Nachweis einer hörbaren Tonverschiebung oder
  eines Dateifehlers; auch Einstiegs-/Paddingunterschiede sind möglich.
  `timeline_allowed=true` bedeutet in diesem Fall daher ausschließlich
  „nach zusätzlicher Zustimmung zulässig“; `requires_confirmation=true` und
  `seek_audio_consent` werden auch an der tatsächlichen Projektmutation geprüft.
- VFR bleibt ohne Ausnahme im automatischen Übernahmepfad gesperrt; vorhandene
  manuelle Dateiausgabe/-öffnung bleibt vollständig erreichbar.
- Vor Übernahme erneute asynchrone Hash-/Mapping-Prüfung (`validate-result`).
  Danach noch einmal Profil, Projektidentität, Clipzustand, Dateigrößen und
  Änderungszeitpunkte kontrollieren. Veraltete Ergebnisse werden abgelehnt.
- Ein `Timeline::UpdateCommand` ersetzt die Ressource **nur im ausgewählten
  Clip**. Filter und projektinterne Eigenschaften bleiben erhalten; flüchtige
  Quellmetadaten/Dateihash werden nicht als Eigenschaften des neuen Videos
  übernommen. In/Out wird nach Ressourcenwechsel ausdrücklich wiederhergestellt,
  weil avformat sonst das Ende auf die volle Dateilänge zurücksetzen kann.
- Undo/Redo, Speichern/Laden und native Bildfolge nach Wiederöffnung werden
  tatsächlich getestet. Keine automatische Änderung der Projekt-FPS.
- Ein neuer Reparaturversuch löst den vorherigen Kandidaten ab; nach einem
  fehlgeschlagenen Versuch wird niemals versehentlich das vorige Ergebnis als
  neues angeboten. Vorige Prüfdateien bleiben nachvollziehbar erhalten.
- Abbruch ignoriert verspätete Worker-Ergebnisse, insbesondere vor einer
  Projektmutation. Eigenständige Prozesse/Prozessgruppen werden beendet.

## Prüfstand

[Finale Testversion, konkrete Prüfläufe und bekannte Grenzen](CLEANUP-PHASE-2C-TESTS.md).
Vorhandene Phase-2A-/2B-Referenzreihen bleiben unverändert im Prüfumfang.
Zusätzliche Fälle prüfen Standardansicht, Expertenzugriff, unabhängige Automatik,
experimentelles Ja/Nein, echten Ergebnisvergleich, CFR-Übernahme/Abbruch/Undo/
Speichern/Laden, VFR-Sperre, unverändertes Kontrollvideo, profilabhängige MLT-
Bildauswahl, lange NTSC-/AAC-Dateien, veraltete Ergebnisse und Prozessabbruch.
Kein neuer RIFE-Interpolationspfad und kein Push, Merge oder Release.
