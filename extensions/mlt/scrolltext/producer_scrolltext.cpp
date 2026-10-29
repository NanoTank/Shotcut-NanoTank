// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include <framework/mlt.h>
#include "../../scrolltext/scrolltextdocument.h"
#include <QApplication>
#include <QAbstractTextDocumentLayout>
#include <QImage>
#include <QPainter>
#include <QTextDocument>
#include <QThread>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <vector>
#include <algorithm>
#ifdef __linux__
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace {
// The same process-wide QApplication is shared with MLT's Qt module. Bootstrap
// on the initial thread, never on a render worker. Factory teardown owns only
// an application created here; an existing Shotcut application is never deleted.
bool ensureApplication()
{
    static std::mutex mutex;
    std::lock_guard<std::mutex> guard(mutex);
    if (QCoreApplication::instance())
        return qobject_cast<QGuiApplication *>(QCoreApplication::instance()) != nullptr;
#ifdef __linux__
    if (syscall(SYS_gettid) != getpid())
        return false;
#endif
    if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
        && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    static int argc = 1;
    static char name[] = "MLT ScrollText";
    static char *argv[] = {name, nullptr};
    auto *app = new QApplication(argc, argv);
    mlt_factory_register_for_clean_up(app, [](void *p) { delete static_cast<QApplication *>(p); });
    return true;
}

// Finite separable Gaussian, radius in project pixels (sigma = radius/3).
// Blur only coverage, never RGB; alpha and color are combined afterwards.
std::vector<double> kernel(double radius)
{
    if (radius <= 0) return {1};
    const int extent = int(std::ceil(radius));
    const double sigma = std::max(radius / 3.0, .01);
    std::vector<double> weights(2 * extent + 1);
    double total = 0;
    for (int i = -extent; i <= extent; ++i) {
        weights[i + extent] = std::exp(-double(i) * i / (2 * sigma * sigma));
        total += weights[i + extent];
    }
    for (auto &weight : weights) weight /= total;
    return weights;
}
QImage shadowLayer(const QImage &coverage, int width, int height, int padX, int padY,
                   double radiusX, double radiusY, const ScrollText::Shadow &shadow)
{
    const auto horizontal = kernel(radiusX), vertical = kernel(radiusY);
    const int rx = int(horizontal.size() / 2), ry = int(vertical.size() / 2);
    // Only retain horizontal blur values needed by the output window. Padding
    // captures glyphs outside the viewport before blur/offset and final clipping.
    std::vector<float> rowBlur(size_t(width) * coverage.height());
    for (int y = 0; y < coverage.height(); ++y) {
        const auto *row = coverage.constScanLine(y);
        for (int x = 0; x < width; ++x) {
            double alpha = 0;
            for (int k = -rx; k <= rx; ++k)
                alpha += row[(x + padX + k) * 4 + 3] * horizontal[k + rx];
            rowBlur[size_t(y) * width + x] = float(alpha);
        }
    }
    QImage result(width, height, QImage::Format_RGBA8888_Premultiplied);
    if (result.isNull()) return {};
    for (int y = 0; y < height; ++y) {
        auto *row = result.scanLine(y);
        for (int x = 0; x < width; ++x) {
            double coverageAlpha = 0;
            for (int k = -ry; k <= ry; ++k)
                coverageAlpha += rowBlur[size_t(y + padY + k) * width + x] * vertical[k + ry];
            const int alpha = std::clamp(qRound(coverageAlpha * shadow.opacity), 0, 255);
            row[x * 4] = (shadow.color.red() * alpha + 127) / 255;
            row[x * 4 + 1] = (shadow.color.green() * alpha + 127) / 255;
            row[x * 4 + 2] = (shadow.color.blue() * alpha + 127) / 255;
            row[x * 4 + 3] = alpha;
        }
    }
    return result;
}

// All document creation, layout, painting and deletion occur on this worker.
// Calls carry independent frame snapshots and buffers; no MLT lock is acquired
// from this thread. Finished frames may outlive their producer.
class Renderer
{
    QThread thread;
    QObject *executor = new QObject;
    std::unique_ptr<ScrollText::Document> document;
    std::unique_ptr<QImage> layoutDevice;
    QString cachedHtml;
    int cachedWidth = 0;
    bool cachedHorizontal = false;

    template<typename F> void call(F f)
    {
        if (QThread::currentThread() == &thread)
            f();
        else
            QMetaObject::invokeMethod(executor, f, Qt::BlockingQueuedConnection);
    }

    void layout(const QString &html, int projectWidth, bool horizontal = false)
    {
        if (!document || cachedHtml != html || cachedWidth != projectWidth || cachedHorizontal != horizontal) {
            document = std::make_unique<ScrollText::Document>();
            if (!layoutDevice) {
                layoutDevice = std::make_unique<QImage>(1, 1, QImage::Format_RGBA8888);
                layoutDevice->setDotsPerMeterX(qRound(96.0 / .0254));
                layoutDevice->setDotsPerMeterY(qRound(96.0 / .0254));
            }
            document->documentLayout()->setPaintDevice(layoutDevice.get());
            ScrollText::layoutDocument(*document, html, projectWidth, horizontal);
            (void) document->size();
            cachedHtml = html;
            cachedWidth = projectWidth;
            cachedHorizontal = horizontal;
        }
    }

public:
    Renderer()
    {
        executor->moveToThread(&thread);
        QObject::connect(&thread, &QThread::finished, executor, &QObject::deleteLater);
        thread.start();
    }
    ~Renderer()
    {
        call([this] {
            document.reset();
            layoutDevice.reset();
        });
        thread.quit();
        thread.wait();
    }
    double documentHeight(const QString &html, int projectWidth)
    {
        double height = 0;
        call([&] {
            layout(html, projectWidth);
            height = document->size().height();
        });
        return height;
    }
    QImage render(const QString &html, int projectWidth, int projectHeight,
                  int width, int height, double seconds, double speed, const ScrollText::Shadow &shadow,
                  const ScrollText::Motion &motion)
    {
        QImage result;
        call([&] {
            QImage image(width, height, QImage::Format_RGBA8888_Premultiplied);
            if (image.isNull())
                return;
            // Fixed project-pixel layout, independent of preview output size.
            image.setDotsPerMeterX(qRound(96.0 / .0254));
            image.setDotsPerMeterY(qRound(96.0 / .0254));
            image.fill(Qt::transparent);
            layout(html, projectWidth, motion.horizontal());
            const auto size = document->size();
            const auto copies = document->isEmpty() ? std::vector<QPointF>{}
                : ScrollText::positions(size, QSizeF(projectWidth, projectHeight), seconds, speed, motion, shadow);
            {
                QPainter painter(&image);
                painter.scale(double(width) / projectWidth, double(height) / projectHeight);
                painter.setClipRect(QRectF(0, 0, projectWidth, projectHeight));
                for (const auto &point : copies) {
                    if (point.x() < projectWidth && point.x() + size.width() > 0
                        && point.y() < projectHeight && point.y() + size.height() > 0) {
                        painter.save();
                        painter.translate(point);
                        document->drawContents(&painter, QRectF(-point.x(), -point.y(), projectWidth, projectHeight));
                        painter.restore();
                    }
                }
            }
            if (shadow.enabled && shadow.opacity > 0) {
                const double scaleX = double(width) / projectWidth;
                const double scaleY = double(height) / projectHeight;
                const double radiusX = shadow.blur * scaleX, radiusY = shadow.blur * scaleY;
                // Guard padding arithmetic before using QImage's int dimensions.
                if (radiusX > 4096 || radiusY > 4096) return;
                const int padX = int(std::ceil(radiusX)), padY = int(std::ceil(radiusY));
                const int64_t paddedWidth = int64_t(width) + 2 * padX;
                const int64_t paddedHeight = int64_t(height) + 2 * padY;
                if (paddedWidth * paddedHeight > std::numeric_limits<int>::max() / 4) return;
                QImage mask(int(paddedWidth), int(paddedHeight), QImage::Format_RGBA8888_Premultiplied);
                if (mask.isNull()) return;
                ScrollText::setupDevice(mask);
                mask.fill(Qt::transparent);
                {
                    QPainter painter(&mask);
                    painter.translate(padX, padY);
                    painter.scale(scaleX, scaleY);
                    for (const auto &point : copies) {
                        painter.save();
                        painter.translate(point.x() + shadow.x, point.y() + shadow.y);
                        document->drawContents(&painter);
                        painter.restore();
                    }
                }
                QImage behind = shadowLayer(mask, width, height, padX, padY, radiusX, radiusY, shadow);
                if (behind.isNull()) return;
                {
                    QPainter painter(&behind);
                    painter.drawImage(0, 0, image); // Original text over shadow, never recolor it.
                }
                image = behind;
            }
            result = image.convertToFormat(QImage::Format_RGBA8888);
        });
        return result;
    }
};

struct Snapshot {
    std::shared_ptr<Renderer> renderer;
    QString html;
    int width, height;
    double seconds, speed;
    ScrollText::Shadow shadow;
    ScrollText::Motion motion;
    bool supported;
};

int getImage(mlt_frame frame, uint8_t **image, mlt_image_format *format,
             int *width, int *height, int)
{
    auto *s = static_cast<Snapshot *>(mlt_properties_get_data(MLT_FRAME_PROPERTIES(frame),
                                                            "_scrolltext.snapshot", nullptr));
    if (!s || !s->supported)
        return 1;
    auto properties = MLT_FRAME_PROPERTIES(frame);
    const int rescaleWidth = mlt_properties_get_int(properties, "rescale_width");
    const int rescaleHeight = mlt_properties_get_int(properties, "rescale_height");
    if (rescaleWidth > 0) *width = rescaleWidth;
    if (rescaleHeight > 0) *height = rescaleHeight;
    if (*width <= 0) *width = s->width;
    if (*height <= 0) *height = s->height;
    if (*width <= 0 || *height <= 0
        || int64_t(*width) * *height > std::numeric_limits<int>::max() / 4)
        return 1;
    QImage rendered = s->renderer->render(s->html, s->width, s->height,
                                         *width, *height, s->seconds, s->speed, s->shadow, s->motion);
    if (rendered.isNull())
        return 1;
    const int bytes = *width * *height * 4;
    *image = static_cast<uint8_t *>(mlt_pool_alloc(bytes));
    if (!*image)
        return 1;
    for (int row = 0; row < *height; ++row)
        std::memcpy(*image + row * *width * 4, rendered.constScanLine(row), *width * 4);
    *format = mlt_image_rgba;
    mlt_frame_set_image(frame, *image, bytes, mlt_pool_release);
    return 0;
}

int getFrame(mlt_producer producer, mlt_frame *frame, int)
{
    auto properties = MLT_PRODUCER_PROPERTIES(producer);
    auto profile = mlt_service_profile(MLT_PRODUCER_SERVICE(producer));
    auto *renderer = static_cast<std::shared_ptr<Renderer> *>(
        mlt_properties_get_data(properties, "_scrolltext.renderer", nullptr));
    *frame = mlt_frame_init(MLT_PRODUCER_SERVICE(producer));
    if (!*frame)
        return 1;
    // MLT serializes get_frame at the service boundary. Property getters take
    // their own non-recursive properties lock; never wrap them in that lock.
    double speed = mlt_properties_get_double(properties, "scrolltext.speed");
    if (!std::isfinite(speed) || speed <= 0) speed = 80;
    auto *s = new Snapshot{*renderer,
        QString::fromUtf8(mlt_properties_get(properties, "scrolltext.html")),
        profile->width, profile->height,
        double(mlt_producer_frame(producer)) * profile->frame_rate_den / profile->frame_rate_num,
        speed, ScrollText::readShadow(properties), ScrollText::readMotion(properties),
        mlt_properties_get_int(properties, "scrolltext.version") == 1};
    auto fp = MLT_FRAME_PROPERTIES(*frame);
    mlt_properties_set_data(fp, "_scrolltext.snapshot", s, 0,
                           [](void *p) { delete static_cast<Snapshot *>(p); }, nullptr);
    mlt_properties_set_int(fp, "meta.media.width", profile->width);
    mlt_properties_set_int(fp, "meta.media.height", profile->height);
    mlt_properties_set_int(fp, "format", mlt_image_rgba);
    mlt_properties_set_int(fp, "progressive", 1);
    mlt_properties_set_int(fp, "test_audio", 1);
    mlt_properties_set_double(fp, "aspect_ratio", mlt_profile_sar(profile));
    mlt_frame_set_position(*frame, mlt_producer_position(producer));
    mlt_frame_push_get_image(*frame, getImage);
    mlt_producer_prepare_next(producer);
    return 0;
}

// Match Shotcut's finite four-hour generator capacity. This is available
// source range, not the selected clip duration, and allocates no frames.
mlt_position sourceCapacity(mlt_profile profile)
{
    const double frames = 4.0 * 3600 * mlt_profile_fps(profile);
    return static_cast<mlt_position>(std::min<double>(std::llround(frames),
        std::numeric_limits<mlt_position>::max() - 1));
}
void restoreSourceCapacity(mlt_properties properties, mlt_producer producer, mlt_event_data event)
{
    const char *name = mlt_event_data_to_string(event);
    if (!name || (std::strcmp(name, "length") && std::strcmp(name, "ignore_points"))) return;
    const auto capacity = sourceCapacity(mlt_service_profile(MLT_PRODUCER_SERVICE(producer)));
    // Old XML can replace the factory defaults with a short length. The
    // idempotent listener widens capacity without changing any In/Out points.
    if (mlt_properties_get_position(properties, "length") < capacity)
        mlt_properties_set_position(properties, "length", capacity);
    // The parent must accept absolute source seeks beyond its initial Out;
    // playlist cuts keep their own normal In/Out and EOF behavior.
    if (mlt_properties_get_int(properties, "ignore_points") != 1)
        mlt_properties_set_int(properties, "ignore_points", 1);
}

void closeProducer(void *p)
{
    auto producer = static_cast<mlt_producer>(p);
    producer->close = nullptr;
    mlt_producer_close(producer);
    std::free(producer);
}
} // namespace

