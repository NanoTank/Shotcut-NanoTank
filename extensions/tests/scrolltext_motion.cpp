// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "../scrolltext/scrolltextdocument.h"
#include <Mlt.h>
#include <QPainter>
#include <QTextLayout>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
using Pixels = std::vector<uint8_t>;
static Pixels pixels(Mlt::Frame &frame)
{
    mlt_image_format format = mlt_image_rgba; int width = 320, height = 180;
    const auto *data = frame.get_image(format, width, height);
    assert(data && format == mlt_image_rgba);
    return Pixels(data, data + width * height * 4);
}
static Pixels at(Mlt::Producer &source, int frame)
{
    source.seek(frame);
    std::unique_ptr<Mlt::Frame> result(source.get_frame());
    return pixels(*result);
}
static bool clear(const Pixels &image)
{
    return std::all_of(image.begin(), image.end(), [](uint8_t value) { return value == 0; });
}
static std::string xml(Mlt::Profile &profile, Mlt::Producer &source)
{
    Mlt::Consumer consumer(profile, "xml", "string");
    consumer.set("store", "shotcut"); consumer.connect(source); consumer.start();
    assert(consumer.get("string")); return consumer.get("string");
}
// Independent, direct copy-index enumeration (no modulo or new positions helper).
static Pixels reference(const QString &html, double seconds, double speed, const ScrollText::Motion &motion)
{
    QImage image(320, 180, QImage::Format_RGBA8888_Premultiplied);
    ScrollText::setupDevice(image); image.fill(Qt::transparent);
    ScrollText::Document doc;
    doc.documentLayout()->setPaintDevice(&image);
    ScrollText::layoutDocument(doc, html, 320, motion.horizontal());
    const auto size = doc.size();
    const double extent = motion.horizontal() ? size.width() : size.height();
    const double viewport = motion.horizontal() ? 320 : 180;
    const double period = extent + motion.gap;
    const double distance = seconds * speed;
    const int copies = motion.loop ? int((distance + viewport + extent) / period) + 2 : 1;
    QPainter painter(&image);
    painter.setClipRect(QRectF(0, 0, 320, 180));
    for (int k = 0; k < copies; ++k) {
        const double position = motion.negative() ? viewport - distance + k * period : -extent + distance - k * period;
        if (position >= viewport || position + extent <= 0) continue;
        const QPointF point = motion.horizontal() ? QPointF(position, (180 - size.height()) / 2) : QPointF(0, position);
        painter.save(); painter.translate(point);
        doc.drawContents(&painter, QRectF(-point.x(), -point.y(), 320, 180));
        painter.restore();
    }
    painter.end();
    image = image.convertToFormat(QImage::Format_RGBA8888);
    return Pixels(image.constBits(), image.constBits() + 320 * 180 * 4);
}
static void exportFixtures(Mlt::Profile &profile, const QString &rich, const QString &directory)
{
    QJsonArray cases;
    int index = 0;
    for (const auto &direction : {"up", "down", "left", "right"}) {
        const int fps = std::vector<int>{25, 30, 50, 60}[index++];
        profile.set_frame_rate(fps, 1);
        for (bool loop : {false, true}) {
            ScrollText::Motion motion; motion.direction = direction; motion.loop = loop; motion.gap = 16;
            const QString name = QString("motion-%1-%2").arg(direction, loop ? "loop" : "once");
            Mlt::Producer source(profile, "nanotank_scrolltext");
            const QString html = loop ? "<p style='font-size:18px;color:white'><b>ABC</b></p>"
                                       "<p style='font-family:serif;color:#ff8000'><i>DEF</i></p>" : rich;
            source.set("scrolltext.html", html.toUtf8().constData());
            source.set("scrolltext.speed", loop ? 160.0 : 80.0);
            ScrollText::writeMotion(source.get_properties(), motion);
            auto shadow = ScrollText::readShadow(source.get_properties());
            shadow.enabled = true; shadow.x = -3; shadow.y = 5; shadow.blur = 4;
            ScrollText::writeShadow(source.get_properties(), shadow);
            Mlt::Producer background(profile, "avformat", (directory + "/background.mkv").toUtf8().constData());
            assert(background.is_valid());
            Mlt::Playlist lower(profile), upper(profile);
            lower.append(background, 0, fps * 4 - 1); upper.append(source, 0, fps * 4 - 1);
            Mlt::Tractor tractor(profile); tractor.set_track(lower, 0); tractor.set_track(upper, 1);
            Mlt::Transition blend(profile, "qtblend"); blend.set("a_track", 0); blend.set("b_track", 1);
            tractor.plant_transition(blend, 0, 1); tractor.set_in_and_out(0, fps * 4 - 1);
            QFile project(directory + "/" + name + ".mlt"); assert(project.open(QIODevice::WriteOnly));
            const auto saved = xml(profile, tractor); project.write(saved.data(), saved.size()); project.close();
            QFile expected(directory + "/" + name + ".rgba"); assert(expected.open(QIODevice::WriteOnly));
            const std::vector<int> samples{0, fps, fps * 2, fps * 4 - 1};
            QJsonArray frames;
            for (int frame : samples) frames.append(frame);
            // Match continuous export decoding of the 25-fps background at
            // another project rate. An isolated seek to its final duplicated
            // frame can otherwise retain an earlier avformat decoder buffer.
            for (int frame = 0; frame < fps * 4; ++frame) {
                const auto output = at(tractor, frame);
                if (std::find(samples.begin(), samples.end(), frame) != samples.end())
                    assert(expected.write(reinterpret_cast<const char *>(output.data()), output.size()) == qint64(output.size()));
            }
            cases.append(QJsonObject{{"name", name}, {"fps", fps}, {"frames", frames}, {"loop", loop}, {"direction", direction}});
        }
    }
    QFile manifest(directory + "/motion-cases.json"); assert(manifest.open(QIODevice::WriteOnly));
    manifest.write(QJsonDocument(cases).toJson());
}
int main(int argc, char **argv)
{
    assert(argc == 2 || argc == 3);
    assert(mlt_factory_init(argv[1]));
    {
        Mlt::Profile profile("atsc_1080p_25");
        profile.set_width(320); profile.set_height(180);
        Mlt::Producer bootstrap(profile, "nanotank_scrolltext");
        assert(bootstrap.is_valid());
        QFile fixture("extensions/tests/scrolltext-formatted.html");
        assert(fixture.open(QIODevice::ReadOnly));
        const QString rich = QString::fromUtf8(fixture.readAll());
        QImage device(1, 1, QImage::Format_RGBA8888); ScrollText::setupDevice(device);
        ScrollText::Document ticker;
        ticker.documentLayout()->setPaintDevice(&device);
        ScrollText::layoutDocument(ticker, rich, 320, true);
        assert(ticker.blockCount() == 1 && ticker.begin().layout()->lineCount() == 1);
        assert(ticker.idealWidth() > 320 && ticker.toPlainText().contains("•"));
        bool bold = false, italic = false, underline = false, color = false;
        QStringList fonts;
        for (auto it = ticker.begin().begin(); !it.atEnd(); ++it) {
            const auto format = it.fragment().charFormat();
            bold |= format.fontWeight() >= QFont::Bold; italic |= format.fontItalic();
            underline |= format.fontUnderline(); color |= format.foreground().color() == QColor("#ff8000");
            fonts += format.fontFamilies().toStringList();
        }
        fonts.removeDuplicates(); assert(bold && italic && underline && color && fonts.size() >= 3);
        ScrollText::layoutDocument(ticker, QString("<p>") + QString(3000, 'W') + "</p>", 320, true);
        assert(ticker.blockCount() == 1 && ticker.begin().layout()->lineCount() == 1 && ticker.idealWidth() > 10000);
        const QString shortText = "<p style='font-size:16px;color:#ffd080'>AB</p>";
        for (const auto &direction : {"up", "down", "left", "right"}) {
            ScrollText::Motion motion; motion.direction = direction;
            for (bool loop : {false, true}) for (double speed : {40.0, 80.0, 160.0}) {
                motion.loop = loop; motion.gap = 12;
                Pixels sameTime;
                for (int fps : {25, 30, 50, 60}) {
                    profile.set_frame_rate(fps, 1);
                    Mlt::Producer source(profile, "nanotank_scrolltext");
                    source.set("scrolltext.html", shortText.toUtf8().constData());
                    source.set("scrolltext.speed", speed);
                    source.set("length", fps * 120); source.set("out", fps * 120 - 1);
                    ScrollText::writeMotion(source.get_properties(), motion);
                    const auto image = at(source, 2 * fps);
                    if (sameTime.empty()) sameTime = image;
                    assert(image == sameTime); // Same rational source time at all four rates.
                    assert(image == reference(shortText, 2, speed, motion));
                    assert(clear(at(source, 0)));
                    for (int frame : {fps * 7, fps, fps * 4, fps * 2}) {
                        const auto expected = reference(shortText, double(frame) / fps, speed, motion);
                        assert(at(source, frame) == expected);
                    }
                    if (!loop) assert(clear(at(source, fps * 110)));
                    else assert(!clear(at(source, fps * 110)));
                }
            }
            // Boundaries and long-running phase: no growing copy count or drift.
            motion.loop = true; motion.gap = 0;
            const QSizeF extent(17.5, 12.25), view(320, 180);
            const double period = motion.horizontal() ? extent.width() : extent.height();
            auto early = ScrollText::positions(extent, view, 100.25, period, motion, {});
            auto late = ScrollText::positions(extent, view, 100000100.25, period, motion, {});
            assert(early == late && early.size() > 5 && early.size() < 40);
            profile.set_frame_rate(25, 1);
            Mlt::Producer source(profile, "nanotank_scrolltext");
            source.set("scrolltext.html", rich.toUtf8().constData());
            source.set("length", 10000); source.set("out", 9999);
            ScrollText::writeMotion(source.get_properties(), motion);
            auto shadow = ScrollText::readShadow(source.get_properties());
            shadow.enabled = true; shadow.x = -3; shadow.y = 5; shadow.blur = 4;
            ScrollText::writeShadow(source.get_properties(), shadow);
            const auto expected = at(source, 175);
            assert(!clear(expected));
            std::unique_ptr<Mlt::Producer> cut(source.cut(125, 500));
            assert(at(*cut, 50) == expected);
            Mlt::Playlist split(profile); split.append(source, 0, 174); split.append(source, 175, 500);
            assert(at(split, 175) == expected);
            const auto saved = xml(profile, source);
            Mlt::Producer loaded(profile, "xml-string", saved.c_str());
            assert(loaded.is_valid() && at(loaded, 175) == expected);
            assert(ScrollText::readMotion(loaded.get_properties()) == motion);
            assert(QString::fromUtf8(loaded.get("scrolltext.html")) == rich);
            source.seek(175); std::unique_ptr<Mlt::Frame> frame(source.get_frame());
            source.set("scrolltext.direction", "up"); source.set("scrolltext.loop", 0);
            source.set("scrolltext.gap", 999);
            assert(pixels(*frame) == expected);
            // Both sides of cycle boundaries, with fractional period and arbitrary seek order.
            source.set("scrolltext.html", shortText.toUtf8().constData());
            shadow.enabled = false; ScrollText::writeShadow(source.get_properties(), shadow);
            motion.gap = 5.25; ScrollText::writeMotion(source.get_properties(), motion);
            for (int n : {151, 150, 149, 1001, 999, 1000, 1, 0, 501})
                assert(at(source, n) == reference(shortText, n / 25.0, 80, motion));
        }
        if (argc == 3) exportFixtures(profile, rich, QString::fromLocal8Bit(argv[2]));
        bootstrap.set("scrolltext.html", "<p></p><p> </p>");
        ScrollText::Motion empty; empty.direction = "left"; empty.loop = true;
        ScrollText::writeMotion(bootstrap.get_properties(), empty);
        assert(clear(at(bootstrap, 10000)));
    }
    Mlt::Factory::close();
    std::cout << "PASS: four directions; loops/multiple copies; no-wrap rich layout; short/long text; 40/80/160 at 25/30/50/60 fps; long phase; seeks/boundaries; shadow; cut/split/XML/snapshot\n";
}
