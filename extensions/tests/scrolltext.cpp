// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include <Mlt.h>
#include <QAbstractTextDocumentLayout>
#include <QImage>
#include <QTextDocument>
#include <cmath>
#include <algorithm>
#include <cassert>
#include <fstream>
#include <future>
#include <iostream>
#include <memory>
#include <vector>

using Pixels = std::vector<uint8_t>;
static Pixels pixels(Mlt::Frame &frame, int width = 320, int height = 180)
{
    mlt_image_format format = mlt_image_rgba;
    auto *p = frame.get_image(format, width, height);
    assert(p && format == mlt_image_rgba && width > 0 && height > 0);
    return Pixels(p, p + width * height * 4);
}
static Pixels at(Mlt::Producer &p, int n)
{
    p.seek(n);
    std::unique_ptr<Mlt::Frame> frame(p.get_frame());
    assert(frame && frame->is_valid());
    return pixels(*frame);
}
static std::string xml(Mlt::Profile &profile, Mlt::Producer &producer)
{
    Mlt::Consumer consumer(profile, "xml", "string");
    consumer.set("store", "shotcut");
    consumer.connect(producer);
    consumer.start();
    assert(consumer.get("string"));
    return consumer.get("string");
}
// Independently measure the HTML on a fixed-DPI paint device, then check
// inclusive end-frame rounding and actual rendered alpha at/after completion.
static void checkDuration(Mlt::Profile &profile)
{
    Mlt::Producer source(profile, "nanotank_scrolltext");
    assert(source.is_valid());
    QImage device(1, 1, QImage::Format_RGBA8888);
    device.setDotsPerMeterX(qRound(96.0 / .0254));
    device.setDotsPerMeterY(qRound(96.0 / .0254));
    QTextDocument document;
    document.documentLayout()->setPaintDevice(&device);
    document.setDocumentMargin(0);
    document.setHtml(QString::fromUtf8(source.get("scrolltext.html")));
    document.setTextWidth(profile.width());
    const double speed = source.get_double("scrolltext.speed");
    assert(speed == 80);
    const double completion = (profile.height() + document.size().height()) / speed;
    const int end = int(std::ceil(completion * profile.frame_rate_num() / profile.frame_rate_den()));
    assert(source.get_out() == end && source.get_length() == end + 1);
    auto clear = [](const Pixels &image) {
        return std::all_of(image.begin(), image.end(), [](uint8_t value) { return value == 0; });
    };
    assert(clear(at(source, end)));
    // A point half a second before completion still contains the final line.
    assert(!clear(at(source, end - int(std::ceil(profile.fps() / 2)))));
    const int middle = end / 2;
    const auto visible = at(source, middle);
    assert(!clear(visible));
    source.set("length", end + 251);
    source.set("out", end + 250);
    assert(at(source, middle) == visible);
    for (int n : {end + 1, end + 25, end + 250, end})
        assert(clear(at(source, n)));
    const auto saved = xml(profile, source);
    Mlt::Producer loaded(profile, "xml-string", saved.c_str());
    assert(loaded.is_valid() && clear(at(loaded, end + 250)));
    assert(at(loaded, middle) == visible);
    std::cout << "Duration " << profile.width() << 'x' << profile.height()
              << ' ' << profile.frame_rate_num() << '/' << profile.frame_rate_den()
              << ": text height=" << document.size().height() << ", frames=" << end + 1 << '\n';
}
int main(int argc, char **argv)
{
    assert(argc == 2 || argc == 3);
    std::cerr << "factory init\n";
    assert(mlt_factory_init(argv[1]));
    std::cerr << "factory ready\n";
    {
        Mlt::Profile durationProfile("atsc_1080p_25");
        checkDuration(durationProfile);
        durationProfile.set_width(3840); durationProfile.set_height(2160);
        checkDuration(durationProfile);
        durationProfile.set_width(320); durationProfile.set_height(180);
        checkDuration(durationProfile);
        durationProfile.set_width(1080); durationProfile.set_height(1920);
        durationProfile.set_frame_rate(30000, 1001);
        checkDuration(durationProfile);
        Mlt::Profile profile("atsc_1080p_25");
        profile.set_width(320); profile.set_height(180);
        Mlt::Producer source(profile, "nanotank_scrolltext");
        std::cerr << "source created\n";
        assert(source.is_valid()); // also exercises headless Qt bootstrap
        std::cerr << "first frames\n";
        auto start = at(source, 0), visible = at(source, 50);
        assert(std::all_of(start.begin(), start.end(), [](uint8_t p) { return p == 0; }));
        std::cerr << "frames ready\n";
        int ink = 0, transparent = 0, edge = 0;
        for (size_t i = 0; i < visible.size(); i += 4) {
            ink += visible[i + 3] > 0;
            transparent += visible[i + 3] == 0;
            edge += visible[i + 3] > 0 && visible[i + 3] < 255;
        }
        assert(ink > 100 && transparent > 100 && edge > 0);
        assert(at(source, 50) == visible);
        for (int n : {99, 1, 70, 0, 50}) {
            auto first = at(source, n);
            (void) at(source, 15);
            assert(at(source, n) == first);
        }
        const auto end = at(source, source.get_out());
        assert(std::all_of(end.begin(), end.end(), [](uint8_t v) { return v == 0; }));
        // Actual MLT cuts, including a split into two cuts of the same source.
        std::unique_ptr<Mlt::Producer> cut(source.cut(25, 99));
        assert(at(*cut, 25) == visible);
        Mlt::Playlist split(profile);
        split.append(source, 0, 49); split.append(source, 50, 99);
        assert(at(split, 50) == visible);
        assert(at(split, 49) == at(source, 49));
        assert(at(split, 99) == at(source, 99));
        source.set("length", 1500); source.set("out", 1499);
        assert(at(source, 50) == visible);
        const std::string saved = xml(profile, source);
        Mlt::Producer loaded(profile, "xml-string", saved.c_str());
        assert(loaded.is_valid() && at(loaded, 50) == visible);
        assert(saved.find("scrolltext.html") != std::string::npos);
        const auto splitXml = xml(profile, split);
        Mlt::Producer loadedSplit(profile, "xml-string", splitXml.c_str());
        assert(at(loadedSplit, 50) == visible);
        // Deferred frames keep settings, source time and renderer alive even
        // after source destruction; parallel callbacks serialize Qt access.
        std::vector<std::unique_ptr<Mlt::Frame>> frames;
        auto temporary = std::make_unique<Mlt::Producer>(profile, "nanotank_scrolltext");
        for (int i = 0; i < 8; ++i) {
            temporary->seek(50);
            frames.emplace_back(temporary->get_frame());
        }
        temporary->set("scrolltext.html", "changed after frame creation");
        temporary.reset();
        std::vector<std::future<Pixels>> futures;
        for (auto &f : frames)
            futures.emplace_back(std::async(std::launch::async, [&f] { return pixels(*f); }));
        for (auto &f : futures) assert(f.get() == visible);
        frames.clear();
        // Equal rational source time at a fractional rate.
        Mlt::Profile rational("atsc_1080p_25");
        rational.set_width(320); rational.set_height(180);
        rational.set_frame_rate(50000, 1001);
        profile.set_frame_rate(25000, 1001);
        Mlt::Producer r(profile, "nanotank_scrolltext");
        Mlt::Producer r2(rational, "nanotank_scrolltext");
        assert(at(r, 50) == at(r2, 100));
        if (argc == 3) {
            profile.set_frame_rate(25, 1);
            const std::string dir(argv[2]);
            Mlt::Producer background(profile, "avformat", (dir + "/background.mkv").c_str());
            assert(background.is_valid());
            Mlt::Playlist lower(profile), upper(profile);
            lower.append(background, 0, 99); upper.append(source, 0, 99);
            Mlt::Tractor tractor(profile);
            tractor.set_track(lower, 0); tractor.set_track(upper, 1);
            Mlt::Transition blend(profile, "qtblend");
            assert(blend.is_valid());
            blend.set("a_track", 0); blend.set("b_track", 1);
            tractor.plant_transition(blend, 0, 1);
            tractor.set_in_and_out(0, 99);
            std::ofstream(dir + "/project.mlt") << xml(profile, tractor);
            std::ofstream(dir + "/source.mlt") << saved;
        }
    }
    Mlt::Factory::close();
    std::cout << "PASS: headless bootstrap; RGBA/alpha; seeks; real cut/split; extension; XML; deferred parallel frames and teardown; rational source time\n";
}
