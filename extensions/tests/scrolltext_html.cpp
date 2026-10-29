// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "../scrolltext/scrolltexthtml.h"
#include <Mlt.h>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <cassert>
#include <iostream>

static QImage paint(const QString &html)
{
    QImage result(640, 480, QImage::Format_RGBA8888_Premultiplied);
    ScrollText::setupDevice(result); result.fill(Qt::transparent);
    ScrollText::Document doc;
    doc.documentLayout()->setPaintDevice(&result);
    doc.setDocumentMargin(0); doc.setHtml(html); doc.setTextWidth(640);
    QPainter painter(&result); doc.drawContents(&painter);
    return result;
}
static void save(const QString &path, const QByteArray &bytes)
{
    QFile file(path); assert(file.open(QIODevice::WriteOnly)); assert(file.write(bytes) == bytes.size());
}
static QByteArray frameAt(Mlt::Producer &source, int frame)
{
    source.seek(frame); std::unique_ptr<Mlt::Frame> image(source.get_frame());
    int width = 640, height = 480; auto format = mlt_image_rgba;
    const auto *pixels = image->get_image(format, width, height);
    assert(pixels && format == mlt_image_rgba && width == 640 && height == 480);
    return QByteArray(reinterpret_cast<const char *>(pixels), width * height * 4);
}
static void checkMotion(const QString &html)
{
    for (const auto &direction : {"up", "left"}) for (bool loop : {false, true}) {
        QByteArray expected;
        for (int fps : {25, 30, 50, 60}) {
            Mlt::Profile profile("atsc_1080p_25"); profile.set_width(640); profile.set_height(480);
            profile.set_frame_rate(fps, 1);
            Mlt::Producer source(profile, "nanotank_scrolltext"); assert(source.is_valid());
            source.set("scrolltext.html", html.toUtf8().constData());
            source.set("scrolltext.speed", direction == QString("up") ? 120 : 300);
            source.set("scrolltext.direction", direction); source.set("scrolltext.loop", int(loop));
            source.set("scrolltext.gap", 70);
            source.set("scrolltext.shadow.enabled", 1); source.set("scrolltext.shadow.blur", 2);
            const auto visible = frameAt(source, fps * 2);
            if (expected.isEmpty()) expected = visible;
            assert(visible == expected);
            frameAt(source, fps * 10); frameAt(source, 0);
            assert(frameAt(source, fps * 2) == visible); // Seeking independent of request order.
            std::unique_ptr<Mlt::Producer> cut(source.cut(fps, fps * 4 - 1));
            assert(frameAt(*cut, fps) == visible); // Source phase retained by trimming.
            Mlt::Consumer xml(profile, "xml", "string"); xml.set("store", "shotcut");
            xml.connect(source); xml.start(); assert(xml.get("string"));
            Mlt::Producer loaded(profile, "xml-string", xml.get("string"));
            assert(loaded.is_valid() && frameAt(loaded, fps * 2) == visible);
        }
    }
}
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QString decoded;
    assert(ScrollText::decodeHtml("<meta charset='windows-1252'><p>Gr\374\337e \200</p>", decoded));
    assert(decoded.contains("Grüße €"));
    assert(ScrollText::decodeHtml("<meta http-equiv='content-type' content='text/html; charset=iso-8859-1'><p>Gr\374\337e</p>", decoded));
    assert(decoded.contains("Grüße"));
    assert(!ScrollText::decodeHtml("<meta charset='utf-8'><p>\xff</p>", decoded));
    assert(!ScrollText::decodeHtml("<meta charset='unknown-encoding'><p>ASCII</p>", decoded));
    assert(ScrollText::decodeHtml("<!-- <meta charset='unknown-encoding'> --><p>ASCII</p>", decoded));
    assert(argc == 3);
    Mlt::Factory::init(argv[2]);
    const QString output = QString::fromLocal8Bit(argv[1]);
    QJsonArray cases;
    const QList<QPair<QString, QString>> corpus{
        {"supported", "<html><head><style>.title{color:#ff8000;font-size:28px}p{line-height:150%}</style></head><body style='font-family:DejaVu Sans;color:white;font-size:20px'><h1 class='title'>NanoTank ÄΩ</h1><p align='center'><b>Fett</b> <i>Kursiv</i> <u>Unterstrichen</u><br>Grüße &amp; שלום</p><p style='background-color:rgba(20,80,180,0.5);text-align:right'>Transparenter Balken</p><table border='1' cellpadding='4' width='90%'><tr><td>Regie</td><td style='color:#ffd080'>NanoTank</td></tr><tr><td colspan='2'>Unicode: café • e&#769; — Ελληνικά</td></tr></table></body></html>"},
        {"semantic", "<body style='font-family:DejaVu Sans;font-size:26px;color:white'><p><del>Alt</del> <ins>Neu</ins> <mark>Wichtig ÄΩ</mark></p><p><del><i>Verschachtelt</i></del> <mark style='background-color:#ff8000'>Orange</mark></p></body>"},
        {"losses", "<html><head><style>.unused{letter-spacing:7px}.shadow{text-shadow:2px 3px 4px black}</style></head><body style='font-family:DejaVu Sans;color:white;font-size:20px'><p class='shadow'>CSS-Schatten</p><p style='letter-spacing:4px'>Abstand</p><p style='opacity:0.4'>Deckkraft</p><p style='font-size:2em'>Relative Größe</p><div style='display:flex'><p>Linke Spalte</p><p>Rechte Spalte</p></div><p>Grüße Ω</p></body></html>"}
    };
    for (const auto &entry : corpus) {
        auto imported = ScrollText::importWithReport(entry.second);
        auto old = ScrollText::importHtml(entry.second);
        save(output + "/" + entry.first + ".html", entry.second.toUtf8());
        save(output + "/" + entry.first + "-import.html", imported.html.toUtf8());
        save(output + "/" + entry.first + "-before.html", old.toUtf8());
        assert(paint(entry.second).save(output + "/" + entry.first + "-qt-source.png"));
        assert(paint(old).save(output + "/" + entry.first + "-before.png"));
        assert(paint(imported.html).save(output + "/" + entry.first + "-after.png"));
        cases.append(QJsonObject{{"case", entry.first}, {"losses", QJsonArray::fromStringList(imported.losses)},
            {"qt_source_equals_old_import", paint(entry.second) == paint(old)},
            {"old_equals_new", paint(old) == paint(imported.html)},
            {"height", ScrollText::documentSize(imported.html, 640, false).height()},
            {"ticker_width", ScrollText::documentSize(imported.html, 640, true).width()}});
        if (entry.first == "supported") {
            assert(imported.losses.isEmpty()); assert(paint(old) == paint(imported.html));
        }
        if (entry.first == "semantic") {
            assert(imported.losses.isEmpty()); assert(paint(old) != paint(imported.html));
            ScrollText::Document document; document.setHtml(imported.html);
            bool strike = false, underline = false, highlight = false, highlightBlack = false;
            for (auto b = document.begin(); b.isValid(); b = b.next()) for (auto it = b.begin(); !it.atEnd(); ++it) {
                const auto f = it.fragment().charFormat(); strike |= f.fontStrikeOut();
                underline |= f.fontUnderline(); highlight |= f.background().color() == QColor(Qt::yellow);
                highlightBlack |= f.background().color() == QColor(Qt::yellow) && f.foreground().color() == QColor(Qt::black);
            }
            assert(strike && underline && highlight && highlightBlack);
        }
        if (entry.first == "losses") {
            auto expected = QStringList{"text-shadow", "opacity", "font-size", "display"};
            auto losses = imported.losses; losses.sort(); expected.sort(); assert(losses == expected);
            assert(paint(entry.second) == paint(imported.html));
            ScrollText::Document edited; edited.setHtml(imported.html);
            auto roundtrip = ScrollText::exportHtml(edited);
            assert(paint(roundtrip) == paint(imported.html));
            assert(!roundtrip.contains("scrolltext-spacing:"));
        }
    }
    for (const auto &html : {
             "<p style='line-height:1.5;letter-spacing:normal;opacity:1;text-shadow:none'>Text</p>",
             "<!-- <p style='opacity:0.5'>comment</p> --><p title='a > b'>normal</p>",
             "<style>.unused{opacity:0.5}p{color:white}</style><p>normal</p>",
             "<script>var s=\"<p style='opacity:0.5'>\";</script><p>normal</p>",
             "<p style='text-shadow:nonsense;opacity:garbage;font-size:unknown'>normal</p>",
             "<style>.used{opacity:0.5;opacity:1}</style><p class='used'>normal</p>",
             "<p style='font-size:2em;font:20px DejaVu Sans'>normal</p>",
             "<p style='opacity:0.5;all:initial'>normal</p>",
             "<p style='letter-spacing:0em;text-shadow:2px 2px transparent'>normal</p>",
             "<style>/* p {opacity:0.5} */ p {color:red}</style><p>normal</p>"})
        assert(ScrollText::importWithReport(html).losses.isEmpty());
    assert(ScrollText::importWithReport("<style>.unused{opacity:0.5}</style><p style='color:#010203'>Normal</p>").losses.isEmpty());
    const auto spacing = ScrollText::importWithReport("<table><tr><td style='letter-spacing:2pt'><b>A&amp;B Ω</b><br>C</td><td><span style='letter-spacing:-1px'>D</span><i style='letter-spacing:3px'>EF</i></td></tr></table>");
    ScrollText::Document spaced; spaced.setHtml(spacing.html);
    for (int i = 0; i < 5; ++i) {
        auto saved = ScrollText::exportHtml(spaced); spaced.setHtml(saved);
        assert(paint(saved) == paint(spacing.html));
    }
    assert(spacing.losses.isEmpty() && !spacing.html.contains("scrolltext-spacing:"));
    checkMotion(spacing.html);
    auto removed = ScrollText::importWithReport("<p>Text<img src='file:///blocked.png'><a href='https://example.invalid'>Link</a></p>");
    assert(removed.losses.contains("img") && removed.losses.contains("a[href]"));
    assert(!removed.html.contains("file:///") && !removed.html.contains("https://example.invalid"));
    QString longText = "<body style='font-size:150px;color:white'>";
    for (int i = 0; i < 500; ++i) longText += "<p>Grüße Ω " + QString::number(i) + "</p>";
    longText += "</body>";
    auto longImport = ScrollText::importWithReport(longText);
    assert(longImport.losses.isEmpty());
    assert(ScrollText::documentSize(longImport.html, 640, false).height() > 50000);
    assert(ScrollText::documentSize(longImport.html, 640, true).width() > 50000);
    save(output + "/html-results.json", QJsonDocument(cases).toJson());
    Mlt::Factory::close();
    std::cout << "PASS: HTML semantics, letter-spacing roundtrips, diagnostics, encoding, Unicode, long 150px text; imported spacing at 25/30/50/60 fps with shadow/loop/seeking/trim/XML\n";
}
