# Adaptive Frame Cadence · Phase 2

Copyright (C) 2026 NanoTank.

## Reproduktion

Der eigenständige CLI-Analysator benötigt Linux, FFmpeg/ffprobe und eine
vorhandene lokale Python-Umgebung mit OpenCV und NumPy. Der Prüfstand
verwendet zusätzlich Pillow, GNU `time` und die Phase-1-Fixtures. Den
verbindlichen Phase-1-Snapshot `992d2a2b798688f35c28d333b61cf5fc65528610`
und den Aufbau der Fixtures beschreibt der [Phase-1-Bericht](ADAPTIVE-CADENCE-PHASE-1.md).

```bash
python3 -B extensions/prototypes/adaptive-cadence-phase2/analyze.py \
  build/adaptive-cadence-fixtures/media/T06-lossless.nut /tmp/cadence-plan.json

python3 -B extensions/tests/adaptive_cadence_phase2.py \
  --corpus build/adaptive-cadence-fixtures
```

Der zweite Aufruf erzeugt die unabhängigen Fälle im zentralen Testarbeitsbereich.
`--suite phase1`, `--suite holdout`, `--case` und `--variant` begrenzen den
Lauf. Der Vergleich mit Phase 1 verwendet das Git-Objekt `6c876226`.
`--without-comparisons` führt den Phase-2-Arbeitsablauf allein aus. Die
maschinenlesbaren Ergebnisse bleiben unter
`test-work/reports/<lauf-id>/00-results.json`. Der Analysator bekommt ausschließlich
die Mediendatei. Die Referenzetiketten werden nach Rückkehr des Analysators
für die Bewertung geladen.

## Gewählte Architektur

1. **Native Präsentationszeit.** FFprobe liefert PTS, Zeitbasis und
   letztes Displayintervall. Sequenzielles FFmpeg-Decoding prüft Framezahl
   und PTS gegen diesen Index und liefert native Pixelprüfsummen. Eine
   normalisierte Luminanzansicht mit 480 × 272 Pixeln und zwei gröberen
   Stufen liefert räumlich verteilte Bewegungsmaße. Die Mediane tatsächlicher
   PTS-Schritte dienen der Normierung der lokalen Bilddifferenzen.
2. **Lokale Evidenz.** Oberes Quantil der Luminanzdifferenzen pro Kachel
   bildet ein robustes Bewegungsniveau zu beiden Seiten. Ein Pixelvergleich
   in denselben bewegten Kacheln begrenzt Einflüsse großer ruhiger
   Bildbereiche. SSIM wird für plausible, unvollständig übereinstimmende
   Paare berechnet. Forward-/Backward-geprüfte Lucas-Kanade-Vektoren prüfen
   strittige Fälle. Der Decoder hält elf Analysepositionen im Fenster.
   Der Bericht mit Ereignissen und Plan wächst mit der Framezahl.
3. **Klassifikation und Schutz.** Ein Ereignis ist künstliche Wiederholung,
   mutmaßliche natürliche Wiederholung, Verdacht auf einen fehlenden
   Bewegungszustand, Schnitt, intaktes Original oder uneindeutig. Die
   Konfidenz bewertet vorhandene Evidenz heuristisch. Sie ist keine
   kalibrierte Wahrscheinlichkeit. Mehrere ruhige Schritte schützen eine
   mögliche Haltephase. Schwache Bewegungsumgebung führt zur Enthaltung.
   Lokale wiederkehrende Abstände werden im Plan protokolliert.
4. **Freigabe.** Die isolierte Qualifikation benötigt wenigstens drei
   zeitlich verteilte, hoch bewertete Vorschläge mit gültigen Ankerpaaren.
   Schnitt- und Ruhegrenzen, ungültige Bildgeometrie und ein unbekanntes
   Videoende begrenzen die Vorschläge. Eine Freigabe gilt für die
   ausgewiesenen Interpolationsslots. Die Prüfung deckt auch die Zahl der
   trotz Detektorbefund beibehaltenen Originalbilder ab.
5. **Zeitmodell.** Jeder native Ausgabeslot behält seine rationale PTS und
   Displaydauer. Schätzungen latenter Aufnahmezeiten nutzen ohne belastbares
   Modell den nativen PTS mit lokalem Suchintervall. Eine Wiederholung kann
   die geschätzte Aufnahmezeit ihres vorhergehenden Ankers erben. Für die
   optionale ursprüngliche CFR werden mehrere Ortslagen und Raten geprüft.
   Erst ein ausreichend eindeutiges, durch konsistente Wiederholungspositionen
   bestätigtes Raster liefert einen alternativen CFR-Plan. Beide Pläne
   verwenden den ursprünglichen Clipbeginn und das ursprüngliche Clipende.
   Die Tonspur behält ihre Zeitbasis. Bei ursprünglich variabler Aufnahme
   bleiben verlorene Aufnahme-PTS prinzipiell unterbestimmt.

Ein einzelnes identisches Bild zwischen unterschiedlichen Nachbarn kann
von einer Konvertierung oder einer absichtlichen Wiederholung stammen.
Allein aus vollständig statischem Bildinhalt lässt sich der Unterschied
nicht ableiten. Ausgaben mit zu schwacher Evidenz behalten das Original
im entsprechenden Slot. Farbänderungen bei gleicher Luminanz und schwache
Schnitte stellen zusätzliche Grenzen der Analyse dar.

### Schnittstelle für spätere Interpolation

