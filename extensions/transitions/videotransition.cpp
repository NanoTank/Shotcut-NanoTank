// Copyright (C) 2026 NanoTank.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/transitions/videotransition.h"
#include "extensions/mlt/speedzoom/warp_v2.h"
#include "extensions/mlt/speedzoom/speedzoom_blend.h"
#include <MltField.h>
#include <MltService.h>
#include <MltTractor.h>
#include <QDebug>

namespace Extensions {
bool isCustomVideoTransition(const QString &service)
{
    return service == "speedzoom_transition" || service == "fade_through_white";
}

std::unique_ptr<Mlt::Transition> videoTransition(Mlt::Producer &producer)
{
    std::unique_ptr<Mlt::Service> service(producer.producer());
    while (service && service->is_valid()) {
        if (service->type() == mlt_service_transition_type) {
            const QString name = QString::fromUtf8(service->get("mlt_service"));
            if (name == "luma" || name == "movit.luma_mix" || isCustomVideoTransition(name))
                return std::unique_ptr<Mlt::Transition>(new Mlt::Transition(*service));
        }
        service.reset(service->producer());
    }
    return {};
}
State readState(Mlt::Producer &producer)
{
    State state;
    auto video = videoTransition(producer);
    if (!video)
        return state;
    state.service = QString::fromUtf8(video->get("mlt_service"));
    for (int i = 0; i < video->count(); ++i) {
        const QString key = QString::fromUtf8(video->get_name(i));
        const char *value = video->get(i);
        if (value && !key.startsWith('_') && key != "mlt_service" && key != "mlt_type"
            && key != "in" && key != "out" && key != "a_track" && key != "b_track")
            state.properties.insert(key, QString::fromUtf8(value));
    }
    if (state.service == "speedzoom_transition") {
        mlt_properties properties = MLT_TRANSITION_PROPERTIES(video->get_transition());
        warp_snapshot snapshot = {};
        const bool migrated = warp_v2_is_legacy(properties);
        warp_v2_read_settings(properties, &snapshot);
        state.properties["warp_style"] = "ae-warp-v2";
        state.properties["speedzoom_version"] = "2";
        if (migrated) {
            state.properties["warp_migration"] = "v1-to-v2-1";
            state.properties["warp_preset"] = "custom";
        } else if (!state.properties.contains("warp_preset")) {
            state.properties["warp_preset"] = state.properties.contains("warp_a_start")
                                                  ? "custom"
                                                  : "reference";
        }
        for (int i = 0; i < WARP_PARAMETER_COUNT; ++i)
            state.properties[QStringLiteral("warp_%1").arg(warp_parameters[i].key)]
                = QString::number(snapshot.values[i], 'g', 15);
        state.properties["warp_edge"] = snapshot.mirror ? "mirror" : "clamp";
        state.properties[SPEEDZOOM_BLEND_PROPERTY] = QString::number(speedzoom_blend_read(properties));
        if (speedzoom_blend_read(properties))
            state.properties["warp_preset"] = "custom";
    }
    return state;
}
bool applyState(Mlt::Producer &producer, Mlt::Profile &profile, const State &state)
{
    if (state.service != "luma" && state.service != "movit.luma_mix"
        && !isCustomVideoTransition(state.service))
        return false;
    Mlt::Tractor tractor(producer);
    auto old = videoTransition(producer);
    if (!tractor.is_valid() || !old)
        return false;
    Mlt::Transition replacement(profile, state.service.toUtf8().constData());
    if (!replacement.is_valid())
        return false; // Leave the old graph intact.
    for (auto it = state.properties.cbegin(); it != state.properties.cend(); ++it)
        replacement.set(it.key().toUtf8().constData(), it.value().toUtf8().constData());
    const int a = old->get_a_track(), b = old->get_b_track();
    replacement.set_in_and_out(old->get_in(), old->get_out());
    std::unique_ptr<Mlt::Field> field(tractor.field());
    // Plant before disconnecting so a failed connection cannot destroy the old service.
    if (field->plant_transition(replacement, a, b))
        return false;
    field->disconnect_service(*old);
    return true;
}
ChangeCommand::ChangeCommand(Apply apply, const State &before, const State &after)
    : m_apply(std::move(apply))
    , m_before(before)
    , m_after(after)
{
    setText(QObject::tr("Change video transition"));
}
void ChangeCommand::undo()
{
    if (!m_apply(m_before))
        qWarning("Could not undo video transition change");
}
void ChangeCommand::redo()
{
    if (!m_apply(m_after)) {
        qWarning("Could not apply video transition change");
        setObsolete(true);
    }
}
} // namespace Extensions
