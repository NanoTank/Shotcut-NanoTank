# ScrollText – langfristiger Produktbacklog

## Aktuelle Produktentscheidung zum Phase-1C-Abschluss

NanoTank hat „Größe, Position & Drehen“ praktisch für den horizontalen Ticker
geprüft und als ausreichend bestätigt. Vorerst keine eigene Positionssteuerung
in ScrollText. Freiformmasken und Objektverdeckungen zunächst ebenfalls durch
vorhandene Shotcut-Filter realisieren. Die folgenden ursprünglichen Wünsche und
Prioritäten bleiben als historischer Zukunftsbacklog erhalten; sie beauftragen
keine eigene Implementierung und werden durch diese Entscheidung eingeschränkt.
Phase 1C ist einschließlich Schriftgrößen- und Längenfix manuell abgenommen.
Details: [Positionierungsentscheidung](SCROLLTEXT-POSITION.md).

## Ursprünglicher Planungsauftrag

Stand: 25.10.2026. Ausschließlich Zukunftsplanung auf Auftrag von NanoTank;
keine Implementierungsfreigabe. **Keine der hier beschriebenen Funktionen ist
Bestandteil der aktuellen Phase 1B.** Die laufende Phase 1B bleibt auf
Rich-Text-Bearbeitung, HTML-Import/-Export, Geschwindigkeit, Eigenschaften,
Undo/Redo und deren Tests begrenzt. Phase 1A ist implementiert, manuell abgenommen
und committiert; die bestehende Funktionalität und Entscheidungen bleiben erhalten.

Die Erweiterungen bauen auf dem vorhandenen MLT-Producer
`nanotank_scrolltext` auf. Für Kombinationen der Funktionen sollen keine eigenen
Producer entstehen. Grundlage bleibt die
[ScrollText-Architektur](SCROLLTEXT-ARCHITECTURE.md).

## Priorität nach Abschluss der ScrollText-Grundfunktionen

| Reihenfolge | Geplanter Umfang |
|---|---|
| 1 | Rechteckiger Scrollbereich mit freier Position und Größe |
| 2 | Freiformmasken und Maskenimport |
| 3 | Vordergrund-Verdeckung (Occlusion) |
| 4 | Perspektivische Transformation |
| 5 | Fertige Perspektiv-Presets |
| 6 | Bewegte und keyframefähige Masken |

Diese Reihenfolge ist eine Produktpriorisierung, kein bereits beauftragter
Implementierungsplan und keine Neudefinition der aktuellen Phase 1B.

## Frei definierbare Scrollbereiche

Der Text soll künftig auf beliebige sichtbare Bereiche begrenzt werden können,
über das bisherige vollständige Bildfenster hinaus:

- Rechteckige ScrollBox mit frei wählbarer Position und Größe.
- Freiformmasken mittels Polygon oder Bézier-Kurven.
- Import von Graustufen- oder Alphamasken.
- Invertierbare Masken.
- Optional weiche Maskenkanten.

Position, Größe und Maskenkontur sollen vorzugsweise direkt im
Shotcut-Vorschaumonitor bearbeitet werden. Die konkrete Monitorbedienung und
Koordinatenabbildung sind bei Beauftragung dieser Erweiterung festzulegen.

## Vordergrund-Verdeckung (Occlusion)

Ein eigener Maskenmechanismus soll den Text scheinbar hinter Vordergrundobjekten
verschwinden oder hinter ihnen hervorkommen lassen. Die Verdeckung muss
pixelgenau der frei definierten Maskenkontur folgen; eine horizontale
Abschneidelinie genügt nicht.

Verbindlicher Anwendungsfall: Ein Hintergrundbild zeigt Himmel und eine
Berglandschaft. Text läuft von oben nach unten durch den Himmel und verschwindet
hinter der geschwungenen Bergsilhouette. Die frei definierte Verdeckungsmaske
beschreibt die Bergkante und erhält den Hintergrund an der verdeckten Textstelle.
Diese gewünschte Bewegungsrichtung beschreibt einen späteren Anwendungsfall;
sie erweitert den aktuellen Phase-1B-Umfang nicht.

