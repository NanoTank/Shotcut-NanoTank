# Audio-Ausgabespuren · Visuelle Abnahme und stabile Baseline

Copyright (C) 2026 NanoTank.

## Bedienung

**Exportieren → Erweitert → Audio-Ausgabespuren** zeigt alle Ausgaben
mit Aktivierungscheckbox, Spurname, Codec, Bitrate, Kanälen, Sprache und
Kennzeichnung der Standardtonspur. Die Übersicht hat keine eigene
Scrollleiste. Sie verwendet den Scrollbereich des Exportdocks. Export und
Vorabprüfung bleiben unten erreichbar. Die **Ausgabeübersicht** öffnet
bei Bedarf Container-, Video-, Audio- und Kapiteldetails.

**Bearbeiten** oder ein Doppelklick öffnet das Spurfenster. Codec, Bitrate,
Kanalanzahl und Kanalbelegung zeigen bei Vererbung den wirksamen Wert der
globalen Einstellung. Ein individueller Kanalwert zeigt die daraus
resultierende automatische Kanalbelegung. Beim Kopieren stammen die
angezeigten Werte aus der bekannten Quellspur. Qualitätsmodus und Codec-
Verhalten können eine variable oder erst nach der Kodierung messbare
Bitrate ergeben. Eine numerische Encoder-Bitrate ist der Zielwert.

Die Bearbeitung umfasst weiterhin Sprache, Standardtonspur,
Encoding-Verfahren, Stream-Kennzeichnungen, Shutter-Ton und
Timeline-Zuordnung. **Übernehmen** schreibt den gesamten Entwurf über den
bestehenden Undo-Befehl. **Abbrechen** verwirft den Entwurf. Die
Checkbox der Übersicht speichert die Aktivierung unabhängig davon.
Projektdaten, Preset-Schlüssel und Renderpfade verwenden dieselben Formate
wie der stabilisierte Ausgangsstand.

## Validierung

| Prüfbereich | Ergebnis |
|---|---|
| Einzelspur, zwei und fünf Ausgaben | Sichtbare Qt-Oberfläche mit 650 × 620 Pixeln. Aktivierung, Standardtonspur, Routing, Undo/Redo, Speichern und Wiederöffnen geprüft. Die bekannten MKV-, MP4- und MOV-Szenarien bestanden. |
| Zehn Ausgaben | 520 × 510 und 920 × 820 Pixel. Ein vertikaler Scrollbereich und keine horizontale Scrollleiste im schmalen Dock. Export bleibt bei ein- und ausgeklappter Ausgabeübersicht erreichbar. |
| Spurfenster | 570 × 700 Pixel. Wirksame globale Werte, individuelles Mono-Layout, Moduswechsel, Übernehmen und Abbrechen geprüft. Ein zusätzlicher deutscher Lauf mit echten Maus- und Tastatureingaben bestätigte Schaltfläche, Doppelklick und transaktionale Namensänderung. |
| Inhalt der Zehnspurdateien | MP4 und Matroska bei 25 und 30000/1001 fps. FFprobe bestätigte Reihenfolge, Titel, AAC, Sprache, Standardtonspur und Kanalanzahl aller zehn Spuren. |
| Weitere Regressionen | SDK-CTest 11/11. Stream-Copy einschließlich individueller Einstellungen, Export-Preset-Roundtrip und Vorabprüfung bei beiden Bildraten. Multi-Audio-Import und Wiedergabe bestanden. |
| Fertiges AppImage | SHA-256, sauberer Quellcommit, Start im Extraktionsmodus, Übereinstimmung des Shotcut-Programms und der deutschen Übersetzung mit dem geprüften GUI-Stand sowie beide MLT-Overlay-Prüfsummen kontrolliert. Der Pakettest bestätigte die SpeedRamp-Frameauswahl und das unveränderte PCM in beiden Pitch-Modi. |

