/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "multiaudio.h"

#include "mainwindow.h"
#include "mltcontroller.h"
#include "models/multitrackmodel.h"
#include "shotcut_mlt_properties.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDomDocument>
#include <QFormLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSignalBlocker>
#include <algorithm>
#include <memory>
#include <QUndoStack>
#include <QUuid>

namespace MultiAudio {
namespace {
constexpr auto importPreview = "shotcut:multiAudioImportPreview";

QString tr(const char *text)
{
    return QCoreApplication::translate("MultiAudio", text);
}

class EditCommand : public QUndoCommand
{
public:
    EditCommand(MultitrackModel &model, QByteArray value, const QString &preview)
        : QUndoCommand(tr("Edit audio output tracks"))
        , m_model(model)
        , m_before(model.tractor()->get(configuration))
        , m_after(std::move(value))
        , m_beforePreview(model.tractor()->get(importPreview))
        , m_afterPreview(preview.isEmpty() ? m_beforePreview : preview.toUtf8())
    {}

    void redo() override { apply(m_after, m_afterPreview); }
    void undo() override { apply(m_before, m_beforePreview); }

private:
    void apply(const QByteArray &value, const QByteArray &preview)
    {
        if (m_model.tractor()) {
            m_model.tractor()->set(configuration, value.isEmpty() ? nullptr : value.constData());
            m_model.tractor()->set(importPreview, preview.isEmpty() ? nullptr : preview.constData());
            emit m_model.modified();
        }
    }

