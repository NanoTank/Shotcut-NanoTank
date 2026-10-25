// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SCROLLTEXTSHADOW_H
#define SCROLLTEXTSHADOW_H
#include <framework/mlt.h>
#include <QColor>
#include <algorithm>
#include <cmath>

namespace ScrollText {
struct Shadow {
    bool enabled = false;
    QColor color = Qt::black;
    double opacity = .75;
    double x = 3, y = 3, blur = 4;
    bool operator==(const Shadow &other) const
    {
        return enabled == other.enabled && color == other.color && opacity == other.opacity
            && x == other.x && y == other.y && blur == other.blur;
    }
    double tail() const { return enabled && opacity > 0 ? std::max(0.0, y + blur) : 0; }
};
inline Shadow readShadow(mlt_properties properties)
{
    auto number = [properties](const char *name, double fallback, double low, double high) {
        if (!mlt_properties_exists(properties, name)) return fallback;
        const double value = mlt_properties_get_double(properties, name);
        return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
    };
    Shadow s;
    s.enabled = mlt_properties_get_int(properties, "scrolltext.shadow.enabled") != 0;
    if (const auto value = mlt_properties_get(properties, "scrolltext.shadow.color")) {
        QColor color(QString::fromUtf8(value));
        if (color.isValid()) s.color = QColor(color.red(), color.green(), color.blue());
    }
    s.opacity = number("scrolltext.shadow.opacity", .75, 0, 1);
    s.x = number("scrolltext.shadow.offset_x", 3, -1000, 1000);
    s.y = number("scrolltext.shadow.offset_y", 3, -1000, 1000);
    s.blur = number("scrolltext.shadow.blur", 4, 0, 100);
    return s;
}
inline void writeShadow(mlt_properties properties, const Shadow &s)
{
    mlt_properties_set_int(properties, "scrolltext.shadow.enabled", s.enabled);
    mlt_properties_set(properties, "scrolltext.shadow.color", s.color.name(QColor::HexRgb).toUtf8().constData());
    mlt_properties_set_double(properties, "scrolltext.shadow.opacity", s.opacity);
    mlt_properties_set_double(properties, "scrolltext.shadow.offset_x", s.x);
    mlt_properties_set_double(properties, "scrolltext.shadow.offset_y", s.y);
    mlt_properties_set_double(properties, "scrolltext.shadow.blur", s.blur);
}
} // namespace ScrollText
#endif
