// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "../scrolltext/scrolltextdocument.h"
#include <Mlt.h>
#include <QFile>
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
using Pixels = std::vector<uint8_t>;
static Pixels image(Mlt::Producer &source, int position, int width = 320, int height = 180)
{
    source.seek(position);
    std::unique_ptr<Mlt::Frame> frame(source.get_frame());
    mlt_image_format format = mlt_image_rgba;
    const auto *data = frame->get_image(format, width, height);
    assert(data && format == mlt_image_rgba);
    return Pixels(data, data + width * height * 4);
}
static bool clear(const Pixels &pixels)
{
    return std::all_of(pixels.begin(), pixels.end(), [](uint8_t v) { return v == 0; });
}
// Independent source-over oracle from straight RGBA and a shifted glyph alpha.
// Compare alpha and premultiplied colors to avoid undefined RGB at alpha=0.
static void hardOracle(const Pixels &text, const Pixels &rendered, int width, int height,
                       int dx, int dy, const ScrollText::Shadow &shadow)
{
    int shadowOnly = 0, opaque = 0;
    for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
        const size_t i = (size_t(y) * width + x) * 4;
        const int sx = x - dx, sy = y - dy;
        const int mask = sx >= 0 && sx < width && sy >= 0 && sy < height
            ? text[(size_t(sy) * width + sx) * 4 + 3] : 0;
        const int sa = qRound(mask * shadow.opacity), a = text[i + 3];
        const double expectedAlpha = a + sa * (255 - a) / 255.0;
        assert(std::abs(rendered[i + 3] - expectedAlpha) <= 1.1);
        const int colors[] = {shadow.color.red(), shadow.color.green(), shadow.color.blue()};
        for (int c = 0; c < 3; ++c) {
            const double expected = text[i + c] * a / 255.0
                + colors[c] * sa / 255.0 * (255 - a) / 255.0;
            const double actual = rendered[i + c] * rendered[i + 3] / 255.0;
            assert(std::abs(actual - expected) <= 2.1);
        }
        if (a == 255) { ++opaque; assert(std::equal(text.begin() + i, text.begin() + i + 4, rendered.begin() + i)); }
        if (!a && sa) ++shadowOnly;
    }
    assert(opaque > 20);
    if (dx || dy) assert(shadowOnly > 20);
}
int main(int argc, char **argv)
{
    assert(argc == 2);
    assert(mlt_factory_init(argv[1]));
    {
        Mlt::Profile profile("atsc_1080p_25");
        profile.set_width(320); profile.set_height(180);
        Mlt::Producer source(profile, "nanotank_scrolltext");
        source.set("scrolltext.html", "<body style='font-size:20px;color:#ff8000'>"
                   "<p><b>Bold <i>Italic</i></b></p>"
                   "<p style='font-family:serif;color:rgba(0,255,80,0.5)'><u>Transparent Serif</u></p>"
                   "<p style='font-family:monospace;color:white'>Mono</p></body>");
        const auto text = image(source, 50);
        assert(!clear(text));
        auto shadow = ScrollText::readShadow(source.get_properties());
        assert(!shadow.enabled && shadow.color == QColor(Qt::black));
        shadow.x = 14; shadow.y = 8; shadow.blur = 0;
        shadow.color = QColor("#2030c0");
        ScrollText::writeShadow(source.get_properties(), shadow);
        assert(image(source, 50) == text); // Disabled settings never change old output.
        shadow.enabled = true;
        for (double opacity : {0.0, .5, 1.0}) {
            shadow.opacity = opacity;
            for (auto offset : {QPoint(14, 8), QPoint(-12, -8), QPoint(0, 0)}) {
                shadow.x = offset.x(); shadow.y = offset.y();
                ScrollText::writeShadow(source.get_properties(), shadow);
                const auto rendered = image(source, 50);
                if (!opacity) assert(rendered == text);
                else hardOracle(text, rendered, 320, 180, offset.x(), offset.y(), shadow);
            }
        }
        // Preview scales project-pixel offsets; use the independently rendered
        // low-resolution text as the contour oracle, including antialiasing.
        shadow.x = 14; shadow.y = 8; shadow.opacity = .75;
        shadow.enabled = false; ScrollText::writeShadow(source.get_properties(), shadow);
        const auto smallText = image(source, 50, 160, 90);
        shadow.enabled = true; ScrollText::writeShadow(source.get_properties(), shadow);
        hardOracle(smallText, image(source, 50, 160, 90), 160, 90, 7, 4, shadow);
        const auto hard = image(source, 50);
        shadow.blur = 6; ScrollText::writeShadow(source.get_properties(), shadow);
        const auto soft = image(source, 50);
        assert(soft != hard);
        int spread = 0;
        for (size_t i = 3; i < soft.size(); i += 4) spread += soft[i] > 0 && !hard[i];
        assert(spread > 30); // Blur extends glyph coverage, not a rectangular box.
        source.seek(50);
        std::unique_ptr<Mlt::Frame> snapshot(source.get_frame());
        shadow.enabled = false; ScrollText::writeShadow(source.get_properties(), shadow);
        mlt_image_format format = mlt_image_rgba; int width = 320, height = 180;
        const auto *data = snapshot->get_image(format, width, height);
        assert(data && Pixels(data, data + soft.size()) == soft);
        assert(image(source, 50) == text);
        shadow.enabled = true; ScrollText::writeShadow(source.get_properties(), shadow);
        Mlt::Consumer xml(profile, "xml", "string");
        xml.set("store", "shotcut"); xml.connect(source); xml.start();
        Mlt::Producer loaded(profile, "xml-string", xml.get("string"));
        assert(loaded.is_valid() && ScrollText::readShadow(loaded.get_properties()) == shadow);
        assert(image(loaded, 50) == soft);
        source.set("length", 2501); source.set("out", 2500);
        assert(clear(image(source, 2400)));
        assert(image(source, 50) == soft);
        // Shadow remains visible after glyphs have exited, and glyphs outside
        // the left viewport may still cast a positive-offset shadow inside it.
        source.set("scrolltext.html", "<p style='font-size:24px;color:white'>Tail</p>");
        const auto html = QString::fromUtf8(source.get("scrolltext.html"));
        const double extent = ScrollText::textHeight(html, 320);
        const int end = int(std::ceil((180 + extent) / 80 * 25));
        shadow.y = 30; shadow.blur = 0; ScrollText::writeShadow(source.get_properties(), shadow);
        assert(!clear(image(source, end)));
        shadow.enabled = false; ScrollText::writeShadow(source.get_properties(), shadow);
        assert(clear(image(source, end)));
        shadow.enabled = true; shadow.y = 0; shadow.x = 30;
        source.set("scrolltext.html", "<p style='margin-left:-25px;font-size:24px;color:white'>EDGE</p>");
        ScrollText::writeShadow(source.get_properties(), shadow);
        assert(!clear(image(source, 50)));
        // Broken/nonfinite project values use bounded deterministic fallbacks.
        source.set("scrolltext.shadow.blur", -10);
        source.set("scrolltext.shadow.opacity", 9);
        assert(ScrollText::readShadow(source.get_properties()).blur == 0);
        assert(ScrollText::readShadow(source.get_properties()).opacity == 1);
    }
    Mlt::Factory::close();
    std::cout << "PASS: disabled compatibility, contour/source-over RGBA, opacity 0/50/100, signed offsets, preview scale, soft blur, snapshots, XML, transparent tail\n";
}
