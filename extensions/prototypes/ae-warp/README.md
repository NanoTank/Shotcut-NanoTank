# AE-Warp: visueller Prototyp, noch nicht freigegeben

Dieser Ordner enthält ausschließlich eine kleine Offline-Referenzstudie.
Er wird nicht in Shotcut, MLT oder eine AppImage eingebaut. Der native Dienst,
die Bedienoberfläche, Projekte, Undo/Redo, Audio und der Linux-Prioritätsfix
werden in dieser Phase nicht verändert. Keine vollständige CI-/AppImage-Matrix
vor visueller Freigabe durch NanoTank. Prototype-Pushes verwenden `[skip ci]`.

## Warum die bisherige Architektur die Referenz verfehlt

| Bisherige P2-Fassung | Beschriebene AE-Effektkette |
|---|---|
| A 1→Z, B Z→1; B bewegt Details wieder zur Mitte | A 1→3, B 0,25→1; beide Skalierungen wachsen |
| Helligkeitsmaxima über rekursive Halbauflösungs-Pässe | Gewichtete zeitliche Integration tatsächlicher Transformationen |
| Peak-Pooling, Screen und advektive Radiuskennlinie | Transform-Shutter und eine separate optische Linsenabbildung |
| Künstlerisch verlängerter räumlicher Span | 360° Shutter entspricht einem Frame Belichtungsdauer |
| Keine Spiegelränder erforderlich, weil Scale ≥1 | Scale 0,25 benötigt vergrößerte, gespiegelte Quellunterstützung |
| Langer 3-s-Abnahmetest | Kurze wesentliche Bewegung etwa 10 Frames je Seite bei 30 FPS |

Ein längerer Max-Schweif plus Advektion ist kein Ersatz für diese Effektkette.
Der neue Prototyp hat weder Peak-Pooling noch Highlight-Selektion, Screen,
separate Streak-Layer oder eine Überblendung zwischen A und B.

## Was aus der Aufgabenbeschreibung übernommen ist

- 26 Frames / 30 FPS = 0,867 s; harter Schnitt von A/Frame 12 auf B/Frame 13.
- A: Scale 100→300 %, wesentliche Bewegung Frame 2–12.
- B: Scale 25→100 %, wesentliche Bewegung Frame 13–23.
- Shutter 360° = 1/30 s; 48 gleichgewichtete zeitliche Mittelpunkts-Samples.
- Gespiegelte Tiles, explizit auf 400 % Breite/Höhe begrenzt und geprüft.
- FOV 0→160→0, zusätzliche Linsenabbildung um die Bildmitte.
- Scharfe, unveränderte Anfangs-/Endbilder. Kein A/B-Blend, keine Dekorstrahlen.
- Dieselben Testkarten und NASA-Motive/Ausschnitte wie im bisherigen Vergleich.
  Die Fotos sind statisch; getestet wird Transform-Bewegung, nicht Bewegung
  innerhalb des Videomaterials. Credits/Hashes: `../../tests/visual-media.json`.

## Noch offene Referenzdetails und ausdrücklich vorläufige Annahmen