    MultitrackModel &m_model;
    QByteArray m_before;
    QByteArray m_after;
    QByteArray m_beforePreview;
    QByteArray m_afterPreview;
};

}

void setOutputs(MultitrackModel &model, const Outputs &outputs, const QString &preview)
{
    QJsonArray array;
    for (const auto &output : outputs) {
        QJsonArray ids;
        auto sorted = output.tracks.values();
        sorted.sort();
        for (const auto &id : sorted)
            ids.append(id);
        array.append(QJsonObject{{"name", output.name},
                                 {"language", output.language},
                                 {"automatic", output.automatic},
                                 {"default", output.isDefault},
                                 {"tracks", ids},
                                 {"shutter", output.shutter},
                                 {"id", output.id}});
    }
    const auto value = isStandard(outputs) ? QByteArray()
                                           : QJsonDocument(array).toJson(QJsonDocument::Compact);
    if (!preview.isEmpty() || value != QByteArray(model.tractor()->get(configuration)))
        MAIN.undoStack()->push(new EditCommand(model, value, preview));
}

namespace {
QString property(const QDomElement &element, const QString &name)
{
    for (auto child = element.firstChildElement("property"); !child.isNull();
         child = child.nextSiblingElement("property")) {
        if (child.attribute("name") == name)
            return child.text();
    }
    return {};
}
}

Outputs outputs(MultitrackModel &model)
{
    Outputs result;
    if (model.tractor()) {
        const auto json = QJsonDocument::fromJson(QByteArray(model.tractor()->get(configuration))).array();
        for (const auto &item : json) {
            const auto object = item.toObject();
            Output output;
            output.name = object.value("name").toString();
            output.language = object.value("language").toString();
            output.automatic = object.value("automatic").toBool();
            output.isDefault = object.value("default").toBool();
            output.shutter = object.value("shutter").toBool(true);
            output.id = object.value("id").toString();
            for (const auto &id : object.value("tracks").toArray())
                output.tracks.insert(id.toString());
            result.append(output);
        }
    }
    if (result.isEmpty()) {
        Output standard;
        standard.automatic = standard.isDefault = true;
        result.append(standard);
    }
    return result;
}

QList<Track> tracks(MultitrackModel &model, bool assignIds)
{
    QList<Track> result;
    if (!model.tractor())
        return result;
    QSet<QString> seen;
    for (const auto &entry : model.trackList()) {
        const std::unique_ptr<Mlt::Producer> track(model.tractor()->track(entry.mlt_index));
        if (!track)
            continue;
        auto id = QString::fromUtf8(track->get(trackId));
        if (assignIds && (id.isEmpty() || seen.contains(id))) {
            id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            track->set(trackId, id.toUtf8().constData());
        }
        seen.insert(id);
        result.append({id, QString::fromUtf8(track->get(kTrackNameProperty)),
                       bool(track->get_int("hide") & 2)});
    }
    return result;
}

QString label(const Output &output, int index)
{
    const auto number = tr("Track %1").arg(index + 1);
    return output.name.isEmpty() ? number : QStringLiteral("%1 – %2").arg(number, output.name);
}

bool isStandard(const Outputs &list)
{
    return list.size() == 1 && list.front().automatic && list.front().isDefault
           && list.front().shutter && list.front().name.isEmpty() && list.front().language.isEmpty();
}

bool hasSources(const Output &output, const QList<Track> &list)
{
    return std::any_of(list.begin(), list.end(), [&](const Track &track) {
        return !track.muted && (output.automatic || output.tracks.contains(track.id));
    });
}

void edit(MultitrackModel &model, QWidget *parent, int index, bool append)
{
    if (!model.tractor())
        return;
    auto list = outputs(model);
    if (append) {
        index = list.size();
        list.append(Output{});
    }
    if (index < 0 || index >= list.size())
        return;
    auto &output = list[index];

    QDialog dialog(parent);
    dialog.setWindowTitle(label(output, index));
    auto form = new QFormLayout(&dialog);
    auto name = new QLineEdit(output.name);
    form->addRow(tr("Track name"), name);
    auto language = new QLineEdit(output.language);
    language->setPlaceholderText("deu, eng, fra");
    language->setValidator(new QRegularExpressionValidator(QRegularExpression("[a-z]{3}"), language));
    form->addRow(tr("Language (ISO 639-2)"), language);
    auto isDefault = new QCheckBox(tr("Default audio track"));
    isDefault->setChecked(output.isDefault);
    isDefault->setEnabled(!output.isDefault);
    form->addRow(isDefault);
    auto shutter = new QCheckBox(tr("Include camera flash shutter sounds"));
    shutter->setChecked(output.shutter);
    form->addRow(shutter);
    auto automatic = new QCheckBox(tr("Follow the normal timeline mix"));
    automatic->setChecked(output.automatic);
    form->addRow(automatic);
    auto buttons = new QWidget;
    auto buttonsLayout = new QHBoxLayout(buttons);
    buttonsLayout->setContentsMargins(0, 0, 0, 0);
    auto all = new QPushButton(tr("Select all"));
    auto none = new QPushButton(tr("Select none"));
    buttonsLayout->addWidget(all);
    buttonsLayout->addWidget(none);
    form->addRow(buttons);

    auto scroller = new QScrollArea;
    scroller->setWidgetResizable(true);
    auto contents = new QWidget;
    auto trackLayout = new QVBoxLayout(contents);
    const auto entries = tracks(model);
    QList<QCheckBox *> selectors;
    for (const auto &track : entries) {
        auto selector = new QCheckBox(track.muted ? tr("%1 (muted)").arg(track.name) : track.name);
        selector->setChecked(output.automatic ? !track.muted : output.tracks.contains(track.id));
        selectors.append(selector);
        trackLayout->addWidget(selector);
    }
    trackLayout->addStretch();
    scroller->setWidget(contents);
    form->addRow(scroller);
    QObject::connect(automatic, &QCheckBox::toggled, &dialog, [=](bool checked) {
        for (int i = 0; i < selectors.size(); ++i) {
            if (checked)
                selectors[i]->setChecked(!entries[i].muted);
        }
    });
    QObject::connect(all, &QPushButton::clicked, &dialog, [=] {
        automatic->setChecked(false);
        for (auto selector : selectors)
            selector->setChecked(true);
    });
    QObject::connect(none, &QPushButton::clicked, &dialog, [=] {
        automatic->setChecked(false);
        for (auto selector : selectors)
            selector->setChecked(false);
    });
    for (auto selector : selectors)
        QObject::connect(selector, &QCheckBox::clicked, &dialog, [=] { automatic->setChecked(false); });

    auto box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(box);
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(language, &QLineEdit::textChanged, box, [=] {
        box->button(QDialogButtonBox::Ok)->setEnabled(language->text().isEmpty()
                                                     || language->hasAcceptableInput());
    });
    if (dialog.exec() != QDialog::Accepted)
        return;

    output.name = name->text().trimmed();
    output.language = language->text();
    output.automatic = automatic->isChecked();
    output.shutter = shutter->isChecked();
    if (isDefault->isChecked()) {
        for (auto &entry : list)
            entry.isDefault = false;
        output.isDefault = true;
    }
    output.tracks.clear();
    if (!output.automatic) {
        const auto identified = tracks(model, true);
        for (int i = 0; i < selectors.size() && i < identified.size(); ++i) {
            if (selectors[i]->isChecked())
                output.tracks.insert(identified[i].id);
        }
    }
    setOutputs(model, list);
}

void remove(MultitrackModel &model, int index)
{
    auto list = outputs(model);
    if (list.size() <= 1 || index < 0 || index >= list.size())
        return;
    const bool wasDefault = list.takeAt(index).isDefault;
    if (wasDefault)
        list.front().isDefault = true;
    setOutputs(model, list);
}

void forgetTrack(MultitrackModel &model, const QString &id)
{
    auto tractor = model.tractor();
    if (!tractor || id.isEmpty() || !tractor->get(configuration))
        return;
    auto list = QJsonDocument::fromJson(tractor->get(configuration)).array();
    bool changed = false;
    for (int i = 0; i < list.size(); ++i) {
        auto output = list[i].toObject();
        auto ids = output.value("tracks").toArray();
        for (int j = ids.size() - 1; j >= 0; --j) {
            if (ids[j].toString() == id) {
                ids.removeAt(j);
                changed = true;
            }
        }
        output["tracks"] = ids;
        list[i] = output;
    }
    if (changed)
        tractor->set(configuration, QJsonDocument(list).toJson(QJsonDocument::Compact).constData());
}

void setupPreview(MultitrackModel &model, QComboBox *combo, QWidget *panel, QLabel *status)
{
    struct Preview {
        struct MutedTrack {
            Mlt::Producer producer;
            Mlt::Filter filter;
        };
        QList<MutedTrack> muted;
        QList<Mlt::Filter> shutters;
        mlt_tractor timeline = nullptr;
        QString preferred;
        QString selectedId;

        void clear()
        {
            for (auto &track : muted)
                track.producer.detach(track.filter);
            for (auto &filter : shutters)
                filter.clear("_shotcut:previewShutterMuted");
            muted.clear();
            shutters.clear();
        }

        ~Preview() { clear(); }
    };
    auto preview = std::make_shared<Preview>();
    const auto apply = [&model, combo, status, preview] {
        const int index = combo->currentIndex() - 1;
        const auto list = outputs(model);
        const auto output = index >= 0 && index < list.size() ? &list[index] : nullptr;
        preview->selectedId = output ? output->id : QString();

        const bool silent = output && !hasSources(*output, tracks(model));
        status->setText(silent ? tr("All timeline tracks in this mix are muted or missing. "
                                    "Choose the normal mix to hear other unmuted tracks.")
                               : QString());
        status->setVisible(silent);
        QList<Mlt::Producer> excluded;
        QList<Mlt::Filter> shutters;
        if (auto tractor = model.tractor(); tractor && output) {
            if (!output->automatic) {
                for (const auto &entry : model.trackList()) {
                    const std::unique_ptr<Mlt::Producer> track(tractor->track(entry.mlt_index));
                    if (track && !output->tracks.contains(QString::fromUtf8(track->get(trackId))))
                        excluded.append(*track);
                }
            }
            if (!output->shutter) {
                for (int i = 0; i < tractor->filter_count(); ++i) {
                    const std::unique_ptr<Mlt::Filter> filter(tractor->filter(i));
                    if (filter && QString::fromUtf8(filter->get("mlt_service")) == "nanotank_camera_flash")
                        shutters.append(*filter);
                }
            }
        }

        const bool sameTracks = excluded.size() == preview->muted.size()
            && std::equal(excluded.begin(), excluded.end(), preview->muted.begin(),
                          [](Mlt::Producer &producer, Preview::MutedTrack &muted) {
                              return producer.get_producer() == muted.producer.get_producer();
                          });
        const bool sameShutters = shutters.size() == preview->shutters.size()
            && std::equal(shutters.begin(), shutters.end(), preview->shutters.begin(),
                          [](Mlt::Filter &a, Mlt::Filter &b) { return a.get_filter() == b.get_filter(); });
        if (sameTracks && sameShutters)
            return;

        preview->clear();
        for (auto &track : excluded) {
            Mlt::Filter filter(MLT.profile(), "volume");
            if (!filter.is_valid())
                continue;
            filter.set("level", "-1000dB");
            filter.set("_loader", 1); // Excluded from MLT project and export XML.
            int meter = track.filter_count();
            for (int i = 0; i < track.filter_count(); ++i) {
                const std::unique_ptr<Mlt::Filter> current(track.filter(i));
                if (current && !qstrcmp(current->get(kShotcutFilterProperty), "audioLevel")) {
                    meter = i;
                    break;
                }
            }
            track.attach(filter);
            if (meter < track.filter_count() - 1)
                track.move_filter(track.filter_count() - 1, meter);
            preview->muted.append({track, filter});
        }
        for (auto &filter : shutters)
            filter.set("_shotcut:previewShutterMuted", 1);
        preview->shutters = shutters;
        if (model.tractor() && MLT.producer()
            && model.tractor()->get_producer() == MLT.producer()->get_producer())
            MLT.refreshTimelineAudio();
    };
    const auto update = [&model, combo, panel, status, preview, apply] {
        auto tractor = model.tractor();
        const auto current = tractor ? tractor->get_tractor() : nullptr;
        const auto list = outputs(model);
        const bool visible = tractor && !isStandard(list);
        const auto preferred = tractor ? QString::fromUtf8(tractor->get(importPreview)) : QString();
        const bool changed = preview->timeline != current || preview->preferred != preferred;
        int selection = !changed && visible ? qBound(0, combo->currentIndex(), int(list.size())) : 0;
        const auto id = changed ? preferred : preview->selectedId;
        if (visible && !id.isEmpty()) {
            selection = 0;
            for (int i = 0; i < list.size(); ++i) {
                if (list[i].id == id) {
                    selection = i + 1;
                    break;
                }
            }
        }
        preview->timeline = current;
        preview->preferred = preferred;
        preview->selectedId = selection > 0 ? list[selection - 1].id : QString();
        {
            const QSignalBlocker blocker(combo);
            combo->clear();
            combo->addItem(tr("All tracks (normal mix)"));
            for (int i = 0; i < list.size(); ++i)
                combo->addItem(label(list[i], i));
            panel->setVisible(visible);
            combo->setCurrentIndex(selection);
        }
        if (selection || !preview->muted.isEmpty() || !preview->shutters.isEmpty() || !status->isHidden())
            apply();
    };
    combo->setToolTip(tr("Audio preview"));
    combo->setAccessibleName(tr("Audio preview"));
    panel->hide();
    status->hide();
    QObject::connect(combo, &QComboBox::activated, combo, apply);
    QObject::connect(&model, &MultitrackModel::aboutToClose, combo, [preview] {
        preview->clear();
        preview->timeline = nullptr;
    });
    QObject::connect(&model, &MultitrackModel::modified, combo, update, Qt::QueuedConnection);
    QObject::connect(&model, &MultitrackModel::modelReset, combo, update, Qt::QueuedConnection);
}

void route(QDomDocument &document, const Output &output)
{
    const auto root = document.documentElement();
    QDomElement timeline;
    QHash<QString, QString> ids;
    for (auto node = root.firstChildElement(); !node.isNull(); node = node.nextSiblingElement()) {
        const auto id = property(node, trackId);
        if (!id.isEmpty())
            ids.insert(node.attribute("id"), id);
        if (node.tagName() == "tractor")
            timeline = node;
    }
    if (!output.automatic) {
        for (auto track = timeline.firstChildElement("track"); !track.isNull();
             track = track.nextSiblingElement("track")) {
            const auto id = ids.value(track.attribute("producer"));
            if (!output.tracks.contains(id)) {
                const auto hide = track.attribute("hide");
                track.setAttribute("hide", hide == "video" || hide == "both" ? "both" : "audio");
            }
        }
    }
    if (!output.shutter) {
        for (auto filter = timeline.firstChildElement("filter"); !filter.isNull();
             filter = filter.nextSiblingElement("filter")) {
            if (property(filter, "mlt_service") == "nanotank_camera_flash") {
                for (auto child = filter.firstChildElement("property"); !child.isNull();
                     child = child.nextSiblingElement("property")) {
                    if (child.attribute("name") == "shutter") {
                        filter.removeChild(child);
                        break;
                    }
                }
                auto shutter = document.createElement("property");
                shutter.setAttribute("name", "shutter");
                shutter.appendChild(document.createTextNode("0"));
                filter.appendChild(shutter);
            }
        }
    }
}
}