| Container und Framerate | Neun Stereo-Spuren mit 128 kbit/s Ziel | Eine Mono-Spur mit 96 kbit/s Ziel |
|---|---:|---:|
| MP4, 25 fps | 128,4–129,2 kbit/s | 96,6 kbit/s |
| MKV, 25 fps | 130,4–131,3 kbit/s | 98,2 kbit/s |
| MP4, 30000/1001 fps | 128,5–129,2 kbit/s | 96,6 kbit/s |
| MKV, 30000/1001 fps | 130,5–131,3 kbit/s | 98,1 kbit/s |

Die tatsächliche Bitrate ist aus den FFprobe-Paketgrößen und deren
ausgewiesener Dauer berechnet. Die GUI-Vergleichsläufe verwendeten den
bereits bei den früheren Exportregressionen eingesetzten
`QV4_FORCE_INTERPRETER=1`. Der deutsche Maustest lief mit der regulären
QML-Konfiguration. Jeder GUI-Lauf hatte ein eigenes X11-Display sowie
eigene Konfigurations- und IPC-Pfade.

Ein früher Build des Tests benötigte einen zusätzlichen Qt-Header. Der
bestehende Test wartete außerdem auf den inzwischen ersetzten Typ des
Über-Dialogs. Beim Abbruch einer zu weit gefassten Scrollbereichs-Assertion
trat ein Qt-QML-Absturz beim Aufräumen auf. Der Test prüft jetzt die
sichtbare Dock- und Dialoghierarchie und schließt die Testinstanz auch
nach einer fehlgeschlagenen Assertion. Die abschließenden Läufe endeten
regulär.

Die ausführlichen Mehrspurberichte wurden lokal in den Prüfläufen
`atsc_1080p_25-1dk01bfg` und `atsc_1080p_2997-jfds_288` gesichert.
Die Screenshots befinden sich unter
`/tmp/Shotcut-NanoTank-Audio-Export-Screenshots`. Sie zeigen die
verschiedenen Spuranzahlen, das schmale und breite Dock, die erweiterte
Ausgabeübersicht und die deutschen und englischen Spurfenster.

Der Mehrspurtest lässt sich mit einem entpackten Test-AppImage erneut
ausführen. Für sichtbare Screenshots auf einem separat gestarteten
X11-Testdisplay `--desktop --keep-for-review --screenshots` ergänzen.

```bash
QV4_FORCE_INTERPRETER=1 python3 extensions/tests/multi_audio.py --appdir <entpacktes-AppImage>
```

## AppImage und Git

| Nachweis | Wert |
|---|---|
| Branch | `feature/audio-export-ui-redesign` |
| Stabiler Ausgangsstand | `dc114f6146ec395010c53ac62e3ffdda9b2e31fd` |
| Geprüfter Hauptumbau | `e710e1e7f25b7a5fcfcfa99211f1914baf8481a8` |
| Paketcommit | `be5df469461ac59b5096df5d0530fc54d51b94db` |
| Push | Entwicklungsbranch und Fast-Forward auf `origin/main` verifiziert |
| Stabile Integrationsbaseline | `e6ded8fad0ce7815e7e86cdfd7e7460f46881685` |
| Abgenommenes AppImage | `out/Shotcut-NanoTank-be5df469-x86_64.AppImage` im Hauptcheckout |
| SHA-256 | `60a6d22a2cd8a7969b2cbf8c78a6e4616bd501ef2143f732c055d6125e74c77a` |

NanoTank hat das AppImage `be5df469` visuell abgenommen und eine erheblich
bessere Bedienbarkeit bestätigt. Bei der Abschlussprüfung stimmten
AppImage-Prüfsumme, Binärdatei und Quellstand überein. Der erneut
ausgeführte MLT-Pakettest bestätigte die Frameauswahl an der SpeedRamp-
Grenze, 643 Ausgabeframes und bitgleiches PCM für beide Pitch-Modi.
Die Übernahme nach `main` erfolgte auf ausdrückliche Freigabe.
