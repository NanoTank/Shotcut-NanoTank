// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#include "clipanchor.h"
#include "mltcontroller.h"
#include "models/multitrackmodel.h"
#include "shotcut_mlt_properties.h"
#include <MltTractor.h>

#include <MltChain.h>
#include <cmath>
#include <limits>

namespace {
constexpr auto ancestorsProperty = "shotcut:clipAnchorAncestors";
constexpr auto identityProperty = "shotcut:clipAnchorId";

std::optional<int> frameIndex(long double value)
{
    if (!std::isfinite(value) || value < 0 || value > std::numeric_limits<int>::max())
        return {};
    return static_cast<int>(value);
}
}

void ClipAnchor::visitClips(MultitrackModel &model, std::optional<int> position,
                            const std::function<bool(Mlt::ClipInfo &, int, int)> &visit,
                            const std::function<bool(Mlt::Producer &)> &matches)
{
    const auto tractor = model.tractor();
    if (!tractor)
        return;
    for (int track = 0; track < model.trackList().size(); ++track) {
        const auto row = model.trackList().at(track);
        if (row.type != VideoTrackType && row.type != PlaylistTrackType)
            continue;
        const std::unique_ptr<Mlt::Producer> producer(tractor->track(row.mlt_index));
        if (!producer || !producer->is_valid())
            continue;
        Mlt::Playlist playlist(*producer);
        const int first = position ? playlist.get_clip_index_at(*position) : 0;
        const int end = position ? qMin(first + 1, playlist.count()) : playlist.count();
        for (int index = qMax(0, first); index < end; ++index) {
            if (playlist.is_blank(index))
                continue;
            const auto cut = mlt_playlist_get_clip(playlist.get_playlist(), index);
            if (!cut)
                continue;
            Mlt::Producer parent(mlt_producer_cut_parent(cut));
            if (parent.get(kShotcutTransitionProperty) || (matches && !matches(parent)))
                continue;
            const std::unique_ptr<Mlt::ClipInfo> clip(playlist.clip_info(index));
            if (clip && (!position || (*position >= clip->start
                                       && *position - clip->start < clip->frame_count))) {
                if (visit(*clip, track, index))
                    return;
            }
        }
    }
}

QStringList ClipAnchor::identities(Mlt::Producer &producer)
{
    auto ids = QString::fromUtf8(producer.get(ancestorsProperty)).split(' ', Qt::SkipEmptyParts);
    if (auto id = identity(producer); !id.isEmpty())
        ids.prepend(id);
    return ids;
}

QString ClipAnchor::identity(Mlt::Producer &producer)
{
    return QString::fromUtf8(producer.get(identityProperty));
}

QString ClipAnchor::ensureIdentity(Mlt::Producer &producer, const QString &storedId)
{
    auto id = identity(producer);
    if (id.isEmpty()) {
        id = storedId.isEmpty() ? MLT.ensureHasUuid(producer).toString(QUuid::WithoutBraces)
                                : storedId;
        producer.set(identityProperty, qUtf8Printable(id));
    }
    return id;
}

void ClipAnchor::rekey(Mlt::Producer &producer, const QUuid &copy)
{
    producer.Mlt::Properties::clear(ancestorsProperty);
    const auto original = QUuid(identity(producer));
    if (!original.isNull())
        producer.set(identityProperty,
                     qUtf8Printable(QUuid::createUuidV5(original, copy.toRfc4122())
                                        .toString(QUuid::WithoutBraces)));
}

void ClipAnchor::splitIdentity(Mlt::Producer &left, int splitFrame)
{
    const auto original = QUuid(identity(left));
    if (!original.isNull()) {
        left.set(ancestorsProperty, qUtf8Printable(identities(left).join(' ')));
        left.set(identityProperty, qUtf8Printable(QUuid::createUuidV5(
            original, QByteArray("split:") + QByteArray::number(splitFrame))
                                                     .toString(QUuid::WithoutBraces)));
    }
}

void ClipAnchor::retainIdentity(Mlt::Producer &from, Mlt::Producer &to)
{
    if (const auto id = identity(from); !id.isEmpty())
        to.set(identityProperty, qUtf8Printable(id));
    if (const auto ancestors = from.get(ancestorsProperty))
        to.set(ancestorsProperty, ancestors);
}

