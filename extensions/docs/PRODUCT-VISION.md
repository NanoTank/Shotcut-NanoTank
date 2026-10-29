# ShotcutNanoTank – Produktvision und Entscheidungsprotokoll

**Stand:** 25.10.2026 – ScrollText Phase 1A technisch geprüft; Stopp vor Phase 1B
**Projekt:** privates Repository `NanoTank/shotcut`, lokale Arbeitskopie `~/Projekte/ShotcutNanoTank`
**Zweck:** Dauerhafte, gemeinsame fachliche und gestalterische Grundlage für ChatGPT und Codex – unabhängig vom Gesprächskontext.
**Verbindlichkeit:** Aktuelle, ausdrücklich abgestimmte Entscheidungen gehen älteren Chat-Aussagen, Zwischenständen und Experimenten vor. Technische Ist-Zustände und WIP stehen zusätzlich in `extensions/docs/SESSION-HANDOFF.md` und `STATUS.md`.

## Aktuelle Entwicklungsfreigabe: ScrollText Phase 1A (25.10.2026)

NanoTank akzeptiert Phase 0 und die Architektur mit eigenem nativen Producer
`nanotank_scrolltext` plus QTextDocument/QPainter. Phase 1A ist als minimale
End-to-End-Integration mit festem HTML-Beispiel, Transparenz, vertikalem Lauf,
eigenem Clip, Quellzeit/Trim/Split, Persistenz und echtem Export beauftragt und
technisch geprüft. Bericht: [SCROLLTEXT-PHASE-1A.md](SCROLLTEXT-PHASE-1A.md).
Noch kein vollständiges ScrollText-Feature und keine manuelle visuelle Abnahme.
Nach diesem Nachweis stoppen; Editor, Import, Ticker und Phase 1B erst nach neuer
Freigabe. SpeedZoom unverändert. PR #3 ist bereits durch NanoTank gemergt;
ältere offene-PR-/Phase-0-Schranken darunter sind historische Entscheidungsstände.

## Abschließende Benutzerabnahme und Veröffentlichung

NanoTank hat die Review-AppImage erfolgreich mit eigenen Clips geprüft und
Effekt/Bildqualität ausdrücklich freigegeben. Native extreme-Wirkung und
vereinfachte SpeedZoom-Bedienung sind bestätigt. Der fertige Quell-/Test-/Dokustand
wird auf feature/speedzoom-p2 / PR #3 veröffentlicht; Merge ausschließlich durch
NanoTank nach Prüfung auf GitHub. Keine weiteren Funktions- oder Performanceänderungen.

Bekannte Kubuntu-Einschränkung: **„Alte Videoausgabe verwenden“** ist bei der
Review-AppImage erforderlich (Einstellungen → Player; Neustart). Im enthaltenen
deutschen Katalog ist der Eintrag noch unübersetzt und kann **“Use Old Video Output”**
heißen. Die neue Videoausgabe ist nicht als funktionsfähig abgenommen.
Deutscher Katalog geprüft und ladbar; neue SpeedZoom-Texte sind teilweise Englisch.
Keine vollständige Lokalisierung oder Behebung des neuen Backends behaupten.

## 1. Grundprinzipien

- **Neue Funktionen vor Performanceoptimierung (verbindlich, 24.10.2026):**
  Funktionale Stabilität und freigegebene Bildqualität haben Vorrang. Längere
  AE-Warp-Exporte sind akzeptabel. Begonnene einfache Optimierungen sauber
  abschließen; keine umfangreichen Thread-Benchmarkreihen, CUDA-Implementierungen
  oder aufwendigen Performance-Experimente ohne neuen ausdrücklichen Auftrag.
  Danach Vorschau, Export/Audio, Presets/Custom, Speichern/Laden und Undo/Redo
  absichern, notwendige Regression/AppImage abschließen und Benutzerprüfung
  bereitstellen. Qualität oder Funktionalität niemals für Geschwindigkeit reduzieren.