Das JSON hat Schema `1`. `source_sha256` und `video_stream` identifizieren
die Medienquelle. `slots` enthält `keep` mit Quellindex und `interpolate`
mit Ziel-PTS, Ankerindizes, nativen Anker-PTS, den für die Interpolation
gewählten Ankerzeiten und dem rationalen Faktor
`alpha = (target_pts - left_pts) / (right_pts - left_pts)`.
`anchor_clock` kennzeichnet native Präsentationszeiten oder geschätzte
CFR-Aufnahmezeiten. `protected_holds`, `scene_cut_indices` und
`qualification` begrenzen den Auftrag. Der optionale CFR-Plan kann
Zielslots zur Prüfung markieren. Ein späterer Backendadapter muss die
Quellidentität prüfen, originale Anker über den Quellindex adressieren,
`alpha` genau übernehmen und pro Slot das geplante Ausgabeintervall
erhalten. Phase 2 liefert Plan und Diagnose. Die Messwerte beschreiben
daher die geplanten Operationen und Zeitachsen, keine gerenderte Reparatur.

## Bestandsprüfung des FrameRepair-Workers

Die ursprüngliche Automatik verlangt je nach Rate durchgängige 2er- oder
5er-Muster, einschließlich Framezahl und vollständiger Pixelgleichheit an
jeder vorgesehenen Musterposition. Zusätzlich sperrt sie Eingaben mit
beinahe identischen Bildern. T04 scheitert auch am CFR-Zeitvertrag.
Die Tabelle verwendet die tatsächlich gespeicherten Befunde aus Phase 1.
Die Einordnung unterscheidet den Reparaturbedarf von der Sicherheit einer
Entnahme auf Basis dieses alten Verfahrens.

| Fall | Konkreter Befund des alten Workers | Einordnung |
| --- | --- | --- |
| T01 | Nahezu identische Bilder, kein eindeutiges Muster, 25 fps außerhalb der Reparaturraten | Korrekte Ablehnung des intakten CFR-Clips |
| T02 | Nahezu identische Bilder, kein eindeutiges Muster, 599 Bilder sind kein vollständiger 5er-Zyklus | Triage-Fehlablehnung trotz 84 exakten künstlichen Kopien. Die alte Entnahmeregel bleibt unpassend |
| T03 | Nahezu identische Bilder, kein eindeutiges Muster trotz 600 Bildern. Zusätzliche natürliche Wiederholungen brechen die globale Phasenprüfung | Triage-Fehlablehnung trotz 103 exakten künstlichen Kopien. Ein selektiver Plan kann die Stillstände schützen |
| T04 | 492 auffällige PTS, nahezu identische Bilder, kein Muster und Abweichung vom angenommenen CFR-Laufzeitraster | Korrekte Ablehnung des intakten VFR-Clips |
| T05 | Nahezu identische Bilder, kein eindeutiges Muster und 599 Bilder | Reparaturbedarf. Für die globale Entnahme fehlt ein belastbares ursprüngliches CFR-Raster |
| T06 | Nahezu identische Bilder, kein eindeutiges Muster und 599 Bilder | Reparaturbedarf. 29 ausgelassene Originale begrenzen die Rekonstruktion aus Wiederholungsentnahme |
| T07 | Nahezu identische Bilder, kein durchgehendes Duplikatmuster | Korrekte Ablehnung des intakten CFR-Clips mit Holds |
| T08 | Nahezu identische Bilder, kein eindeutiges Muster und 599 Bilder | Reparaturbedarf. Übergänge zwischen mehreren Kadenzmustern und 80 ausgelassene Originale machen die globale Entnahme unsicher |

## Messvertrag

Precision, Recall und F1 werten sämtliche künstlichen Wiederholungen aus.
Fehlalarme in natürlichen Holds und sonstigen Originalbildern werden
getrennt ausgewiesen. Für die Zusatzsicht auf Beobachtbarkeit legt die
Ground Truth als unabhängigen Proxy eine analytische
Objektverschiebung von mindestens vier Pixeln zwischen Zielbildern
derselben Szene zugrunde. Die kleinere Gruppe und verwechselbare
Einzelfälle bleiben in den Gesamtscores erhalten. Die Zusatzsicht ist
eine geometrische Näherung für Beobachtbarkeit, insbesondere unter starker
Kompression.

Die Auswertung misst auffällige Bewegungszustände gegen analytische
Verschiebungsfehler über drei Pixeln, gegen überhöhte Vorwärtsschritte
und gegen tatsächlich ausgelassene Quell-IDs. Fehler latenter Zeitpunkte
werden in Millisekunden gegen die ursprünglichen PTS ermittelt.
Änderungen an der Zeitachse messen wir unabhängig davon an Slot-PTS,
Intervallen, Start und Ende. Die unabhängigen achtsekündigen
Fixtures verwenden eigene Szenen, Bewegungsprofile, Timingfolgen,
Quellraten und Encoderparameter. Drei Objekte können gleichzeitig
verschieden stark und in verschiedene Richtungen laufen. Eine
sehr langsame Passage ist in H02 enthalten. H04 enthält zwei
absichtliche, visuell nicht sicher unterscheidbare Einzelwiederholungen.
Die vier Rezepte wurden ohne Auswertung zur Detektoroptimierung eingefroren.

## Geprüfter Zwischenstand 2A

Der Detektor und das Zeitmodell wurden auf 24 Phase-1-Eingaben geprüft.
Verlustfrei wurden 543 von 566 künstlichen Kopien erkannt, bei hochwertigem
H.264 530 und bei niedrigbitratigem H.264 524. Es gab zwei natürliche
Fehlalarme in der niedrigen Stufe. Die intakten Kontrollclips erhielten keine
Interpolationsaufträge. Quell-PTS und Clipenden blieben in allen Plänen
exakt gleich. Kein Auftrag überspannte einen bekannten Schnitt. Die
Vollauswertung dieses Schritts steht lokal unter
`test-work/reports/4158fccbf0d84167bcf5f0e90fff8cf9/00-results.json`.
