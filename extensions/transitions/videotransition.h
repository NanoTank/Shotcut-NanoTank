// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SHOTCUT_SPEEDZOOMTRANSITION_H
#define SHOTCUT_SPEEDZOOMTRANSITION_H
#include <MltProducer.h>
#include <MltProfile.h>
#include <MltTransition.h>
#include <functional>
#include <memory>
#include <QMap>
#include <QString>
#include <QUndoCommand>

namespace Extensions {
struct State
{
    QString service;
    QMap<QString, QString> properties;
};
bool isCustomVideoTransition(const QString &service);
std::unique_ptr<Mlt::Transition> videoTransition(Mlt::Producer &producer);
State readState(Mlt::Producer &producer);
// Caller must quiesce all consumers of this tractor before replacing services.
bool applyState(Mlt::Producer &producer, Mlt::Profile &profile, const State &state);
class ChangeCommand : public QUndoCommand
{
public:
    using Apply = std::function<bool(const State &)>;
    ChangeCommand(Apply apply, const State &before, const State &after);
    void undo() override;
    void redo() override;

private:
    Apply m_apply;
    State m_before, m_after;
};
} // namespace Extensions
#endif