Der konkrete Tutorial-Link bzw. das Referenzsegment ist noch nicht bestätigt.
Die Titelsuche ergab als **unbestätigten Kandidaten**:
[Smertimba Graphics: Warp Zoom Transition Tutorial in After Effects](https://www.youtube.com/watch?v=VkhNSmjYvOE).
Das Video konnte über den Webzugriff nicht abgerufen/visuell angesehen werden.
Es wird keine Übereinstimmung mit diesem Video behauptet.

Unbekannt sind die numerischen Geschwindigkeitsgraphen, die vollständige
Effektreihenfolge/Precomp-Struktur, Shutter-Phase, FOV-Orientierung, Resize und
Optimal-Pixels. Für die Studie gilt:

- A-Kurve `1+2*p^4`, B-Kurve `0.25+0.75*(1-(1-p)^4)`. Das ist eine ausdrücklich
  vorläufige Spitzen-Geschwindigkeit, keine aus dem Tutorial rekonstruierte Kurve.
- Zentrierter Shutter (Phase −180°), am jeweiligen Clip begrenzt und neu normiert;
  keine Abtastung des anderen Clips oder Extrapolation über gültige Phasen.
- FOV pro ausgegebenem Frame fest; nur die Scale-Transformation wird über den
  Shutter integriert. Das entspricht der untersuchten Transform-Blur-Effektstufe,
  nicht zusätzlichem Motion Blur aus zeitlich abgetasteter Linsenanimation.
- Beide Reihenfolgen werden getrennt gezeigt:
  `Tile → Transform mit Shutter → Lens` und `Tile → Lens → Transform mit Shutter`.
  Zweitere sampelt die bereits optisch verzerrte Ebene pro Transform-Zeitpunkt.
- Linsenmodell: inverse äquidistante Fisheye-/Rectilinear-Abbildung mit
  erhaltener Zentralbrennweite, horizontalem FOV und
  `f=(width/2)/tan(FOV/2)`, `r_source=f*atan(r_output/f)`.
  FOV 0 ist Identität. Dies ist ein explizites geometrisches Modell, **keine
  nachgewiesene Implementierung der proprietären Adobe-Optics-Compensation**.
  Adobe dokumentiert Wirkung und Optionen, aber dort keine Pixelgleichheitsformel.
- Bilineare Interpolation in Premultiplied-RGBA. Eine kleine Box-Mipmap bis 4×
  verhindert unnötiges Aliasing beim verkleinerten B; keine Highlight-Verstärkung.
  Keine Vorgabe für spätere native Qualität/Performance; diese Phase ist unoptimiert.

Ein genauer Abgleich braucht das bestätigte Referenzsegment und idealerweise
AE-Vergleichsframes derselben Motive. Der aktuelle Vergleich ist **P1 / bisheriges
P2 / neuer Kandidat**, kein behaupteter AE-Original-vs.-Nachbau-Vergleich.

Primärquellen für die Begriffe und Einheiten:

- [Adobe: Shutter Angle und Phase](https://helpx.adobe.com/after-effects/using/assorted-animation-tools.html)
- [Adobe: Transform und Optics Compensation](https://helpx.adobe.com/after-effects/using/distort-effects.html)
- [Adobe: Motion Tile, Output Size und Mirror Edges](https://helpx.adobe.com/after-effects/using/stylize-effects.html)
- [GitHub: CI für den Prototyp gezielt überspringen](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/skip-workflow-runs)

## Reproduktion und Betrachtung

Voraussetzung: Python/NumPy, vorhandene FFmpeg-/MLT-Testlaufzeit sowie die
bisherigen lokalen visuellen Eingangsdaten. Keine Installation in Produktivsoftware.

```bash
python3 extensions/prototypes/ae-warp/check.py
python3 extensions/prototypes/ae-warp/reference.py
python3 extensions/prototypes/ae-warp/compare_mlt.py
```

Standard: `build/ae-warp-prototype/{card,photo}/review.html`.

- `comparison-loop.mp4`: P1 / bisheriges P2 / neuer Kandidat mit Lens nach Transform.
- `ablations-loop.mp4`: neue Scale+Tile / zusätzlich Shutter / zusätzlich Lens.
- `effect-order-loop.mp4`: Lens nach / vor Transform.
- PNG-Einzelbilder einschließlich Frame 12/13 direkt vor/nach dem Schnitt.
- `parameters.csv`, `manifest.json`: tatsächliche Frame-Parameter und Annahmen.

Alle Varianten nutzen identische Motive, Dauer und Schnittposition. Die alten
nativen Baselines bleiben ausdrücklich auf ihrer alten 1→3→1-Geometrie; die
abweichende Geometrie des Kandidaten wird nicht versteckt. Baselines werden nur
viermal klein gerendert; das ist keine vollständige Integrations-/CI-Testmatrix.

Die fokussierten Checks prüfen A-/B-Skalierungswerte und gemeinsame Bewegungs-
richtung, Mirror-Koordinaten, endliche 400-%-Unterstützung, scharfe Endpunkte,
Premultiplied-Alpha, unveränderte Quellarrays und 48/96-Sample-Konvergenz.
Das ersetzt keine visuelle Freigabe und keine späteren nativen Regressionstests.

## Rückwärtskompatibilität für eine spätere Integration

Keine automatische Änderung bestehender Projekte oder Umdeutung von `zoom`.
Wenn dieser Kandidat freigegeben wird, benötigt er einen explizit gewählten,
versionierten Stil innerhalb derselben nativen Transition, z.B. eine zukünftige
Property `warp_style=ae_reference_v1` (heute **nicht implementiert**).

- Fehlende Stil-Property: bisherige Legacy-Semantik unverändert, einschließlich
  vorhandener P2-Parameter. Legacy + Blur 0 liefert weiterhin exakt P1.
- Expliziter Referenzstil: eigene A-/B-Geometrie; Blur 0 darf dann nur den
  Transform-Shutter ausschalten, während die bewusst gewählte andere Geometrie
  erhalten bleibt. Keine verdeckte Migration alter P1-/P2-Projekte.
- Wie der bisherige Zoomfaktor auf zwei ungleiche A-/B-Skalierungen abgebildet
  werden soll, ist offen und wird nicht durch eine erfundene Formel entschieden.
- Bedienung weiterhin normale Clipüberlappung und bestehende Eigenschaften;
  kein Filter-/Keyframe-/Spur-Workflow und kein separates Produktfenster.
- Erst nach NanoTanks visueller Freigabe: native Integration, UI-/Projekt-/Undo-
  Roundtrip, Audio-/Seek-/Alpha-Regressionen, Optimierung und volle AppImage-Matrix.
  Crossfade bleibt ausschließlich P3.