ClipAnchor::Mapping::Mapping(Mlt::Producer &producer)
{
    const double fps = MLT.profile().fps();
    Mlt::Producer source(producer);
    if (producer.type() == mlt_service_chain_type) {
        Mlt::Chain chain(producer);
        source = chain.get_source();
        for (int i = 0; i < chain.link_count(); ++i) {
            std::unique_ptr<Mlt::Link> link(chain.link(i));
            if (!link || !link->is_valid() || link->get_int("disable"))
                continue;
            if (!qstrcmp(link->get("mlt_service"), "timeremap")) {
                if (m_remap || (link->property_exists("time_map")
                                && !link->property_exists("speed_map"))) {
                    m_supported = false;
                    return;
                }
                m_remap = std::move(link);
            }
        }
    }

    const double numerator = source.get_double("meta.media.frame_rate_num");
    const double denominator = source.get_double("meta.media.frame_rate_den");
    if (fps > 0 && numerator > 0 && denominator > 0)
        m_sourceRatio = numerator / denominator / fps;

    const bool variable = source.get_int("meta.media.variable_frame_rate")
                          || producer.get_int("meta.media.variable_frame_rate");
    const bool timewarp = !qstrcmp(producer.get("mlt_service"), "timewarp");
    if (variable) {
        // An unchanged VFR clip can keep its project-rate source tick. Its
        // nominal native rate cannot identify frames across retiming.
        m_sourceRatio = 1;
        m_supported = !timewarp && (!m_remap || !m_remap->property_exists("speed_map"));
    }
    if (timewarp) {
        const double speed = producer.get_double("warp_speed");
        m_supported = m_supported && std::isfinite(speed) && speed > 0;
        // Timewarp changes the decoder profile's rate before decoding.
        auto profile = producer.get_profile();
        if (profile && m_supported) {
            double num = profile->frame_rate_num, den = profile->frame_rate_den;
            if (num < 1000) {
                num *= 1000;
                den *= 1000;
            }
            if (num / speed > std::numeric_limits<int>::max())
                den = std::floor(den * speed);
            else
                num = std::floor(num / speed);
            if (num > 0 && den > 0)
                m_sourceRatio *= fps / (num / den);
            else
                m_supported = false;
        } else {
            m_sourceRatio *= speed;
        }
    }
    if (m_remap && m_remap->property_exists("speed_map")) {
        // XML loads these points as clock strings. Link profiles are assigned
        // lazily on the first rendered frame, so parse using the chain profile.
        m_in = producer.time_to_frames(m_remap->get("in"));
        m_position = m_in;
        m_length = producer.time_to_frames(m_remap->get("length"));
        // An FRC link puts the chain source on its native profile at relink.
        if (m_remap->get_int("_frc"))
            m_linkRatio = m_sourceRatio;
        m_supported = m_supported && m_linkRatio > 0;
    } else {
        m_remap.reset();
    }
}

bool ClipAnchor::Mapping::unchangedTiming() const
{
    return m_supported && !m_remap;
}

ClipAnchor::Mapping::~Mapping() = default;

std::optional<int> ClipAnchor::Mapping::sourceFrame(int output)
{
    if (!m_supported || output < 0)
        return {};
    if (!m_remap || output < m_in)
        return frameIndex(std::floor(output * m_sourceRatio + .5));
    if (output < m_position) {
        m_position = m_in;
        m_integral = m_error = 0;
    }
    // Integrate the actual MLT animation, including interpolated speed keys.
    // Compensated addition follows the pinned timeremap implementation.
    while (m_position < output) {
        const double speed = m_remap->anim_get_double("speed_map", m_position - m_in, m_length);
        if (!std::isfinite(speed) || speed < 0)
            return {};
        const double delta = speed - m_error;
        const double sum = m_integral + delta;
        m_error = (sum - m_integral) - delta;
        m_integral = sum;
        ++m_position;
    }
    const long double time = (static_cast<long double>(m_integral) + m_in - m_error);
    const auto linkedFrame = frameIndex(std::floor(time * m_linkRatio));
    if (!linkedFrame)
        return {};
    return frameIndex(std::floor(*linkedFrame * m_sourceRatio / m_linkRatio + .5));
}

std::optional<int> ClipAnchor::Mapping::outputFrame(int source, int in, int out, int preferred)
{
    if (!m_supported)
        return {};
    if (preferred >= in && preferred <= out && sourceFrame(preferred) == source)
        return preferred;
    if (m_remap) {
        for (int frame = in; frame <= out; ++frame) {
            const auto candidate = sourceFrame(frame);
            if (!candidate || *candidate > source)
                break;
            if (*candidate == source)
                return frame;
        }
        return {};
    }

    // Ordinary clips and forward constant speed are monotone, including
    // repeated source frames when playback is slower than the source.
    const int limit = out;
    while (in <= out) {
        const int middle = in + (out - in) / 2;
        const auto candidate = sourceFrame(middle);
        if (!candidate)
            return {};
        if (*candidate < source)
            in = middle + 1;
        else
            out = middle - 1;
    }
    return in <= limit && sourceFrame(in) == source ? std::optional<int>(in) : std::nullopt;
}
