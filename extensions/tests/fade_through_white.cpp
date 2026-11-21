// Copyright (C) 2026 NanoTank.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/transitions/videotransition.h"
#include <Mlt.h>
#include <QColor>
#include <QCoreApplication>
#include <cassert>
#include <fstream>
#include <iostream>

static std::unique_ptr<Mlt::Transition> audioTransition(Mlt::Producer &producer)
{
    std::unique_ptr<Mlt::Service> service(producer.producer());
    while (service && service->is_valid()) {
        if (service->type() == mlt_service_transition_type
            && QString::fromUtf8(service->get("mlt_service")) == "mix")
            return std::make_unique<Mlt::Transition>(*service);
        service.reset(service->producer());
    }
    return {};
}

static QString save(Mlt::Producer &producer, Mlt::Profile &profile, const QString &file)
{
    Mlt::Consumer xml(profile, "xml", "string");
    xml.set("store", "shotcut");
    assert(xml.connect(producer) == 0);
    assert(xml.start() == 0);
    const auto saved = QString::fromUtf8(xml.get("string"));
    std::ofstream output(file.toStdString());
    output << saved.toStdString();
    output.close();
    assert(output);
    return saved;
}

static void check(const QString &directory, int width, int height, int fps, int duration, const QString &color)
{
    Mlt::Profile profile("atsc_1080p_25");
    profile.set_width(width);
    profile.set_height(height);
    profile.set_frame_rate(fps, 1);
    Mlt::Producer a(profile, "avformat", (directory + "/a.mkv").toUtf8().constData());
    Mlt::Producer b(profile, "avformat", (directory + "/b.mkv").toUtf8().constData());
    assert(a.is_valid() && b.is_valid());
    Mlt::Playlist playlist(profile);
    assert(playlist.append(a, 0, 24) == 0);
    assert(playlist.append(b, 0, 24) == 0);
    assert(playlist.mix(0, duration) == 0);
    std::unique_ptr<Mlt::Producer> cut(playlist.get_clip(1));
    auto parent = cut->parent();
    parent.set("shotcut:transition", "lumaMix");
    Mlt::Transition luma(profile, "luma"), mix(profile, "mix:-2");
    luma.set("alpha_over", 1);
    luma.set("fix_background_alpha", 1);
    assert(playlist.mix_add(1, &luma) == 0 && playlist.mix_add(1, &mix) == 0);
    const auto audio = audioTransition(parent);
    assert(audio);
    const auto before = Extensions::readState(parent);
    assert(before.service == "luma");
    const auto prefix = QStringLiteral("%1/%2-%3-%4").arg(directory).arg(height).arg(fps).arg(duration)
                        + "-" + (color.isEmpty() ? QStringLiteral("legacy") : color.mid(1));
    save(playlist, profile, prefix + "-dissolve.mlt");

    Extensions::State white;
    white.service = "fade_through_white";
    if (!color.isEmpty())
        white.properties["fade_color"] = color;
    QUndoStack undo;
    undo.push(new Extensions::ChangeCommand(
        [&](const Extensions::State &state) { return Extensions::applyState(parent, profile, state); },
        before,
        white));
    assert(Extensions::readState(parent).service == white.service);
    undo.undo();
    assert(Extensions::readState(parent).properties == before.properties);
    assert(Extensions::readState(parent).service == before.service);
    undo.redo();
    assert(Extensions::readState(parent).service == white.service);
    assert(audioTransition(parent)->get_transition() == audio->get_transition());
    const auto video = Extensions::videoTransition(parent);
    assert(video->get_in() == 0 && video->get_out() == duration - 1);

    const auto saved = save(playlist, profile, prefix + "-white.mlt");
    Mlt::Producer reopened(profile, "xml-string", saved.toUtf8().constData());
    assert(reopened.is_valid());
    Mlt::Playlist loaded(reopened);
    std::unique_ptr<Mlt::Producer> restored(loaded.get_clip(1));
    assert(restored && restored->is_valid());
    auto restoredParent = restored->parent();
    assert(QString::fromUtf8(restoredParent.get("shotcut:transition")) == "lumaMix");
    assert(Extensions::readState(restoredParent).service == white.service);
    assert(Extensions::readState(restoredParent).properties.value("fade_color") == color);
    assert(audioTransition(restoredParent));
    const QColor target(color.isEmpty() ? QStringLiteral("#FFFFFF") : color);

    // Like the properties preview, reopen an XML clone and seek it out of sequence.
    const auto clone = save(restoredParent, profile, prefix + "-preview.mlt");
    Mlt::Producer preview(profile, "xml-string", clone.toUtf8().constData());
    assert(preview.is_valid());
    for (int n : {duration - 1, duration / 2, 0, duration / 2 - 1, duration - 1}) {
        preview.seek(n);
        std::unique_ptr<Mlt::Frame> frame(preview.get_frame());
        mlt_image_format format = mlt_image_rgba;
        int w = width, h = height;
        const auto pixels = frame->get_image(format, w, h);
        assert(pixels && format == mlt_image_rgba && w == width && h == height);
        if (n == 0)
            assert(pixels[0] > pixels[2] + 40);
        else if (n == duration - 1)
            assert(pixels[2] > pixels[0] + 40);
        else
            assert((pixels[0] != target.red() || pixels[1] != target.green()
                    || pixels[2] != target.blue()) && pixels[3] == 255);
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    assert(argc == 8 && mlt_factory_init(argv[1]));
    const auto directory = QString::fromUtf8(argv[2]);
    check(directory, std::stoi(argv[3]), std::stoi(argv[4]), std::stoi(argv[5]), std::stoi(argv[6]), QString::fromUtf8(argv[7]));
    Mlt::Factory::close();
    std::cout << "PASS: service undo/redo, audio service identity, XML round trip, preview seeks\n";
}
