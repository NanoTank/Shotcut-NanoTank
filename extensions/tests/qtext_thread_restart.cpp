// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include <framework/mlt.h>
#include <QApplication>
#include <QCryptographicHash>
#include <QTextDocument>
#include <QThread>
#include <cstdio>
#include <thread>

namespace {
QByteArray render(mlt_producer producer, const char *stage, mlt_properties properties = nullptr)
{
    QByteArray digest;
    std::fprintf(stderr, "%s\n", stage);
    std::thread thread([&] {
        if (properties) {
            // The patched module owns its layouts in the render thread. A legacy
            // filter can expose a document owned by an earlier worker instead.
            auto document = static_cast<QTextDocument *>(
                mlt_properties_get_data(properties, "QTextDocument", nullptr));
            if (document && document->thread() != QThread::currentThread()) {
                std::fprintf(stderr, "FAIL: MLT retained a document from another render thread\n");
                return;
            }
        }
        mlt_producer_seek(producer, 0);
        mlt_frame frame = nullptr;
        if (mlt_service_get_frame(MLT_PRODUCER_SERVICE(producer), &frame, 0) || !frame)
            return;
        uint8_t *image = nullptr;
        mlt_image_format format = mlt_image_rgba;
        int width = 320;
        int height = 180;
        if (!mlt_frame_get_image(frame, &image, &format, &width, &height, 0) && image
            && format == mlt_image_rgba && width == 320 && height == 180) {
            digest = QCryptographicHash::hash(QByteArrayView(reinterpret_cast<char *>(image),
                                                             width * height * 4),
                                               QCryptographicHash::Sha256);
        }
        mlt_frame_close(frame);
    });
    thread.join();
    return digest;
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    mlt_factory_init(nullptr);
    auto profile = mlt_profile_init(nullptr);
    profile->width = 320;
    profile->height = 180;
    profile->sample_aspect_num = profile->sample_aspect_den = 1;
    profile->display_aspect_num = 16;
    profile->display_aspect_den = 9;
    auto producer = mlt_factory_producer(profile, "color", "black");
    auto filter = mlt_factory_filter(profile, "qtext", nullptr);
    if (!producer || !filter)
        return 2;
    auto baseline = render(producer, "render color without text");
    auto properties = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set(properties, "geometry", "0 0 320 32");
    mlt_properties_set_int(properties, "overflow-y", 0);
    mlt_properties_set(properties, "html",
                       "<div style=\"font-family:DejaVu Sans;color:white;font-size:16pt\">"
                       "<p>Rich Text <b>First</b> &amp; second</p>"
                       "<p>Another paragraph العربية</p><p>More glyphs ไทย 日本語</p></div>");
    mlt_producer_attach(producer, filter);
    auto first = render(producer, "render Rich Text on the first worker");
    mlt_properties_set(properties, "geometry", "0 0 320 180");
    auto restarted = render(producer, "expose additional text after worker shutdown", properties);
    auto repeated = render(producer, "render that view again on another worker", properties);
    mlt_properties_set(properties, "html",
                       "<p style=\"font-family:DejaVu Sans;color:white;font-size:26pt\">Edited</p>");
    auto edited = render(producer, "render modified text");
    mlt_producer_detach(producer, filter);
    auto removed = render(producer, "render after removing the filter");
    mlt_filter_close(filter);
    mlt_producer_close(producer);
    mlt_profile_close(profile);
    mlt_factory_close();
    if (baseline.isEmpty() || first.isEmpty() || restarted.isEmpty() || edited.isEmpty()
        || baseline == first
        || first == restarted || restarted != repeated || edited == restarted
        || removed != baseline)
        return 1;
    std::fprintf(stderr, "PASS: worker restart preserves rendered Rich Text pixels\n");
    return 0;
}
