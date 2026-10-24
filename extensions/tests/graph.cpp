// Copyright (C) 2026 NanoTank.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/transitions/videotransition.h"
#include <Mlt.h>
#include <cassert>
#include <fstream>
#include <iostream>
#include <QCoreApplication>
#include <QUndoStack>

static Mlt::Service *findAudio(Mlt::Producer &producer)
{
    std::unique_ptr<Mlt::Service> s(producer.producer());
    while (s && s->is_valid()) {
        if (QString::fromUtf8(s->get("mlt_service")) == "mix")
            return s.release();
        s.reset(s->producer());
    }
    return nullptr;
}
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    assert(argc == 2 || argc == 3);
    assert(mlt_factory_init(argv[1]));
    {
        Mlt::Profile profile("atsc_1080p_25");
        profile.set_width(160);
        profile.set_height(90);
        const QString dir = argc == 3 ? QString::fromUtf8(argv[2]) : QString();
        Mlt::Producer a(profile,
                        dir.isEmpty() ? "color" : "avformat",
                        dir.isEmpty() ? "red" : (dir + "/a.mkv").toUtf8().constData());
        Mlt::Producer b(profile,
                        dir.isEmpty() ? "color" : "avformat",
                        dir.isEmpty() ? "blue" : (dir + "/b.mkv").toUtf8().constData());
        Mlt::Playlist list(profile);
        list.append(a, 0, 49);
        list.append(b, 0, 49);
        assert(list.mix(0, 25) == 0);
        std::unique_ptr<Mlt::Producer> cut(list.get_clip(1));
        auto parent = cut->parent();
        parent.set("shotcut:transition", "lumaMix");
        Mlt::Transition video(profile, "luma"), audio(profile, "mix:-2");
        list.mix_add(1, &video);
        list.mix_add(1, &audio);
        std::unique_ptr<Mlt::Service> audioBefore(findAudio(parent));
        assert(audioBefore);
        const auto normal = Extensions::readState(parent);
        Extensions::State speed;
        speed.service = "speedzoom_transition";
        speed.properties["switch_point"] = "0.2";
        speed.properties["speedzoom_version"] = "1";
        speed.properties["zoom"] = "4.5";
        speed.properties["motion_blur"] = "0.85";
        QUndoStack undo;
        auto apply = [&](const Extensions::State &s) {
            return Extensions::applyState(parent, profile, s);
        };
        undo.push(new Extensions::ChangeCommand(apply, normal, speed));
        assert(Extensions::readState(parent).service == speed.service);
        const auto migrated = Extensions::readState(parent);
        assert(migrated.properties.value("warp_migration") == "v1-to-v2-1");
        assert(migrated.properties.value("warp_style") == "ae-warp-v2");
        assert(migrated.properties.value("warp_a_end").toDouble() == 4.5);
        assert(qAbs(migrated.properties.value("warp_b_start").toDouble() - 1 / 4.5) < 1e-14);
        assert(migrated.properties.value("warp_blur").toDouble() == .85);
        undo.undo();
        assert(Extensions::readState(parent).service == "luma");
        undo.redo();
        assert(Extensions::readState(parent).properties.value("switch_point") == "0.2");
        std::unique_ptr<Mlt::Service> audioAfter(findAudio(parent));
        assert(audioBefore->get_service() == audioAfter->get_service());
        assert(QString(parent.get("shotcut:transition")) == "lumaMix");
        auto t = Extensions::videoTransition(parent);
        assert(t->get_in() == 0 && t->get_out() == 24);
        // Seek backward/forward through the *real mix tractor*, requesting image data.
        for (int n : {24, 0, 5, 4, 12, 0, 24}) {
            parent.seek(n);
            std::unique_ptr<Mlt::Frame> f(parent.get_frame());
            mlt_image_format fmt = mlt_image_rgba;
            int w = 160, h = 90;
            auto image = f->get_image(fmt, w, h);
            assert(image && fmt == mlt_image_rgba);
            assert(n >= 5 ? image[2] > 200 && image[0] < 30 : image[0] > 200 && image[2] < 30);
        }
        for (int i = 0; i < 50; ++i) {
            assert(Extensions::applyState(parent, profile, normal));
            assert(Extensions::applyState(parent, profile, speed));
            int count = 0;
            std::unique_ptr<Mlt::Service> service(parent.producer());
            while (service && service->is_valid()) {
                if (service->type() == mlt_service_transition_type)
                    ++count;
                service.reset(service->producer());
            }
            assert(count == 2); // Exactly one audio and one video service.
        }
        // XML clone is the same path used for Shotcut's embedded preview.
        Mlt::Consumer xml(profile, "xml", "string");
        xml.set("store", "shotcut");
        xml.connect(parent);
        xml.start();
        const QString saved = QString::fromUtf8(xml.get("string"));
        assert(saved.contains("speedzoom_transition") && saved.contains("switch_point"));
        if (!dir.isEmpty()) {
            std::ofstream((dir + "/graph-speed.mlt").toStdString()) << saved.toStdString();
            assert(Extensions::applyState(parent, profile, normal));
            Mlt::Consumer ordinary(profile, "xml", "string");
            ordinary.set("store", "shotcut");
            ordinary.connect(parent);
            ordinary.start();
            std::ofstream((dir + "/graph-luma.mlt").toStdString()) << ordinary.get("string");
            assert(Extensions::applyState(parent, profile, speed));
        }
        Mlt::Producer loaded(profile, "xml-string", saved.toUtf8().constData());
        assert(loaded.is_valid());
        const auto state = Extensions::readState(loaded);
        assert(state.service == speed.service && state.properties.value("switch_point") == "0.2");
        assert(Extensions::applyState(loaded, profile, normal));
        assert(state.properties.value("warp_migration") == "v1-to-v2-1");
        assert(state.properties.value("warp_preset") == "custom");
        assert(Extensions::applyState(loaded, profile, state));
        const auto canonical = Extensions::readState(loaded);
        assert(canonical.properties == state.properties);
        Mlt::Consumer migratedXml(profile, "xml", "string");
        migratedXml.set("store", "shotcut");
        migratedXml.connect(loaded);
        migratedXml.start();
        Mlt::Producer reloaded(profile, "xml-string", migratedXml.get("string"));
        assert(reloaded.is_valid());
        assert(Extensions::readState(reloaded).properties == canonical.properties);
        // Existing model trim functions set all transition in/out points this way.
        auto resized = Extensions::videoTransition(loaded);
        resized->set_in_and_out(0, 9);
        assert(resized->get_length() == 10);
        assert(Extensions::applyState(loaded, profile, normal));
        assert(Extensions::applyState(loaded, profile, speed));
        assert(Extensions::videoTransition(loaded)->get_out() == 9);
        Extensions::State invalid;
        invalid.service = "unknown";
        assert(!Extensions::applyState(loaded, profile, invalid));
        assert(Extensions::readState(loaded).service == speed.service);
    }
    Mlt::Factory::close();
    std::cout << "PASS: real playlist mix, service exchange, audio identity, undo/redo, seek, XML "
                 "clone and resized bounds\n";
}
