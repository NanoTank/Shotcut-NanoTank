# Adaptive Frame Repair · Videobereinigung

Copyright (C) 2026 NanoTank.

Der Entwicklungsstand basiert auf dem freigegebenen `main` bei
`8bbbc58e`. Die statistische Schnellanalyse verwendet weiterhin den
abgenommenen Code. Die Verifikation der Bereinigung übernimmt Periode
und absolute Phase aus derselben Diagnosesitzung.

## Bedienung

1. Einen Videoclip in der Timeline auswählen und in **Werkzeuge → NanoTank
   Cleanup… → Video bereinigen** die Schnellanalyse starten.
2. **Vollständig verifizieren** prüft die durchgehende Kadenz im ausgewählten
   Original-Videostream. Der Bericht unterscheidet stützende, wenig
   aussagekräftige und widersprüchliche Bildpaare.
3. **Reparaturplan erstellen** zeigt Kadenz, Phase, Bildraten, Frameanzahlen,
   Dauer und die Positionen, die zur Entfernung vorgesehen sind. **Gesamten
   Plan freigeben** autorisiert die vollständige Liste.
4. **Video bereinigen…** öffnet die Dateiauswahl mit MKV oder MP4 sowie AV1
   über SVT oder NVIDIA NVENC. Die Farbtiefe richtet sich nach der Quelle.
   Ein kleinerer CRF- beziehungsweise CQ-Wert erhöht die Qualität.
5. **Timeline-Clip ersetzen** wird nach erfolgreicher Ausgabe angeboten,
   wenn sich der ursprüngliche Ausschnitt sicher zuordnen lässt. Shotcut
   verwendet einen rückgängig machbaren Austausch am selben Timeline-Start.
   Bei geänderter Clipzuordnung, Proxy, Frameraten-Override oder abweichender
   Zeitachse wird die Ausgabedatei separat bereitgestellt.

## Verifikation und Zeitachse

Die Bereinigung umfasst den Originalstream der ausgewählten Quelldatei.
Die Clipgrenzen in der Timeline dienen bei einem späteren Ersatz zur
Zuordnung des Ausschnitts. Der native CFR-Zeitstempel jedes Frames muss
passen. Die Vollprüfung vergleicht Luminanzunterschiede an den erwarteten
Positionen mit den nächstliegenden Originalpositionspaaren. Ruhige Stellen
können wenig aussagekräftig sein. Erhebliche Gegenbelege und örtlich
abweichende Phasen sperren den Plan. Die Freigabe erfasst den ganzen
planmäßigen Zyklus einschließlich der wenig aussagekräftigen Positionen.

FFmpeg wählt die Originalbilder anhand ihrer nativen Position und Phase
aus. Die neue Rate ergibt sich exakt aus Eingaberate und dem Anteil der
behaltenen Positionen pro Zyklus. Native Auflösung, Seitenverhältnis,
8- beziehungsweise 10-Bit-4:2:0 und Farbmetadaten werden beim Export
übernommen und geprüft. Erster und letzter Frame können bei einem
unvollständigen Zyklus kürzere Anzeigeintervalle erhalten. Eine Abweichung
durch die Container-Zeitbasis am Videoende wird ausgewiesen.

Alle Audiospuren werden kopiert. Die Prüfung gleicht Paketinhalt, Zeitstempel
und Codec-Parameter ab. Der Benutzer kann bei einer inkompatiblen
Container-Audio-Kombination ein anderes Ausgabeformat wählen. Die
Ausgabe entsteht zunächst neben dem Ziel in einem privaten temporären
Ordner. Shotcut legt den gewählten neuen Dateinamen erst nach erfolgreicher
Prüfung an. Der Vorgang lässt sich abbrechen.

## Gezielte Funktionsprüfung

| Fall | Ergebnis |
|---|---|
| 60 → 30 fps, Phase 1, MP4 | 481 Eingabeframes, 240 entfernt, 241 Originalbilder bei exakt 481/60 s. 10-Bit-AV1 und beide AAC-Spuren erhalten. |
| 30 → 25 fps, Phase 3, MKV | 480 Eingabeframes, 80 entfernt, 400 Originalbilder bei exakt 16 s. 8-Bit-AV1 und beide PCM-Spuren erhalten. |
| 60 → 30 fps, Phase 0 | Führender und letzter Frame je 1/60 s. Alle 241 behaltenen Bilder in exakt 8 s. |
| Abweichende Phase | Der Gegenbeleg sperrt einen globalen Bereinigungsplan. |
| MKV mit Opus | Zwei Opus-Spuren und 8 s unverändert im kontrollierten Durchlauf. |
| 2160p60-AV1 → 2160p30-AV1 | Erzeugter 10-Bit-Clip, 3840 × 2160 Pixel, 241 Bilder bei 481/60 s, beide Audiospuren übernommen. |

Die beiden ersten Fälle liefen im Shotcut-Dialog mit SVT. Die Bildkennungen
belegen die Reihenfolge der verbleibenden Originalbilder. Die decodierten
Audio-Prüfsummen stimmen je Spur überein. Die Quellprüfsummen waren vor
und nach der GUI-Prüfung identisch. Der 2er-Fall prüfte außerdem den
Timeline-Ersatz, den Ausschnitt und das Rückgängigmachen. Die Belege
liegen unter `test-work/reports/765758e80acb402db996eadf67a93d30/`.
SDK-CTest bestand 11 von 11 Prüfungen.

Eine nutzbare NVIDIA-GPU stand für die Funktionsprüfung nicht zur
Verfügung. NVENC und die 2160p60-AV1-Bereinigung mit dem privaten
Abnahmematerial bleiben Teil der praktischen Prüfung durch NanoTank.

## Test-AppImage und Speicherbilanz

| Merkmal | Wert |
|---|---|
| Test-AppImage | `out/Shotcut-NanoTank-3a36bb8b-x86_64.AppImage` |
| Paketquellstand | `3a36bb8b7a2ebffa7912cf433c12cb4fd5efbbea` |
| SHA-256 | `f0dafe7b5556cb6d4db42c33376dda1b980095b31fc82f4da4b3d234684fae9a` |
| Dateigröße | 371.907.064 Bytes |

Die Shotcut-Binärdatei im AppImage ist mit dem geprüften SDK-Build
bytegleich. Das gepinnte FFmpeg enthält SVT-AV1 und AV1-NVENC.
Der 2er-GUI-Test bestand erneut direkt im AppImage
(`test-work/reports/23d85b03bfdd4499953ff0801661b2fb/`).
Der Nachweis zum erzeugten 2160p60-Clip liegt unter
`test-work/reports/c4d2cefa7c004f3d9e0851038ce3ea2d/`.

| Speicherbilanz | Belegte Bytes |
|---|---:|
| Projekt vor der abschließenden Bereinigung | 5.603.823.616 |
| Projekt nach der Bereinigung | 3.181.355.008 |
| Freigegebener Speicher im Projekt | 2.422.468.608 |

Der SDK-Build, die temporäre Installation, reproduzierbare Paketeingaben
und technische Zwischenprotokolle wurden entfernt. Das produktive
`out/Shotcut-NanoTank.AppImage` belegt 371.822.592 Bytes. Das neue
Test-AppImage belegt 371.912.704 Bytes und bleibt bis zur manuellen
Abnahme erhalten. Die kompakten Nachweise und die Dateiliste der
Bereinigung stehen unter `test-work/reports/cadence-repair-delivery/`.