extern "C" void *nanotank_scrolltext_create(mlt_profile profile, mlt_service_type,
                                             const char *, const void *)
{
    if (!profile || profile->width <= 0 || profile->height <= 0
        || profile->frame_rate_num <= 0 || profile->frame_rate_den <= 0 || !ensureApplication()) {
        mlt_log_error(nullptr, "ScrollText requires a QGuiApplication initialized on the main thread.\n");
        return nullptr;
    }
    auto producer = mlt_producer_new(profile);
    if (!producer) return nullptr;
    auto properties = MLT_PRODUCER_PROPERTIES(producer);
    // Shotcut recognizes this conventional generator sentinel as embedded,
    // rather than offering to relink a nonexistent media file on project open.
    mlt_properties_set(properties, "resource", "<producer>");
    mlt_properties_set(properties, "shotcut:caption", "ScrollText");
    mlt_properties_set_int(properties, "scrolltext.version", 1);
    mlt_properties_set(properties, "scrolltext.html",
        "<html><body style='color:white; font-family:Sans Serif; font-size:48px'>"
        "<h1 align='center'>NanoTank ScrollText</h1>"
        "<p align='center'>Ein nativer, transparenter Filmabspann</p>"
        "<p align='center' style='color:#ffd080'>Idee &amp; Gestaltung<br>NanoTank</p>"
        "<p align='center'>Unicode: ÄÖÜ äöü ß — Grüße!</p>"
        "<p align='center'><i>Vielen Dank fürs Zuschauen</i></p></body></html>");
    mlt_properties_set(properties, "scrolltext.direction", "up");
    mlt_properties_set_double(properties, "scrolltext.speed", 80);
    mlt_properties_set(properties, "eof", "pause");
    mlt_properties_set_int(properties, "meta.media.progressive", 1);
    mlt_properties_set_int(properties, "set.test_audio", 1);
    mlt_properties_set_int(properties, "audio_index", -1);
    mlt_properties_set_int(properties, "ignore_points", 1);
    auto *renderer = new std::shared_ptr<Renderer>(std::make_shared<Renderer>());
    mlt_properties_set_data(properties, "_scrolltext.renderer", renderer, 0,
        [](void *p) { delete static_cast<std::shared_ptr<Renderer> *>(p); }, nullptr);
    // Use the exact same project-pixel layout as painting. Include the first
    // fully transparent frame: out is inclusive, while length counts frames.
    const double textHeight = (*renderer)->documentHeight(
        QString::fromUtf8(mlt_properties_get(properties, "scrolltext.html")), profile->width);
    const double seconds = (profile->height + textHeight)
        / mlt_properties_get_double(properties, "scrolltext.speed");
    const auto out = static_cast<mlt_position>(std::ceil(seconds * mlt_profile_fps(profile)));
    mlt_properties_set_position(properties, "length", std::max(out + 1, sourceCapacity(profile)));
    mlt_properties_set_position(properties, "out", out);
    mlt_events_listen(properties, producer, "property-changed", (mlt_listener)restoreSourceCapacity);
    producer->get_frame = getFrame;
    producer->close = closeProducer;
    return producer;
}