- **Native Integration:** Eigene Erweiterungen gehören in denselben Shotcut-Fork, in die regulären Shotcut-Eigenschaften und in dieselbe AppImage. Keine umständlichen externen Filterketten oder zusätzlichen Arbeitsschritte für Standardübergänge.
- **Intuitive Bedienung:** Clips auf der Timeline überlappen, Übergang auswählen, bei Bedarf anpassen. Fortgeschrittene Parameter können unter „Erweitert“ liegen.
- **Gestalterische Kontrolle:** Geschwindigkeit, Zoom, Bewegungsunschärfe und Verzerrung müssen je nach Quellmaterial einstellbar sein. Das Beispielvideo definiert eine erreichbare Optik, keine fixen Zahlen.
- **Presets:** Sinnvolle mitgelieferte und möglichst eigene speicherbare Presets sind erwünscht; UI und Persistenz dafür sind noch zu entwerfen bzw. zu bestätigen.
- **Kompatibilität:** Bestätigte P0-/P1-Funktionalität und ältere Projektdateien nicht stillschweigend anders interpretieren. Neue Effektstile oder geänderte Geometrien bei Bedarf explizit versionieren.
- **Qualität vor Testmenge:** Erst einen kleinen visuellen Prototyp begutachten und freigeben, danach native Integration, Optimierung, große Testmatrix und AppImage. Ein grüner Test allein ist keine optische Abnahme.
- **Git-Disziplin:** `master` für Upstream; `main` nur per geprüftem PR; kein automatischer Merge/Release. Keine lokalen, uncommitteten WIP-Dateien überschreiben. Commits ausschließlich mit Git-Identität `NanoTank` und der bereits konfigurierten Noreply-Adresse.

## 2. SpeedZoom / Warp Zoom

### 2.1 Bereits bestätigt

- SpeedZoom P0 und P1 sind in `main` integriert. P1 bietet den bestehenden zentrierten Zoom; dessen bisherige Projekte dürfen nicht unbemerkt verändert werden.
- Transition über die normale Überlappung zweier Clips auf derselben Spur mit normalem Übergangseigenschaften-Panel. Audioverhalten erhalten.
- Die **bisherige P2-Streak-/Advektionsimplementierung ist gestalterisch nicht freigegeben**. Die bisherigen Versuche erzeugten erst zu schwachen Blur, später separat aufgelegt wirkende Streifen und keine überzeugende echte Warp-Kamerabewegung.

### 2.2 Verbindliches optisches Ziel

Referenz ist das vom Nutzer bereitgestellte Video *„Warp Zoom Transition Tutorial in After Effects – Zoom Warp Transition“* sowie dessen Screenshot. YouTube-Link: https://www.youtube.com/watch?v=VkhNSmjYvOE. **Nicht die Bedienweise von After Effects kopieren, sondern dessen konkrete Bildwirkung in Shotcut reproduzieren.**

- Auf Clip A scheinbar stark beschleunigend zufahren; nach dem Bildwechsel den Eindruck der räumlichen Bewegung in Clip B fortsetzen und dann zur normalen Ansicht gelangen.
- **Das gesamte Motiv** wird durch die Bewegung verzerrt, radial gestreckt und gleichzeitig sichtbar unscharf. Geschwindigkeitsstreifen sollen organisch aus transportierten Bildkonturen entstehen, **nicht als unabhängige dekorative Schicht**.
- Bei hoher Stärke darf die Szene am Höhepunkt nahezu unkenntlich werden; bei geringer Stärke soll sie erkennbar bleiben. Der Anwender entscheidet anhand seines Materials.
- Der typische Eindruck kann eine relativ gut erkennbare Bildmitte und extrem gezogene Ränder enthalten. Vollständige Unkenntlichkeit ist **eine Option**, keine Pflicht für jedes Preset.
- Weiche, zeitlich integrierte Bewegungsunschärfe und zusätzliche radiale Linsenverzerrung gehören zum angestrebten Verhalten; Randauffüllung muss große Transformationsschritte zuverlässig behandeln.
- Übergänge von ca. **0,7–1 Sekunde** sind wichtige Referenzfälle. Längere Überlappungen bleiben möglich und müssen durch Geschwindigkeits-/Kurvenparameter sinnvoll gestaltbar sein.

### 2.3 Referenzbeobachtungen aus dem Tutorial (noch zu kalibrieren)

- Clip A: Scale etwa **100 % → 300 %**; Clip B: etwa **25 % → 100 %**. Anders als die bisherige symmetrische P1-Geometrie.
- Transform Motion Blur etwa **Shutter Angle 360°**.
- Motion Tile mit etwa **400 %** Randbereich und **Mirror Edges**.
- Optics Compensation / Reverse Lens Distortion, beispielhaft FOV bis etwa **160**.
- Kurze, sehr steile Beschleunigungs-/Abbremskurven nahe dem Schnitt; ca. zehn Frames je Zoomhälfte bei 30 FPS als bisherige Beobachtung.

Diese Werte sind **Referenz-Indizien, keine gesicherte pixelgenaue Rekonstruktion** von AE-Effektreihenfolge, Belichtungsdetails, Linsenformel oder vollständiger Animation.

