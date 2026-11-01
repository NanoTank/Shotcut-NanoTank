// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
// Isolated read-only MLT check. No changes to the global decoder or project.
#include <Mlt.h>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
static void event(const QJsonObject &value)
{
    const auto bytes = QJsonDocument(value).toJson(QJsonDocument::Compact);
    fwrite(bytes.constData(), 1, bytes.size(), stdout);
    fputc('\n', stdout);
    fflush(stdout);
}
static QString digest(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error("Prüfdatei nicht lesbar");
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        throw std::runtime_error("Prüfdatei nicht vollständig lesbar");
    return QString::fromLatin1(hash.result().toHex());
}
static QByteArray image(Mlt::Producer &producer, int position, int width, int height)
{
    producer.seek(position);
    std::unique_ptr<Mlt::Frame> frame(producer.get_frame());
    if (!frame || !frame->is_valid())
        throw std::runtime_error("MLT liefert kein gültiges Bild");
    mlt_image_format format = mlt_image_rgb;
    auto pixels = frame->get_image(format, width, height);
    int size = mlt_image_format_size(format, width, height, nullptr);
    if (!pixels || frame->get_int("test_image") || size <= 0 || size > 512 * 1024 * 1024)
        throw std::runtime_error("MLT-Bildformat nicht prüfbar");
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(QByteArray::number(format) + ":" + QByteArray::number(width) + ":"
                 + QByteArray::number(height) + ":");
    hash.addData(QByteArray::fromRawData(reinterpret_cast<const char *>(pixels), size));
    return hash.result();
}
static QByteArray audio(Mlt::Producer &producer, int position, int rate, int channels)
{
    producer.seek(position);
    std::unique_ptr<Mlt::Frame> frame(producer.get_frame());
    if (!frame || !frame->is_valid())
        throw std::runtime_error("MLT liefert keinen Audioframe");
    mlt_audio_format format = mlt_audio_f32le;
    int samples = mlt_audio_calculate_frame_samples(producer.get_fps(), rate, position);
    auto buffer = frame->get_audio(format, rate, channels, samples);
    int size = mlt_audio_format_size(format, samples, channels);
    if (!buffer || frame->get_int("test_audio") || size <= 0 || size > 16 * 1024 * 1024)
        throw std::runtime_error("MLT-Audio nicht prüfbar");
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(QByteArray::number(format) + ":" + QByteArray::number(rate) + ":"
                 + QByteArray::number(channels) + ":" + QByteArray::number(samples));
    hash.addData(QByteArray::fromRawData(reinterpret_cast<const char *>(buffer), size));
    return hash.result();
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    try {
        if (argc != 2)
            throw std::runtime_error("Prüfauftrag fehlt");
        QFile request(QString::fromLocal8Bit(argv[1]));
        if (!request.open(QIODevice::ReadOnly))
            throw std::runtime_error("Prüfauftrag nicht lesbar");
        const auto spec = QJsonDocument::fromJson(request.readAll()).object();
        const auto source = spec["source"].toString(), output = spec["output"].toString();
        if (source.isEmpty() || source == output
            || digest(source) != spec["source_sha256"].toString()
            || digest(output) != spec["output_sha256"].toString())
            throw std::runtime_error("Quelle oder Ergebnis seit der Dateiprüfung verändert");
        const int numerator = spec["fps_num"].toInt(), denominator = spec["fps_den"].toInt();
        const int width = spec["width"].toInt(), height = spec["height"].toInt();
        if (numerator <= 0 || denominator <= 0 || width <= 0 || height <= 0 || width > 8192
            || height > 8192)
            throw std::runtime_error("Projektprofil nicht prüfbar");
        Mlt::Factory::init();
        Mlt::Profile profile;
        profile.set_frame_rate(numerator, denominator);
        profile.set_width(width);
        profile.set_height(height);
        profile.set_progressive(1);
        profile.set_sample_aspect(1, 1);
        profile.set_display_aspect(width, height);
        profile.set_explicit(true);
        QJsonArray differences, seekDifferences, audioDifferences, audioSeekDifferences;
        int checked = 0, totalDifferences = 0;
        const bool checkAudio = spec["audio_streams"].toInt() == 1;
        int sourceLength = 0, outputLength = 0;
        {
            Mlt::Producer before(profile, "avformat", source.toUtf8().constData()),
                after(profile, "avformat", output.toUtf8().constData());
            if (!before.is_valid() || !after.is_valid())
                throw std::runtime_error("MLT kann die Prüfdateien nicht öffnen");
            for (auto p : {&before, &after}) {
                p->set("threads", 2);
                p->set("cache", 1);
                p->set("hwaccel", "none");
                p->set("video_index", p == &before ? spec["stream"].toInt() : 0);
            }
            sourceLength = before.get_length();
            outputLength = after.get_length();
            if (sourceLength <= 0 || sourceLength > 100000 || outputLength <= 0
                || outputLength > 100000)
                throw std::runtime_error("MLT-Länge außerhalb des vollständigen Prüfumfangs");
            for (int i = 0; i < sourceLength; ++i) {
                if (image(before, i, width, height) != image(after, i, width, height)) {
                    ++totalDifferences;
                    differences.append(i);
                }
                if (checkAudio
                    && audio(before, i, spec["audio_rate"].toInt(), spec["audio_channels"].toInt())
                           != audio(after,
                                    i,
                                    spec["audio_rate"].toInt(),
                                    spec["audio_channels"].toInt())) {
                    audioDifferences.append(i);
                }
                ++checked;
                if (i % 25 == 0)
                    event(
                        {{"progress", int(100LL * i / sourceLength)},
                         {"status",
                          QString("Shotcut-Bildauswahl prüfen: %1 / %2").arg(i).arg(sourceLength)}});
            }
        }
        // Independent producer reopening and deliberately nonsequential seeks.
        for (int i :
             {sourceLength - 1, 0, sourceLength / 2, sourceLength / 3, qMax(0, sourceLength - 2), 1}) {
            Mlt::Producer before(profile, "avformat", source.toUtf8().constData()),
                after(profile, "avformat", output.toUtf8().constData());
            for (auto p : {&before, &after}) {
                p->set("threads", 2);
                p->set("cache", 1);
                p->set("hwaccel", "none");
                p->set("video_index", p == &before ? spec["stream"].toInt() : 0);
            }
            if (image(before, i, width, height) != image(after, i, width, height))
                seekDifferences.append(i);
            if (checkAudio
                && audio(before, i, spec["audio_rate"].toInt(), spec["audio_channels"].toInt())
                       != audio(after, i, spec["audio_rate"].toInt(), spec["audio_channels"].toInt()))
                audioSeekDifferences.append(i);
        }
        if (digest(source) != spec["source_sha256"].toString()
            || digest(output) != spec["output_sha256"].toString())
            throw std::runtime_error("Prüfdatei während der MLT-Prüfung geändert");
        const bool matched = totalDifferences == 0 && seekDifferences.isEmpty()
                             && sourceLength == outputLength;
        const bool timeline = matched && audioDifferences.isEmpty() && !spec["vfr"].toBool()
                              && !spec["experimental"].toBool()
                              && spec["audio_streams"].toInt() <= 1;
        event(
            {{"progress", 100},
             {"result",
              QJsonObject{
                  {"schema", 1},
                  {"images_equal", matched},
                  {"timeline_allowed", timeline},
                  {"audio_streams", spec["audio_streams"]},
                  {"vfr", spec["vfr"]},
                  {"experimental", spec["experimental"]},
                  {"fps_num", numerator},
                  {"fps_den", denominator},
                  {"width", width},
                  {"height", height},
                  {"checked_frames", checked},
                  {"source_length", sourceLength},
                  {"output_length", outputLength},
                  {"different_frames", totalDifferences},
                  {"different_positions", differences},
                  {"seek_differences", seekDifferences},
                  {"audio_differences", audioDifferences},
                  {"audio_seek_differences", audioSeekDifferences},
                  {"requires_confirmation", !audioSeekDifferences.isEmpty()},
                  {"source_sha256", spec["source_sha256"]},
                  {"output_sha256", spec["output_sha256"]},
                  {"audio_scope",
                   QString(
                       "Datei-Audiosamples/Paketzeiten im Reparaturworker; bei einem Audiostream "
                       "zusätzlich MLT-Audioframes im geprüften Raster und nach Seek verglichen.")},
                  {"limit",
                   QString("Nur geprüftes Projektraster; VFR und experimentelle Eingriffe bleiben "
                           "für Timeline-Übernahme gesperrt. Keine globale MLT-Änderung.")}}}});
        return 0;
    } catch (const std::exception &error) {
        event({{"error", QString::fromUtf8(error.what())}});
        return 2;
    }
}
