// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SCROLLTEXTMOTION_H
#define SCROLLTEXTMOTION_H
#include "scrolltextshadow.h"
#include <QPointF>
#include <QSizeF>
#include <vector>

namespace ScrollText {
struct Motion {
    QString direction = "up";
    bool loop = false;
    double gap = 100;
    bool horizontal() const { return direction == "left" || direction == "right"; }
    bool negative() const { return direction == "up" || direction == "left"; }
    bool operator==(const Motion &other) const
    { return direction == other.direction && loop == other.loop && gap == other.gap; }
};
inline Motion readMotion(mlt_properties properties)
{
    Motion motion;
    const auto direction = QString::fromUtf8(mlt_properties_get(properties, "scrolltext.direction"));
    if (direction == "up" || direction == "down" || direction == "left" || direction == "right")
        motion.direction = direction;
    motion.loop = mlt_properties_get_int(properties, "scrolltext.loop") != 0;
    if (mlt_properties_exists(properties, "scrolltext.gap")) {
        const double value = mlt_properties_get_double(properties, "scrolltext.gap");
        if (std::isfinite(value)) motion.gap = std::clamp(value, 0.0, 100000.0);
    }
    return motion;
}
inline void writeMotion(mlt_properties properties, const Motion &motion)
{
    mlt_properties_set(properties, "scrolltext.direction", motion.direction.toUtf8().constData());
    mlt_properties_set_int(properties, "scrolltext.loop", motion.loop);
    mlt_properties_set_double(properties, "scrolltext.gap", motion.gap);
}
inline double shadowTail(const Shadow &shadow, const Motion &motion)
{
    if (!shadow.enabled || shadow.opacity <= 0) return 0;
    const double offset = motion.horizontal() ? shadow.x : shadow.y;
    return std::max(0.0, (motion.negative() ? offset : -offset) + shadow.blur);
}
inline double passSeconds(const QSizeF &document, const QSizeF &viewport, double speed,
                          const Shadow &shadow, const Motion &motion)
{
    return ((motion.horizontal() ? document.width() + viewport.width()
                                : document.height() + viewport.height())
            + shadowTail(shadow, motion)) / speed;
}
// Absolute source time, no accumulated animation state or per-cycle reset.
// Copies start upstream of copy zero (k >= 0). Once filled, only the handful
// intersecting the viewport/shadow bounds are enumerated, even after years.
inline std::vector<QPointF> positions(const QSizeF &document, const QSizeF &viewport,
                                     double seconds, double speed, const Motion &motion,
                                     const Shadow &shadow)
{
    const bool horizontal = motion.horizontal(), negative = motion.negative();
    const double extent = horizontal ? document.width() : document.height();
    const double view = horizontal ? viewport.width() : viewport.height();
    if (!(extent > 0) || !(view > 0) || seconds < 0) return {};
    auto point = [&](double position) {
        return horizontal ? QPointF(position, (viewport.height() - document.height()) / 2)
                          : QPointF(0, position);
    };
    if (!motion.loop) {
        // Preserve the accepted upward path's exact floating-point arithmetic.
        return {point(negative ? view - speed * seconds : -extent + speed * seconds)};
    }
    const long double period = (long double)extent + motion.gap;
    const long double distance = (long double)speed * seconds;
    if (!(period > 0) || !std::isfinite(distance)) return {};
    const long double cycles = std::floor(distance / period);
    const long double phase = std::fmod(distance, period);
    const long double base = negative ? view - phase : -extent + phase;
    const double offset = shadow.enabled && shadow.opacity > 0
        ? (horizontal ? shadow.x : shadow.y) : 0;
    const double radius = shadow.enabled && shadow.opacity > 0 ? shadow.blur : 0;
    const long double minimum = -extent - std::max(0.0, offset + radius);
    const long double maximum = view + std::max(0.0, -offset + radius);
    const long double firstBound = negative ? (minimum - base) / period : (base - maximum) / period;
    const long double lastBound = negative ? (maximum - base) / period : (base - minimum) / period;
    const auto first = static_cast<long long>(std::max(std::ceil(firstBound), -cycles));
    const auto last = static_cast<long long>(std::floor(lastBound));
    std::vector<QPointF> result;
    for (auto index = first; index <= last; ++index)
        result.push_back(point(double(base + (negative ? index : -index) * period)));
    return result;
}
} // namespace ScrollText
#endif
