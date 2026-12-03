// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#ifndef CLIPANCHOR_H
#define CLIPANCHOR_H

#include <QStringList>
#include <functional>
#include <QUuid>
#include <memory>
#include <optional>

namespace Mlt {
class Producer;
class Link;
class ClipInfo;
}

class MultitrackModel;

namespace ClipAnchor {
void visitClips(MultitrackModel &model, std::optional<int> position,
                const std::function<bool(Mlt::ClipInfo &, int, int)> &visit,
                const std::function<bool(Mlt::Producer &)> &matches = {});
QStringList identities(Mlt::Producer &producer);
QString identity(Mlt::Producer &producer);
QString ensureIdentity(Mlt::Producer &producer, const QString &storedId = {});
void rekey(Mlt::Producer &producer, const QUuid &copy);
void splitIdentity(Mlt::Producer &left, int splitFrame);
void retainIdentity(Mlt::Producer &from, Mlt::Producer &to);

class Mapping
{
public:
    explicit Mapping(Mlt::Producer &producer);
    ~Mapping();

    bool unchangedTiming() const;
    std::optional<int> sourceFrame(int output);
    std::optional<int> outputFrame(int source, int in, int out, int preferred = -1);

private:
    std::unique_ptr<Mlt::Link> m_remap;
    double m_sourceRatio = 1;
    double m_linkRatio = 1;
    bool m_supported = true;
    int m_in = 0;
    int m_length = 0;
    int m_position = 0;
    double m_integral = 0;
    double m_error = 0;
};
}

#endif