### 2.4 Bedienkonzept (native Integration vorhanden, vereinfacht)

Eine normale Shotcut-Transition, mit wenigen primären Reglern und optionalen erweiterten Einstellungen:

- Wechselpunkt und Übergangsdauer (Dauer weiterhin durch Timeline-Überlappung).
- Separate Zoom-Geometrie für **Clip A** und **Clip B**; B-Startskala muss auch kleiner als 1× sein dürfen.
- Motion Blur / Belichtungsintensität, Geschwindigkeit bzw. Beschleunigungskurve.
- Warp-/Linsenverzerrungsstärke, gegebenenfalls Shutter Angle und Randbehandlung als erweiterte Parameter.
- Parameter sollen die Bildwirkung steuerbar machen, ohne dass Anwender mehrere Filterketten manuell zusammenbauen müssen.
- Die drei Prototyp-Presets **`gentle`, `reference`, `extreme`** sind visuell akzeptiert und als funktionales Konzept zu erhalten. Die Werte müssen nach Presetwahl individuell veränderbar sein; Anwender sollen passende Einstellungen später möglichst als eigene Presets speichern können. Der Offline-HTML-Parametereditor ist noch keine live steuerbare native Shotcut-UI.

Die native UI bietet Presets, separate A/B-Skalen, Motion Blur und Linsenstärke sowie
weitere frei editierbare Werte unter „Advanced“. Parameteränderungen ergeben Custom.
Eigene speicherbare Presets sind weiterhin offen. Die Versions-/Stilauswahl entfällt
auf ausdrücklichen Wunsch; der Übergang heißt ausschließlich **SpeedZoom**.

### 2.5 Visuell freigegebener Prototyp und nächste Freigabeschranke

- Entwicklung auf `feature/speedzoom-p2`, PR #3; **nicht mergen**.
- Lokaler Offline-AE-Prototyp unter `extensions/prototypes/ae-warp/`, insbesondere die **v2**-Vergleichsseite `build/ae-warp-study-v2/index.html` (Stand aus der Codex-Übergabe). Studie: etwa 26 Frames, 30 FPS, getrennte A-/B-Skalen, Transform-Motion-Integration, gespiegelte Ränder, radiale Linse.
- Lokal existieren uncommittete WIP-Dateien. `SESSION-HANDOFF.md` und `STATUS.md` sowie `git status` im **lokalen** Checkout vor jeder Änderung lesen; GitHub-Stand kann abweichen.
- **Visuelle Freigabe erteilt am 24.10.2026 durch NanoTank:** Die vorhandene AE-Warp-v2-Vergleichsseite mit `gentle`, `reference` und `extreme`, der direkte Tutorial-/Prototypvergleich und die Einzelbilder entsprechen dem gewünschten Effekt. Die Bildwirkung des `reference`-Presets wurde ausdrücklich als dem Tutorial entsprechend bestätigt; die Presets und frei veränderbaren Werte sind ebenfalls erwünscht. **Den freigegebenen visuellen Charakter nicht durch neue eigenmächtige Effektkonzepte ersetzen.**
- Vergleichsmaterial lokal: `build/ae-warp-study-v2/index.html`, `build/ae-warp-study-v2/original-vs-prototype-loop.mp4`; untersuchte Positionen 0/2, 6/11, 12/13/14 und 23/25. Die Referenz hat unterschiedliche Quellzeitpunkte; das Tutorial enthält Bewegung, die Studie arbeitet teilweise mit Standbildern. Die visuelle Freigabe behauptet daher weder Pixelidentität noch bereits funktionierende native Videowiedergabe.
- **Native visuelle Abnahme am 24.10.2026 erteilt:** NanoTank hat eigene bewegte Clips und einen vollständigen Export mit `extreme` geprüft und die Bildwirkung ausdrücklich freigegeben. Keine weiteren gestalterischen Änderungen. Technische Performance-/Qualitäts-/AppImage-Abnahme bleibt getrennt; PR #3 bleibt bis zur ausdrücklichen Merge-Freigabe offen.
- Der gezielte `check.py`-Fehler wurde durch ein geeignetes strukturiertes Testbild behoben; die freigegebene Renderer-Bildwirkung wurde dafür nicht verändert.
- P3: Eine **kurze A/B-Überblendung um den Switch** (früher ungefähr 150–200 ms bei zwei Sekunden Übergang diskutiert) bleibt eine spätere, separate Designentscheidung. **Noch nicht implementieren**; konkrete Dauer und Steuerung nicht abschließend festgelegt.

