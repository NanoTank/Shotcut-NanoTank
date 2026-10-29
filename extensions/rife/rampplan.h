// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef RIFE_RAMPPLAN_H
#define RIFE_RAMPPLAN_H
#include <MltProperties.h>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <QString>

namespace Extensions {
// Only plans keyframes and duration. MLT remains the video/audio time renderer.
struct RampPlan
{
    int frames;
    QString map;
    double coveredFrames;
};
inline RampPlan planRamp(int sourceFrames, int factor, int brake, int accelerate)
{
    if (sourceFrames < 2 || (factor != 2 && factor != 4 && factor != 8 && factor != 16) || brake < 2
        || accelerate < 2 || brake > 100000 || accelerate > 100000)
        throw std::runtime_error("Ungültige Rampenparameter.");
    const double slow = 1.0 / factor;
    auto mapping = [=](int plateau) {
        return QStringLiteral("0c=1;%1=%2;%3c=%2;%4=1")
            .arg(brake - 1)
            .arg(slow, 0, 'g', 17)
            .arg(brake + plateau)
            .arg(brake + plateau + accelerate - 1);
    };
    // Use the actual MLT easing evaluator, including both phase endpoints.
    Mlt::Properties curve;
    curve.set("speed_map", mapping(0).toUtf8().constData());
    double rampConsumption = 0;
    for (int p = 0; p < brake + accelerate; ++p)
        rampConsumption += curve.anim_get_double("speed_map", p, brake + accelerate);
    if (rampConsumption > sourceFrames + 1e-9)
        throw std::runtime_error("Brems- und Beschleunigungsphase verbrauchen mehr als den "
                                 "Quellbereich. Bitte kürzere Phasen wählen.");
    const double plateau = std::ceil(std::max(0.0, (sourceFrames - rampConsumption) / slow - 1e-8));
    if (plateau > std::numeric_limits<int>::max() - brake - accelerate)
        throw std::runtime_error("Die berechnete Cliplänge ist zu groß.");
    return {brake + accelerate + int(plateau),
            mapping(int(plateau)),
            rampConsumption + plateau * slow};
}
} // namespace Extensions
#endif
