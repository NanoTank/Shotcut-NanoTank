// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CLEANUPREPORT_H
#define CLEANUPREPORT_H
#include <QJsonArray>
#include <QJsonObject>
#include <QLocale>
#include <QStringList>
#include <QVariant>

namespace Extensions {
struct CleanupPresentation
{
    QString summary;
    QString details;
};
// Presentation only: never change the analysis report or infer unmeasured properties.
inline CleanupPresentation cleanupPresentation(const QJsonObject &report)
{
    const auto video = report.value("selected_video").toObject();
    const auto format = report.value("ffprobe").toObject().value("format").toObject();
    const auto timing = report.value("timestamps").toObject();
    auto value = [](const QJsonObject &object, const char *key) {
        const auto v = object.value(key);
        return v.isUndefined() || v.isNull() || v.toVariant().toString().isEmpty()
                   ? QStringLiteral("Nicht untersucht")
                   : v.toVariant().toString();
    };
    auto ratio = [](const QString &text) {
        const auto parts = text.split(':');
        return parts.size() == 2 && parts[1].toDouble() > 0
                   ? parts[0].toDouble() / parts[1].toDouble()
                   : 0.;
    };
    auto frameRate = [&](const char *key) {
        const auto text = value(video, key);
        const auto parts = text.split('/');
        if (parts.size() != 2 || parts[1].toDouble() <= 0)
            return text;
        return QLocale(QLocale::German).toString(parts[0].toDouble() / parts[1].toDouble(), 'f', 2)
               + QStringLiteral(" Bilder/s");
    };
    QStringList problems, suspicions, normal, advice;
    const auto sarText = value(video, "sample_aspect_ratio");
    const auto darText = value(video, "display_aspect_ratio");
    const double sar = ratio(sarText), dar = ratio(darText);
    bool aspectProblem = false;
    for (const auto &finding : report.value("findings_de").toArray()) {
        const auto text = finding.toString();
        if (text.startsWith("Widerspruch:") || text == "SAR, DAR und Raster sind widersprüchlich."
            || text == "Abweichende SAR-Angaben zwischen dekodierten Frames und Stream erkannt.") {
            aspectProblem = true;
        }
    }
    if (aspectProblem)
        problems << "Widersprüchliche Angaben zum Seitenverhältnis erkannt.";
    if (sar <= 0 || dar <= 0)
        suspicions << "Das Seitenverhältnis ist nicht zuverlässig angegeben.";
    else if (!aspectProblem && qAbs(sar - 1) > .001)
        suspicions
            << "Nicht quadratische Bildpunkte (anamorph): oft beabsichtigt, bitte Bildform prüfen.";
    else if (!aspectProblem)
        normal << "Die gemeldeten Seitenverhältnisangaben passen zusammen.";
    if (!timing.value("complete").toBool())
        suspicions << "Die Zeitstempelprüfung ist unvollständig; keine abschließende Bewertung.";
    else {
        if (timing.value("non_monotonic").toInt() > 0)
            problems << "Bildzeitpunkte wiederholen sich oder laufen rückwärts.";
        if (timing.value("missing").toInt() > 0)
            problems << "Für einige Bilder fehlen auswertbare Zeitangaben.";
        if (timing.value("non_monotonic").toInt() == 0 && timing.value("missing").toInt() == 0)
            normal << "Alle untersuchten Bildzeitpunkte sind vorhanden und steigen an.";
        if (timing.value("variable_spacing_indication").toBool())
            suspicions
                << "Die Bildabstände wechseln. Das kann bei variabler Bildrate beabsichtigt sein.";
        else
            normal << "Keine auffälligen Bildabstände außerhalb der Zeitbasis-Toleranz.";
    }
    if (video.value("r_frame_rate") != video.value("avg_frame_rate"))
        suspicions << "Gemeldete und durchschnittliche Bildrate unterscheiden sich; das ist allein "
                      "kein Fehler.";
    if (aspectProblem || sar <= 0 || dar <= 0 || qAbs(sar - 1) > .001)
        advice << "Bildform prüfen: unten Ziel-Seitenverhältnis wählen → Vorher/Nachher laden. Bei "
                  "Bedarf mit „Im Projekt übernehmen“ korrigieren; rückgängig möglich.";
    if (timing.value("non_monotonic").toInt() || timing.value("missing").toInt()
        || timing.value("variable_spacing_indication").toBool())
        advice << "Betroffene Stellen in Shotcut abspielen. Für Zeitstempel und Bildwiederholungen "
                  "steht in Phase 1 keine Reparatur zur Verfügung.";
    if (advice.isEmpty())
        advice
            << "Aus den untersuchten Eigenschaften ergibt sich keine konkrete Reparaturempfehlung.";
    const QString title = !problems.isEmpty()     ? "Probleme erkannt"
                          : !suspicions.isEmpty() ? "Sichtprüfung empfohlen"
                                                  : "Untersuchte Messwerte unauffällig";
    auto section = [](const QString &name, const QStringList &items) {
        return items.isEmpty() ? QString() : "\n\n" + name + "\n• " + items.join("\n• ");
    };
    CleanupPresentation result;
    result.summary = title + "\n"
                     + QString("%1 × %2 Pixel · %3 · %4 · %5 s\nBildrate: %6 (Durchschnitt %7) · "
                               "Anzeigeformat: %8")
                           .arg(value(video, "width"),
                                value(video, "height"),
                                value(video, "codec_name"),
                                value(format, "format_name"),
                                value(format, "duration"),
                                frameRate("r_frame_rate"),
                                frameRate("avg_frame_rate"),
                                darText)
                     + section("Probleme", problems)
                     + section("Verdachtsfälle / Sichtprüfung", suspicions)
                     + section("Empfehlung", advice)
                     + "\n\nNicht untersucht: Bildduplikate, tatsächliche Ton-/Lippensynchronität "
                       "und visuelle Bildqualität.";
    result.details
        = "Videodaten\n"
          + QString("Auflösung: %1 × %2 Pixel\nCodec: %3\nContainer: %4\nLaufzeit: %5 s\nGemeldete "
                    "Bildrate: %6\nDurchschnittliche Bildrate: %7\nBildpunkt-Seitenverhältnis "
                    "(SAR): %8\nAnzeige-Seitenverhältnis (DAR): %9")
                .arg(value(video, "width"),
                     value(video, "height"),
                     value(video, "codec_name"),
                     value(format, "format_name"),
                     value(format, "duration"),
                     value(video, "r_frame_rate"),
                     value(video, "avg_frame_rate"),
                     sarText,
                     darText)
          + section("Probleme", problems) + section("Verdachtsfälle / Sichtprüfung", suspicions)
          + section("Unauffällige Messwerte (nur untersuchte Eigenschaften)", normal)
          + QString("\n\nZeitstempelmessung\nAusgewertete Bilder: %1\nFehlende Bildzeitangaben: "
                    "%2\nNicht steigende Zeitpunkte: %3\nFehlende Original-PTS: %4\nFehlende DTS: "
                    "%5\nKleinster / größter Bildabstand: %6 / %7 s\nZeitbasis-Toleranz: %8 "
                    "s\nErster / letzter Bildzeitpunkt: %9 / %10 s")
                .arg(value(timing, "frames"),
                     value(timing, "missing"),
                     value(timing, "non_monotonic"),
                     value(timing, "missing_pts"),
                     value(timing, "missing_dts"),
                     value(timing, "min_delta_s"),
                     value(timing, "max_delta_s"),
                     value(timing, "time_base_tolerance_s"),
                     value(report, "first_best_effort_timestamp_s"),
                     value(timing, "last_best_effort_timestamp_s"));
    result.details += "\n\nAudio-Streams (Metadaten; keine inhaltliche Synchronitätsprüfung)";
    int audioCount = 0;
    for (const auto &entry : report.value("ffprobe").toObject().value("streams").toArray()) {
        const auto audio = entry.toObject();
        if (audio.value("codec_type") != "audio")
            continue;
        ++audioCount;
        result.details
            += QString(
                   "\nStream %1: %2 · %3 Kanäle · %4 Hz · Start %5 s · Dauer %6 s · Zeitbasis %7")
                   .arg(value(audio, "index"),
                        value(audio, "codec_name"),
                        value(audio, "channels"),
                        value(audio, "sample_rate"),
                        value(audio, "start_time"),
                        value(audio, "duration"),
                        value(audio, "time_base"));
    }
    if (!audioCount)
        result.details += report.value("ffprobe").toObject().contains("streams")
                              ? "\nKeine Audio-Streams gemeldet."
                              : "\nNicht untersucht.";
    const auto bitstream = report.value("bitstream_aspect").toObject();
    result.details
        += "\n\nUntersuchungsumfang und Grenzen\nBitstream-Seitenverhältnis: "
           + (bitstream.value("available").toBool()
                  ? QString(
                      "Headerprobe vorhanden; Werte und Belegzeilen im vollständigen Rohbericht.")
                  : QString("Nicht untersucht bzw. keine auswertbare Headerprobe verfügbar."))
           + "\nNicht untersucht: spätere Bitstream-Parameterwechsel, Bildduplikate, Bildqualität "
             "und tatsächliche Audio-/Videosynchronität."
             "\nFehlende PTS/DTS können vom Decoder rekonstruiert werden oder bei B-Frames "
             "auftreten. Wechselnde Bildabstände beweisen keinen Defekt."
             "\nNicht erkannte Widersprüche sind insbesondere bei ungeprüften Headern nicht "
             "ausgeschlossen."
           + section("Handlungsempfehlungen", advice)
           + "\n\nVollständige technische Daten einschließlich sämtlicher erfasster "
             "FFprobe-Felder: „Rohbericht anzeigen“, „Diagnosebericht kopieren“ oder „Diagnose "
             "speichern…“.";
    return result;
}
} // namespace Extensions
#endif