### 2.6 Verbindliche Vereinfachung nach nativer Abnahme

- **Ausschließlich der freigegebene AE-Warp-v2-Algorithmus wird als SpeedZoom verwendet.**
  Keine V1/V2-Auswahl, keine Versionsnummer im Übergangsnamen, kein Legacy-Renderpfad.
- gentle/reference/extreme und Custom bleiben vollständig erhalten, ebenso alle
  frei editierbaren V2-Parameter. Neuer SpeedZoom verwendet das reference-Preset.
- Die ältere Vorgabe eines weiter wählbaren, bildgleichen V1-Pfads ist ausdrücklich
  ersetzt. Alte Projekte müssen sicher öffnen; ihre Bildwirkung darf sich durch
  die dokumentierte Migration zu V2 ändern. Das ist eine bewusste Produktentscheidung.
- Migrationsregel `v1-to-v2-1`: Switch und Überlappungsdauer erhalten; A 1→alter
  Zoomfaktor, B Kehrwert des Zoomfaktors→1; alter Motion-Blur-Wert wird übernommen,
  übrige Werte aus reference. Faktor auf den bisherigen Bereich 1–12 begrenzt;
  bei fehlenden Werten historische Defaults 3 / 0,6. Vorhandene V2-Werte haben Vorrang.
  Linse/Kurven und B-Geometrie sind neu; auch alter Blur 0 bedeutet keine alte P1-Optik.
- Migrierte Einstellungen werden als Custom mit Herkunftskennung angeboten;
  die UI weist auf die geänderte Bildwirkung hin. Originale zoom/motion_blur-Werte
  bleiben als Herkunftsdaten erhalten. Nach Parameteränderung werden aufgelöste
  V2-Werte gespeichert; unverändert gespeicherte alte Dateien werden beim nächsten
  Laden erneut deterministisch abgebildet. Kein erzwungenes Überschreiben alter Dateien.
- V1-Abhängigkeiten vor Entfernung prüfen. Historische Testquellen bleiben erhalten;
  ihre alte Bildgleichheitsanforderung ist durch den neuen Migrationsvertrag ersetzt.

### 2.7 Performancearbeit ohne Änderung der Gestaltung

Freigegebene native Renderquelle und Presetwerte werden als unveränderte Referenz
mit SHA-256 gesichert. Optimierungen müssen bytegleiche RGBA-Ausgaben anstreben;
minimale unvermeidbare Abweichungen sind ausdrücklich zu begründen und auszuweisen.
Keine Verringerung der Samplezahl, Mipmap-Qualität, Bewegungsunschärfe oder Linse.
Zuerst kurze Messung und begrenzter Plan; danach einzelne nachprüfbare Optimierungen.
Die neue Priorität vom 24.10.2026 beendet weitere Performanceexperimente nach
Abschluss der bereits begonnenen einfachen Stufe; Funktionalität/Regression/AppImage
folgen jetzt direkt. Die zuvor gewünschte Threadskalierungsreihe ist zurückgestellt.
Erst anschließend volle Regression, echte Video-/Audioexporte, Persistenz/Undo und
AppImage-Prüfungen. Kein automatischer Merge oder Release.

## ScrollText: verbindliche Spezifikation und Phase-0-Grenze (25.10.2026)

Die neue ScrollText-Spezifikation v1.0 ersetzt die früher offene Abspann-/Ticker-
Konzeptfrage. Vorgesehen ist ein eigener transparenter Rich-Text-Clip mit vier
Richtungen, konstanter Quellzeitgeschwindigkeit, nahtlosem Loop/Abstand, WYSIWYG,
HTML-Import/-Export, eingebettetem Dokument, Persistenz und Undo/Redo. Später
Region/Balken und sichere Daueranpassung, dann Regression/AppImage gemäß A–J.
Aktuell ausdrücklich nur Phase 0 autorisiert. Architekturentscheidung unter
SCROLLTEXT-ARCHITECTURE.md; Phase 1 benötigt neue Freigabe. SpeedZoom unverändert.
Die folgenden älteren Abspann-Konzeptnotizen sind durch diese Spezifikation ersetzt.

## 3. Abspann / Ticker / Laufschrift – eigenständiges Thema

**Konzeptphase; nicht als implementiert betrachten.**

