# ScrollText – Positionierung über vorhandene Shotcut-Filter

Produktentscheidung von NanoTank zum Abschluss von Phase 1C am 25.10.2026:
keine eigene Positionssteuerung in ScrollText. NanoTank hat „Größe, Position &
Drehen“ für die Positionierung des horizontalen Tickers praktisch getestet und
als ausreichend bestätigt. Eine weitere Clipping-Untersuchung ist ausdrücklich
nicht erforderlich; es wird keine zusätzliche technische Prüfung behauptet.
Auch Freiformmasken und Objektverdeckungen sollen zunächst über bestehende
Shotcut-Filter erfolgen. Keine neue Implementierungsfreigabe für eigene Masken.

Die kurz begonnene eigene Prozentposition wurde gezielt zurückgenommen:
kein `scrolltext.position_y`, kein Eigenschaftenfeld, kein 90 %-Tickerpreset und
keine zugehörigen Positions-Testzweige. Horizontale Ticker behalten ihre
bisherige Zentrierung. Schriftgrößen- und Längenfix sowie alle übrigen
Phase-1C-Funktionen bleiben vollständig erhalten.

Nachweis der gezielten Bereinigung: Alle Quellhashes im Manifest des manuell
abgenommenen Prüfstands `build/scrolltext-phase1c-length/build-manifest.json`
stimmen nach der Rücknahme wieder mit dem Arbeitsbaum überein. Keine pauschale
Dateirücksetzung oder destruktive Bereinigung. Der abgebrochene Positions-
Prüfbaum unter build ist historisch und kein empfohlener Abnahme-/Abschlussstand.

Phase 1C ist von NanoTank manuell abgenommen. Abschluss und Regression:
[SCROLLTEXT-PHASE-1C.md](SCROLLTEXT-PHASE-1C.md).