Weitere Anwendungsfälle:

- Text verschwindet hinter Gebäuden oder beliebigen anderen Objekten.
- Text erscheint ausschließlich innerhalb eines Schildes.
- Text kommt hinter einem Vordergrundobjekt hervor oder verschwindet dahinter.

Für statische Bilder genügen zunächst statische Masken. Animierte beziehungsweise
keyframefähige Masken für bewegte Videos folgen erst in einer späteren Erweiterung.

## Perspektivische Textanimation

Eine optionale perspektivische Transformation soll folgende Gestaltungen erlauben:

- Klassischer Star-Wars-artiger Intro-Crawl.
- Text auf schrägen Schildern und perspektivischen Flächen.
- Text, der scheinbar in die Tiefe läuft.

Mögliche Parameter sind Fluchtpunkt X/Y, Neigungswinkel, Perspektivstärke,
Horizontposition, Breite oben/unten und Ausblendung in der Ferne. Die genaue
Parametrisierung ist noch zu entscheiden. Fertige Perspektiv-Presets kommen
nach der grundlegenden Transformation.

Die perspektivische Transformation muss mit Freiformmasken und
Vordergrund-Verdeckung kombinierbar sein.

## Architekturvorgabe für spätere Entscheidungen

Fünf Verantwortlichkeiten bleiben unabhängig voneinander:

| Komponente | Zuständigkeit |
|---|---|
| HTML-/Rich-Text-Inhalt und Formatierung | Dokumentinhalt, Fonts und Textlayout |
| Scrollbewegung und Geschwindigkeit | Bewegung aus Quellzeit und Tempo, unabhängig von der Cliplänge |
| Sichtbereich und Clipping | Bereich, in dem Text sichtbar sein darf; ScrollBox oder Freiform |
| Vordergrund-Verdeckungsmaske | Durch Vordergrundobjekte verdeckte Textpixel |
| Perspektivische Transformation | Räumliche Abbildung und optionale Ausblendung in der Ferne |

Jede Komponente soll separat eingestellt und mit den anderen kombiniert werden
können. Sichtbereich und Verdeckungsmaske dürfen nicht als derselbe untrennbare
Zustand modelliert werden. Eine Perspektive darf weder den HTML-Inhalt noch die
Scrollgeschwindigkeit umschreiben.

Die konkrete Transformationsreihenfolge, Maskenkoordinaten und deren Abbildung
zwischen Dokument, Projektbild und skalierter Vorschau bleiben einer späteren
Architekturentscheidung vorbehalten. Dabei müssen Konturen und Occlusion auch
mit aktiver Perspektive pixelgenau bleiben. Bestehende Regeln zu Quellzeit,
Frame-Snapshots, Alpha, Undo und Projektpersistenz bleiben Grundlage.

Der zukünftige Maskenimport ist ein eigener, ausdrücklich zu beauftragender
Importweg. Er hebt das bestehende Verbot externer Ressourcen und Netzwerkzugriffe
im HTML-Editor und Renderer nicht auf. Die Speicherung importierter Maskendaten
und ihre Portabilität sind vor einer Implementierung festzulegen.

## Spätere Abnahmekriterien

Bei Beauftragung sind insbesondere freie ScrollBox-Geometrie, Polygon-/Bézier-
Konturen, Grau-/Alphamasken, Invertierung und weiche Kanten nachzuweisen. Für
Occlusion dient die geschwungene Bergsilhouette als konkreter Prüffall.
Perspektive ist sowohl allein als auch zusammen mit Sicht- und
Verdeckungsmasken zu prüfen. Vorschau und Export, transparente Ausgabe,
Undo/Redo und Projekt-Roundtrip gehören zu den späteren Nachweisen.

Dies sind geplante Prüfungen, keine ausgeführten Tests. Für diesen
Dokumentationsauftrag sind keine Builds oder Tests erforderlich. Keine Änderung
am Renderer, keine SpeedZoom-Änderung, kein Merge und kein Release.