- Abspann oder Ticker soll auf einer **eigenen Videospur** laufen, sodass der Hintergrund frei gewählt werden kann: Schwarz, Standbild oder Bewegtbild. Transparenter Hintergrund bzw. Alpha ist dafür erforderlich.
- Ein Abspann muss **unterschiedliche Schriftarten** und **unterschiedliche Formatierungen innerhalb desselben Textes** unterstützen, insbesondere eigene Fonts für Überschriften und individuelle Styles für einzelne Abschnitte.
- Eine **HTML-Datei als Vorlage** wurde als mögliche Gestaltungslösung diskutiert, aber **noch nicht entschieden**. Ziel sind vielfältige Layouts ohne komplizierte Bedienung.
- Die genaue Implementierungsform (Generator, Filter, Clip-Quelle, HTML-Renderer), Animationen, Timing, UI und Speicherung sind **offene Architekturfragen**, nicht vorweggenommen.
- Weitere Anforderungen zuerst gemeinsam konzipieren; **keinen Code beginnen**, bis Funktionsweise und Bedienkonzept feststehen.

## 4. Bewusst verworfene bzw. nicht freigegebene Ansätze

- Blur nur in einem schmalen Fenster um den Switch: zu spät / zu schwach.
- Unabhängiger radialer Shutter-Span mit frühem 1×-Clamping: Blur verdeckte den wahrnehmbaren Zoomfortschritt.
- Dominanter unverzerrter Bildkern mit gemitteltem Blur: bei 60/100 % zu schwach.
- Separate Content-Streak-Schicht bzw. reine Peak-Advektion: wirkt künstlich aufgesetzt und nicht wie eine reale schnelle Kamerabewegung.
- „Bei 100 % muss immer das ganze Bild unkenntlich sein“ als unveränderliche Vorgabe: **ersetzt durch frei einstellbare Stärke** und die konkrete AE-Referenz.
- Weitere vollständige Produktions-Builds nach kleinen optischen Änderungen **ohne** vorherige visuelle Abnahme: vermeiden.

Historische Experimente dürfen als Dokumentation erhalten bleiben, gelten aber nicht als aktuelle Produktanforderungen.

## 5. Zusammenarbeit, Feedback und Pflege

1. Nutzer beschreibt zunächst Wirkung und Bediengefühl, gern auch untechnisch.
2. ChatGPT formuliert **mehrere plausible Interpretationen**, Unterschiede und offene Annahmen, statt sofort einen Implementierungsalgorithmus festzuschreiben.
3. Soweit möglich Referenzvideo, Skizze, Testbilder oder kurzer **sichtbarer Prototyp**. Bei fehlender Vorlage durch gezielte Varianten und Negativbeispiele schrittweise klären.
4. NanoTank entscheidet anhand der Optik. Erst danach Codex mit einem **kleinen, klar abgegrenzten Auftrag** betrauen.
5. Nach **erfolgter visueller Freigabe des Offline-Prototyps** schrittweise native Integration, gezielte Tests, Review-AppImage und **eigene manuelle Abnahme der integrierten Version**; Merge ausschließlich nach Zustimmung.
6. Dieses Dokument nach **wesentlichen, bestätigten gestalterischen Entscheidungen** fortschreiben. Nicht jede Spekulation zur Anforderung erklären; offene Fragen sichtbar lassen. Technische Zwischenstände in `SESSION-HANDOFF.md` und `STATUS.md` aktualisieren.
7. Für neue Chats dieses Dokument und technische Übergabe lesen. Eine Chat-Zusammenfassung ersetzt **keine** Projektdatei.

**Pflegeregel:** Entscheidungen im Abschnitt „bestätigt“ nur nach ausdrücklicher Nutzerfreigabe ändern. Frühere Varianten im Abschnitt „verworfen“ knapp erhalten. Bei jeder relevanten Änderung Datum und Status angeben. Keine eigenständigen Git-Merges oder direkten Änderungen an `main`.

## 6. Nächste fachliche Entscheidungen

- **AE-v2-Studie visuell freigegeben.** Ihre Bildwirkung und die drei Presets gelten als Referenz für die native Umsetzung.
- Native extreme-Bildwirkung und vereinfachte SpeedZoom-UI sind bestätigt. Einfache Optimierungsstufe abschließen; weitere Performancearbeit zugunsten funktionaler Stabilität zurückstellen.
- Funktionale Regression, Video/Audio, Persistenz/Undo und AppImage technisch prüfen und einen Reviewstand für NanoTank bereitstellen. Der gezielte check.py-Test ist bereits korrigiert.
- P3-Crossfade erst nach Abschluss der P2-Warp-Optik.
- Abspann-/Ticker-Konzept getrennt weiterentwickeln.

---

*Dieses Dokument hält die gemeinsamen Absichten fest. Keine automatische technische Abnahme, keine Aussage über bereits implementierte Features.*
