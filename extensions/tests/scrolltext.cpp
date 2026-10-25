// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include <Mlt.h>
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
int main(int argc, char **argv)
{
    assert(argc == 2 || argc == 3);
    std::cerr << "factory init\n";
    assert(mlt_factory_init(argv[1]));
    std::cerr << "factory ready\n";
    {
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
        const auto end = at(source, 749);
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
