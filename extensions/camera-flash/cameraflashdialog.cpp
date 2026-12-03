// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#include "cameraflashdialog.h"
#include "docks/timelinedock.h"
#include "extensions/timeline/clipanchor.h"
#include "util.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "player.h"
#include "qmltypes/qmlfilter.h"
#include "shotcut_mlt_properties.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDataStream>
#include <QMimeData>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFileInfo>
#include <QFileDialog>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalBlocker>
#include <QListWidget>
#include <QLineEdit>
#include <QtMath>
#include <algorithm>
#include <QMessageBox>
#include <QMenu>
#include <QPushButton>
#include <QSpinBox>
#include <QUndoCommand>
#include <QUuid>
#include <array>
#include <memory>
#include <optional>

namespace {

constexpr auto service = "nanotank_camera_flash";
// MLT resolves this filter property relative to the project when opening XML.
constexpr auto shutterPathProperty = "av.filename";
constexpr auto shutterPathKey = "shutter_path";
constexpr auto clipboardSoundType = "application/x-shotcut-camera-flash-sound";
constexpr auto clipboardType = "application/x-shotcut-camera-flash";
constexpr auto clipFlashesProperty = "shotcut:clipCameraFlashes";
constexpr auto derivedProperty = "shotcut:cameraFlashDerived";
constexpr auto idProperty = "shotcut:cameraFlashId";

QString tr(const char *text)
{
    return QCoreApplication::translate("CameraFlash", text);
}

constexpr std::array keys{"white", "duration", "intensity", "symmetric", "bloom", "bloom_amount",
                          "shutter", "gain", "offset"};
using Parameters = std::array<int, keys.size()>;

constexpr Parameters natural{0, 3, 80, 0, 1, 25, 0, -3, 0};
constexpr Parameters transition{1, 5, 100, 1, 0, 25, 0, -3, 0};
constexpr Parameters cinematic{0, 7, 100, 0, 1, 50, 0, -3, 0};

struct Flash
{
    QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    int peak = 0;
    Parameters parameters = natural;
    QString shutterPath;
    QString clipId;
    int source = -1;
    int output = -1;
    bool active = true;
    QString clipName;

    QString displayId() const { return clipId.isEmpty() ? id : clipId + '/' + id; }

    bool operator==(const Flash &other) const
    {
        return id == other.id && peak == other.peak && parameters == other.parameters
               && shutterPath == other.shutterPath && clipId == other.clipId && source == other.source && output == other.output;
    }
};

Parameters readParameters(Mlt::Filter &filter)
{
    Parameters result;
    for (size_t i = 0; i < keys.size(); ++i)
        result[i] = filter.get_int(keys[i]);
    return result;
}

void writeParameters(Mlt::Filter &filter, const Parameters &parameters)
{
    for (size_t i = 0; i < keys.size(); ++i)
        filter.set(keys[i], parameters[i]);
}

QJsonObject storedFlashes(Mlt::Producer &producer)
{
    const auto data = producer.get(clipFlashesProperty);
    return data ? QJsonDocument::fromJson(data).object() : QJsonObject{};
}

void storeFlashes(Mlt::Producer &producer, const QJsonObject &flashes)
{
    if (flashes.isEmpty())
        producer.Mlt::Properties::clear(clipFlashesProperty);
    else
        producer.set(clipFlashesProperty, QJsonDocument(flashes).toJson(QJsonDocument::Compact).constData());
}

QString clipName(Mlt::Producer &producer)
{
    const QString caption = QString::fromUtf8(producer.get(kShotcutCaptionProperty));
    if (!caption.isEmpty())
        return caption;
    const auto resource = Util::GetFilenameFromProducer(&producer, false);
    return resource.isEmpty() ? tr("Video clip") : QFileInfo(resource).fileName();
}

QList<Flash> flashes(MultitrackModel &model)
{
    QList<Flash> result;
    const auto tractor = model.tractor();
    if (!tractor)
        return result;
    for (int i = 0; i < tractor->filter_count(); ++i) {
        const std::unique_ptr<Mlt::Filter> filter(tractor->filter(i));
        if (filter && !qstrcmp(filter->get("mlt_service"), service)
            && !filter->get_int(derivedProperty)) {
            const auto id = QString::fromUtf8(filter->get(idProperty));
            if (!id.isEmpty()) {
                Flash flash;
                flash.id = id;
                flash.peak = filter->get_int("peak");
                flash.parameters = readParameters(*filter);
                flash.shutterPath = QString::fromUtf8(filter->get(shutterPathProperty));
                if (flash.shutterPath.isEmpty())
                    flash.parameters[6] = 0;
                result.append(flash);
            }
        }
    }
    QHash<QString, int> resolvedIds;
    ClipAnchor::visitClips(model, std::nullopt, [&](Mlt::ClipInfo &clip, int, int) {
        const auto stored = storedFlashes(*clip.producer);
        if (stored.isEmpty())
            return false;
        ClipAnchor::Mapping map(*clip.producer);
        const auto identity = ClipAnchor::identity(*clip.producer);
        if (identity.isEmpty())
            return false;
        for (auto it = stored.begin(); it != stored.end(); ++it) {
            const auto payload = it.value().toObject();
            const auto values = payload.value("parameters").toArray();
            if (values.size() != int(keys.size()))
                continue;
            Flash flash;
            flash.id = it.key();
            flash.clipId = identity;
            flash.clipName = clipName(*clip.producer);
            flash.source = payload.value("source").toInt(-1);
            flash.output = payload.value("output").toInt(-1);
            for (size_t i = 0; i < keys.size(); ++i)
                flash.parameters[i] = values.at(i).toInt();
            flash.shutterPath = payload.value(shutterPathKey).toString();
            if (flash.shutterPath.isEmpty())
                flash.parameters[6] = 0;
            const auto mapped = map.outputFrame(flash.source, clip.frame_in, clip.frame_out, flash.output);
            flash.active = mapped.has_value();
            flash.peak = clip.start;
            if (mapped) {
                flash.peak += *mapped - clip.frame_in;
            } else if (const auto first = map.sourceFrame(clip.frame_in); first && flash.source > *first) {
                flash.peak += clip.frame_count - 1;
            }
            const auto key = flash.displayId();
            if (const auto previous = resolvedIds.constFind(key); previous != resolvedIds.cend()) {
                result[*previous].active = false;
                continue;
            }
            resolvedIds.insert(key, result.size());
            result.append(flash);
        }
        return false;
    }, [](Mlt::Producer &producer) {
        return producer.get(clipFlashesProperty) != nullptr;
    });
    std::stable_sort(result.begin(), result.end(), [](const Flash &a, const Flash &b) {
        return a.peak < b.peak;
    });
    return result;
}

struct ClipChoice
{
    QString id;
    QString label;
    int source;
    int output;
    mlt_producer producer = nullptr;
};

QList<ClipChoice> choices(TimelineDock &timeline, int peak)
{
    QList<ClipChoice> result;
    const auto selected = timeline.selection();
    ClipAnchor::visitClips(*timeline.model(), peak, [&](Mlt::ClipInfo &clip, int track, int index) {
        if (clip.producer->get_int("set.test_image")
            || (clip.producer->property_exists("video_index") && clip.producer->get_int("video_index") < 0))
            return false;
        ClipAnchor::Mapping mapping(*clip.producer);
        const int output = clip.frame_in + peak - clip.start;
        if (const auto source = mapping.sourceFrame(output)) {
            auto id = ClipAnchor::identity(*clip.producer);
            if (id.isEmpty())
                id = MLT.ensureHasUuid(*clip.producer).toString(QUuid::WithoutBraces);
            const ClipChoice choice{id, timeline.model()->getTrackName(track) + " · "
                                           + clipName(*clip.producer), *source, output, clip.producer->get_producer()};
            if (selected.contains(QPoint(index, track)))
                result.prepend(choice);
            else
                result.append(choice);
        }
        return false;
    });
    // Some imported MLT projects reuse one parent across independent cuts.
    // Parent metadata cannot distinguish those occurrences.
    QHash<mlt_producer, int> counts;
    for (const auto &choice : std::as_const(result))
        counts.insert(choice.producer, 0);
    if (!counts.isEmpty()) {
        ClipAnchor::visitClips(*timeline.model(), std::nullopt, [&](Mlt::ClipInfo &clip, int, int) {
            const auto match = counts.find(clip.producer->get_producer());
            if (match != counts.end())
                ++*match;
            return false;
        });
        result.removeIf([&](const ClipChoice &choice) { return counts.value(choice.producer) != 1; });
    }
    return result;
}

void configureFilter(Mlt::Filter &filter, const Flash &value)
{
    filter.set(idProperty, qUtf8Printable(value.displayId()));
    filter.set(kShotcutHiddenProperty, 1);
    filter.set(kShotcutHiddenPositionProperty, kShotcutHiddenPositionPost);
    filter.set(derivedProperty, !value.clipId.isEmpty());
    filter.set("peak", value.peak);
    writeParameters(filter, value.parameters);
    filter.set(shutterPathProperty, qUtf8Printable(value.shutterPath));
}

void attachFilter(Mlt::Tractor &tractor, const Flash &value, int index = -1)
{
    Mlt::Filter filter(MLT.profile(), service);
    if (!filter.is_valid())
        return;
    configureFilter(filter, value);
    if (!tractor.attach(filter) && index >= 0)
        tractor.move_filter(tractor.filter_count() - 1, index);
}

class FlashCommand : public QUndoCommand
{
public:
    FlashCommand(MultitrackModel &model, std::optional<Flash> before, std::optional<Flash> after,
                 const QString &text)
        : QUndoCommand(text)
        , m_model(model)
        , m_before(std::move(before))
        , m_after(std::move(after))
    {}

    void undo() override { apply(m_after, m_before); }
    void redo() override { apply(m_before, m_after); }

private:
    void changeClip(const Flash &flash, bool add)
    {
        ClipAnchor::visitClips(m_model, std::nullopt, [&](Mlt::ClipInfo &clip, int, int) {
            auto id = ClipAnchor::identity(*clip.producer);
            if (id.isEmpty())
                id = MLT.uuid(*clip.producer).toString(QUuid::WithoutBraces);
            if (id != flash.clipId)
                return false;
            auto stored = storedFlashes(*clip.producer);
            if (add) {
                ClipAnchor::ensureIdentity(*clip.producer);
                QJsonArray parameters;
                for (int parameter : flash.parameters)
                    parameters.append(parameter);
                stored.insert(flash.id, QJsonObject{{"source", flash.source},
                                                    {"output", flash.output},
                                                    {"parameters", parameters},
                                                    {shutterPathKey, flash.shutterPath}});
            } else {
                stored.remove(flash.id);
            }
            storeFlashes(*clip.producer, stored);
            return true;
        });
    }

    void apply(const std::optional<Flash> &previous, const std::optional<Flash> &value)
    {
        auto tractor = m_model.tractor();
        if (!tractor)
            return;
        if (previous && !previous->clipId.isEmpty())
            changeClip(*previous, false);
        if (value && !value->clipId.isEmpty())
            changeClip(*value, true);

        const QString id = previous ? previous->id : value->id;
        std::unique_ptr<Mlt::Filter> filter;
        int index = 0;
        for (; index < tractor->filter_count(); ++index) {
            filter.reset(tractor->filter(index));
            if (filter && id == QString::fromUtf8(filter->get(idProperty)))
                break;
            filter.reset();
        }
        if (!value || !value->clipId.isEmpty()) {
            if (filter) {
                m_index = index;
                tractor->detach(*filter);
            }
        } else if (filter) {
            tractor->lock();
            configureFilter(*filter, *value);
            tractor->unlock();
        } else {
            attachFilter(*tractor, *value, m_index);
        }
        emit m_model.modified();
        MLT.refreshConsumer();
    }

    MultitrackModel &m_model;
    std::optional<Flash> m_before;
    std::optional<Flash> m_after;
    int m_index = -1;
};

void preview(TimelineDock &timeline, const Flash &flash)
{
    const int preRoll = qCeil(MLT.profile().fps() * .35);
    timeline.setPosition(qMax(0, flash.peak - preRoll));
    MAIN.player()->play();
}

bool edit(TimelineDock &timeline, std::optional<Flash> before, Flash value,
          const QString &title, bool preferBinding = false)
{
    const int last = timeline.model()->tractor()->get_length() - 1;
    if (last < 0)
        return false;
    QDialog dialog(&timeline);
    dialog.setWindowTitle(title);
    auto form = new QFormLayout(&dialog);
    auto peak = new QSpinBox(&dialog);
    peak->setObjectName("cameraFlashPeak");
    peak->setRange(0, last);
    peak->setValue(value.peak);
    form->addRow(tr("Peak frame"), peak);

    auto binding = new QComboBox(&dialog);
    binding->setObjectName("cameraFlashBinding");
    binding->addItems({tr("Anchor to Clip"), tr("Absolute Timeline Position")});
    form->addRow(tr("Position Binding"), binding);
    auto clipBox = new QComboBox(&dialog);
    clipBox->setObjectName("cameraFlashAnchorClip");
    form->addRow(tr("Anchor Clip"), clipBox);
    QList<ClipChoice> candidates;
    auto refreshChoices = [&] {
        QString preferred = clipBox->currentData().toString();
        if (preferred.isEmpty())
            preferred = value.clipId;
        const QSignalBlocker guard(clipBox);
        candidates = choices(timeline, peak->value());
        if (!value.clipId.isEmpty() && peak->value() == value.peak) {
            const auto existing = std::find_if(candidates.begin(), candidates.end(), [&](const auto &clip) {
                return clip.id == value.clipId;
            });
            if (existing == candidates.end())
                candidates.prepend({value.clipId, value.clipName, value.source, value.output});
        }
        clipBox->clear();
        for (const auto &clip : candidates)
            clipBox->addItem(clip.label, clip.id);
        const int row = clipBox->findData(preferred);
        if (row >= 0)
            clipBox->setCurrentIndex(row);
        clipBox->setEnabled(binding->currentIndex() == 0 && !candidates.isEmpty());
    };
    binding->setCurrentIndex(0);
    refreshChoices();
    if (value.clipId.isEmpty() && (!preferBinding || candidates.isEmpty()))
        binding->setCurrentIndex(1);
    refreshChoices();
    QObject::connect(peak, &QSpinBox::valueChanged, &dialog, refreshChoices);
    QObject::connect(binding, &QComboBox::currentIndexChanged, &dialog, refreshChoices);

    Mlt::Filter draft(MLT.profile(), service);
    if (!draft.is_valid()) {
        QMessageBox::warning(&timeline, title, tr("The Camera Flash service is unavailable."));
        return false;
    }
    QmlFilter presets(draft, nullptr);
    auto presetBox = new QComboBox(&dialog);
    presetBox->setObjectName("cameraFlashPreset");
    auto presetButtons = new QHBoxLayout;
    auto save = new QPushButton(tr("Save…"), &dialog);
    auto remove = new QPushButton(tr("Delete Preset"), &dialog);
    save->setObjectName("cameraFlashSavePreset");
    remove->setObjectName("cameraFlashDeletePreset");
    presetButtons->addWidget(presetBox, 1);
    presetButtons->addWidget(save);
    presetButtons->addWidget(remove);
    form->addRow(tr("Preset"), presetButtons);

    auto mode = new QComboBox(&dialog);
    mode->addItems({tr("Realistic Overexposure"), tr("White Flash")});
    form->addRow(tr("Flash mode"), mode);
    auto spin = [&](const QString &label, int min, int max, const QString &suffix, const char *name) {
        auto widget = new QSpinBox(&dialog);
        widget->setObjectName(name);
        widget->setRange(min, max);
        widget->setSuffix(suffix);
        form->addRow(label, widget);
        return widget;
    };
    auto duration = spin(tr("Duration"), 3, 7, tr(" frames"), "cameraFlashDuration");
    auto intensity = spin(tr("Intensity"), 0, 100, QStringLiteral(" %"), "cameraFlashIntensity");
    auto curve = new QComboBox(&dialog);
    curve->addItems({tr("Asymmetric"), tr("Symmetric")});
    form->addRow(tr("Flash curve"), curve);
    auto bloom = new QCheckBox(&dialog);
    form->addRow(tr("Bloom"), bloom);
    auto amount = spin(tr("Bloom intensity"), 0, 100, QStringLiteral(" %"), "cameraFlashBloom");
    auto shutter = new QCheckBox(&dialog);
    form->addRow(tr("Camera shutter"), shutter);
    auto soundRow = new QHBoxLayout;
    auto soundPath = new QLineEdit(&dialog);
    soundPath->setObjectName("cameraFlashSoundPath");
    soundPath->setPlaceholderText(tr("No sound selected"));
    soundPath->setReadOnly(true);
    auto browse = new QPushButton(tr("Browse…"), &dialog);
    browse->setObjectName("cameraFlashBrowseSound");
    soundRow->addWidget(soundPath, 1);
    soundRow->addWidget(browse);
    form->addRow(tr("Shutter sound"), soundRow);
    QObject::connect(browse, &QPushButton::clicked, &dialog, [&] {
        const auto path = QFileDialog::getOpenFileName(&dialog, tr("Choose Shutter Sound"),
                                                       soundPath->text(), tr("PCM WAV files (*.wav)"));
        if (!path.isEmpty()) {
            soundPath->setText(path);
            shutter->setChecked(true);
        }
    });
    auto gain = spin(tr("Shutter volume"), -30, 6, QStringLiteral(" dB"), "cameraFlashGain");
    auto offset = spin(tr("Shutter offset"), -5, 5, tr(" frames"), "cameraFlashOffset");
    auto syncEnabled = [&] {
        bloom->setEnabled(mode->currentIndex() == 0);
        amount->setEnabled(bloom->isEnabled() && bloom->isChecked());
        shutter->setEnabled(!soundPath->text().isEmpty());
        gain->setEnabled(shutter->isEnabled() && shutter->isChecked());
        offset->setEnabled(gain->isEnabled());
    };
    auto set = [&](const Parameters &p, const QString &path = QString()) {
        soundPath->setText(path);
        mode->setCurrentIndex(qBound(0, p[0], 1));
        duration->setValue(p[1]);
        intensity->setValue(p[2]);
        curve->setCurrentIndex(qBound(0, p[3], 1));
        bloom->setChecked(p[4]);
        amount->setValue(p[5]);
        shutter->setChecked(p[6] && !path.isEmpty());
        gain->setValue(p[7]);
        offset->setValue(p[8]);
        syncEnabled();
    };
    auto get = [&]() -> Parameters {
        return {mode->currentIndex(), duration->value(), intensity->value(), curve->currentIndex(),
                bloom->isChecked(), amount->value(), shutter->isChecked(), gain->value(),
                offset->value()};
    };
    auto fillPresets = [&] {
        presets.loadPresets();
        presetBox->clear();
        presetBox->addItems({tr("Choose a preset"), tr("Natural"), tr("Transition"), tr("Cinematic")});
        for (const auto &name : presets.presets())
            if (!name.isEmpty())
                presetBox->addItem(name);
        remove->setEnabled(false);
    };
    fillPresets();
    set(value.parameters, value.shutterPath);
    QObject::connect(mode, &QComboBox::currentIndexChanged, &dialog, syncEnabled);
    QObject::connect(bloom, &QCheckBox::toggled, &dialog, syncEnabled);
    QObject::connect(shutter, &QCheckBox::toggled, &dialog, syncEnabled);
    QObject::connect(soundPath, &QLineEdit::textChanged, &dialog, syncEnabled);
    constexpr int firstCustom = 4;
    QObject::connect(presetBox, &QComboBox::activated, &dialog, [&](int index) {
        remove->setEnabled(index >= firstCustom);
        switch (index) {
        case 0: break;
        case 1: set(natural); break;
        case 2: set(transition); break;
        case 3: set(cinematic); break;
        default:
            writeParameters(draft, natural);
            draft.set(shutterPathProperty, "");
            presets.preset(presetBox->itemText(index));
            set(readParameters(draft), QString::fromUtf8(draft.get(shutterPathProperty)));
        }
    });
    QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
        bool ok;
        const QString existing = presetBox->currentIndex() >= firstCustom
                                     ? presetBox->currentText()
                                     : QString();
        const QString name = QInputDialog::getText(&dialog, tr("Save Preset"), tr("Name"),
                                                   QLineEdit::Normal, existing, &ok).trimmed();
        if (!ok || name.isEmpty())
            return;
        if (presets.presets().contains(name)
            && QMessageBox::question(&dialog, tr("Save Preset"), tr("Overwrite this preset?"))
                   != QMessageBox::Yes)
            return;
        QStringList names;
        for (const auto key : keys)
            names.append(QString::fromLatin1(key));
        writeParameters(draft, get());
        names.append(QString::fromLatin1(shutterPathProperty));
        draft.set(shutterPathProperty, qUtf8Printable(soundPath->text()));
        if (presets.savePreset(names, name) < 0) {
            QMessageBox::warning(&dialog, title, tr("The preset could not be saved."));
            return;
        }
        fillPresets();
        for (int index = firstCustom; index < presetBox->count(); ++index) {
            if (presetBox->itemText(index) == name) {
                presetBox->setCurrentIndex(index);
                remove->setEnabled(true);
                break;
            }
        }
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
        if (QMessageBox::question(&dialog, title, tr("Delete this preset?")) == QMessageBox::Yes) {
            presets.deletePreset(presetBox->currentText());
            fillPresets();
        }
    });

    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    auto play = buttons->addButton(tr("Apply and Preview"), QDialogButtonBox::ActionRole);
    form->addRow(buttons);
    auto finish = [&](int code) {
        if (binding->currentIndex() == 0 && clipBox->currentIndex() < 0) {
            QMessageBox::information(&dialog, title, tr("Select a frame with an eligible video clip or use an absolute position."));
            return;
        }
        dialog.done(code);
    };
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] { finish(QDialog::Accepted); });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(play, &QPushButton::clicked, &dialog, [&] { finish(2); });
    const int result = dialog.exec();
    if (result == QDialog::Rejected)
        return false;
    if (binding->currentIndex() == 0) {
        const int index = clipBox->currentIndex();
        if (index < 0 || index >= candidates.size())
            return false;
        const auto &clip = candidates.at(index);
        if (clip.id != value.clipId || value.peak != peak->value()) {
            value.source = clip.source;
            value.output = clip.output;
            value.active = true;
        }
        value.clipId = clip.id;
    } else {
        value.clipId.clear();
        value.source = -1;
        value.output = -1;
        value.active = true;
    }
    value.peak = peak->value();
    value.parameters = get();
    value.shutterPath = soundPath->text();
    if (!before || !(value == *before))
        MAIN.undoStack()->push(new FlashCommand(*timeline.model(), before, value, title));
    if (result == 2 && value.active)
        preview(timeline, value);
    return true;
}
void copyFlash(const Flash &flash)
{
    QByteArray bytes;
    QDataStream stream(&bytes, QIODevice::WriteOnly);
    for (auto parameter : flash.parameters)
        stream << qint32(parameter);
    stream << qint32(!flash.clipId.isEmpty());
    auto mime = new QMimeData;
    mime->setData(clipboardType, bytes);
    mime->setData(clipboardSoundType, flash.shutterPath.toUtf8());
    QApplication::clipboard()->setMimeData(mime);
}

bool duplicateFlash(TimelineDock &timeline, const Flash &flash, int peak)
{
    Flash copy;
    copy.peak = peak;
    copy.parameters = flash.parameters;
    copy.shutterPath = flash.shutterPath;
    return edit(timeline, std::nullopt, copy, tr("Duplicate Camera Flash"), !flash.clipId.isEmpty());
}

void deleteFlash(TimelineDock &timeline, const Flash &flash)
{
    MAIN.undoStack()->push(new FlashCommand(*timeline.model(), flash, std::nullopt,
                                            tr("Delete Camera Flash")));
}

} // namespace

void CameraFlash::insert(TimelineDock &timeline)
{
    if (timeline.model()->tractor() && !timeline.model()->trackList().empty()) {
        Flash value;
        value.peak = timeline.position();
        edit(timeline, std::nullopt, value, tr("Insert Camera Flash"), true);
    }
}

void CameraFlash::manage(TimelineDock &timeline)
{
    if (!timeline.model()->tractor() || timeline.model()->trackList().empty())
        return;
    QDialog dialog(&timeline);
    dialog.setWindowTitle(tr("Camera Flashes"));
    auto layout = new QVBoxLayout(&dialog);
    auto list = new QListWidget(&dialog);
    layout->addWidget(list);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    auto configure = buttons->addButton(tr("Edit…"), QDialogButtonBox::ActionRole);
    auto duplicate = buttons->addButton(tr("Duplicate…"), QDialogButtonBox::ActionRole);
    auto copy = buttons->addButton(tr("Copy"), QDialogButtonBox::ActionRole);
    auto paste = buttons->addButton(tr("Paste…"), QDialogButtonBox::ActionRole);
    copy->setObjectName("cameraFlashCopy");
    paste->setObjectName("cameraFlashPaste");
    configure->setObjectName("cameraFlashEdit");
    duplicate->setObjectName("cameraFlashDuplicate");
    copy->setShortcut(QKeySequence::Copy);
    paste->setShortcut(QKeySequence::Paste);
    auto play = buttons->addButton(tr("Preview"), QDialogButtonBox::ActionRole);
    auto remove = buttons->addButton(tr("Delete"), QDialogButtonBox::ActionRole);
    remove->setObjectName("cameraFlashDelete");
    layout->addWidget(buttons);
    QList<Flash> entries;
    auto clipboard = QApplication::clipboard();
    auto syncButtons = [&] {
        const auto mime = clipboard->mimeData();
        paste->setEnabled(mime && mime->hasFormat(clipboardType));
        for (auto button : {configure, duplicate, copy, play, remove})
            button->setEnabled(list->currentRow() >= 0);
        play->setEnabled(list->currentRow() >= 0 && list->currentRow() < entries.size()
                         && entries.at(list->currentRow()).active);
    };
    auto reload = [&](int row) {
        entries = flashes(*timeline.model());
        list->clear();
        for (const auto &flash : entries)
            list->addItem(tr("Frame %1 — %2").arg(flash.peak).arg(flash.parameters[0]
                                 ? tr("White Flash") : tr("Realistic Overexposure")));
        if (!entries.isEmpty())
            list->setCurrentRow(qBound(0, row, int(entries.size()) - 1));
        syncButtons();
    };
    QObject::connect(list, &QListWidget::currentRowChanged, &dialog, syncButtons);
    QObject::connect(clipboard, &QClipboard::dataChanged, &dialog, syncButtons);
    QObject::connect(copy, &QPushButton::clicked, &dialog, [&] {
        copyFlash(entries.at(list->currentRow()));
    });
    QObject::connect(paste, &QPushButton::clicked, &dialog, [&] {
        const auto mime = clipboard->mimeData();
        if (!mime)
            return;
        const auto bytes = mime->data(clipboardType);
        const auto legacySize = qsizetype(sizeof(qint32) * keys.size());
        if (bytes.size() != legacySize && bytes.size() != legacySize + qsizetype(sizeof(qint32)))
            return;
        QDataStream stream(bytes);
        Flash value;
        value.peak = timeline.position();
        for (auto &parameter : value.parameters) {
            qint32 stored;
            stream >> stored;
            parameter = stored;
        }
        qint32 preferBinding = 0;
        if (!stream.atEnd())
            stream >> preferBinding;
        value.shutterPath = QString::fromUtf8(mime->data(clipboardSoundType));
        if (edit(timeline, std::nullopt, value, tr("Paste Camera Flash"), preferBinding != 0))
            reload(list->currentRow());
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(configure, &QPushButton::clicked, &dialog, [&] {
        const int row = list->currentRow();
        const auto selected = entries.at(row);
        if (edit(timeline, selected, selected, tr("Edit Camera Flash")))
            reload(row);
    });
    QObject::connect(duplicate, &QPushButton::clicked, &dialog, [&] {
        const int row = list->currentRow();
        if (duplicateFlash(timeline, entries.at(row), timeline.position()))
            reload(row);
    });
    QObject::connect(play, &QPushButton::clicked, &dialog, [&] {
        const auto flash = entries.at(list->currentRow());
        dialog.accept();
        preview(timeline, flash);
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
        const int row = list->currentRow();
        deleteFlash(timeline, entries.at(row));
        reload(row);
    });
    reload(0);
    dialog.exec();
}

QVariantList CameraFlash::timelineItems(TimelineDock &timeline)
{
    QVariantList items;
    const auto tractor = timeline.model()->tractor();
    if (!tractor)
        return items;
    for (const auto &flash : flashes(*timeline.model())) {
        const auto &p = flash.parameters;
        const int duration = qBound(3, p[1], 7);
        const int before = p[3] ? duration / 2 : 1;
        const auto mode = p[0] ? tr("White Flash") : tr("Realistic Overexposure");
        auto tooltip = tr("Frame %1 — %2\n%3 frames · %4% · Shutter %5")
                                 .arg(flash.peak).arg(mode).arg(duration).arg(p[2])
                                 .arg(p[6] ? tr("on") : tr("off"));
        tooltip += '\n' + (flash.clipId.isEmpty() ? tr("Absolute Timeline Position")
                                                   : tr("Anchored to %1 · Source frame %2")
                                                         .arg(flash.clipName).arg(flash.source));
        if (!flash.active)
            tooltip += '\n' + tr("Inactive · Source frame unavailable");
        items.append(QVariantMap{{"id", flash.displayId()}, {"bound", !flash.clipId.isEmpty()},
                                 {"inactive", !flash.active}, {"peak", flash.peak},
                                 {"start", qMax(0, flash.peak - before)},
                                 {"end", qMin(tractor->get_length(), flash.peak - before + duration)},
                                 {"tooltip", tooltip}});
    }
    return items;
}

QString CameraFlash::timelineAction(TimelineDock &timeline, const QString &id, const QString &action,
                                 int frame)
{
    const auto tractor = timeline.model()->tractor();
    if (!tractor || tractor->get_length() <= 0)
        return {};
    const auto entries = flashes(*timeline.model());
    const auto it = std::find_if(entries.begin(), entries.end(),
                                 [&id](const Flash &flash) { return flash.displayId() == id; });
    if (it == entries.end())
        return {};

    const auto flash = *it;
    if (action == "move") {
        Flash moved = flash;
        moved.peak = qBound(0, frame, tractor->get_length() - 1);
        if (moved.peak != flash.peak && !flash.clipId.isEmpty()) {
            const auto eligible = choices(timeline, moved.peak);
            if (eligible.isEmpty()) {
                emit timeline.showStatusMessage(tr("The flash stayed anchored. The destination has no eligible video clip."));
                return {};
            }
            const auto same = std::find_if(eligible.begin(), eligible.end(), [&](const auto &clip) {
                return clip.id == flash.clipId;
            });
            const auto &chosen = same == eligible.end() ? eligible.first() : *same;
            moved.clipId = chosen.id;
            moved.source = chosen.source;
            moved.output = chosen.output;
            moved.active = true;
        }
        if (moved.peak != flash.peak)
            MAIN.undoStack()->push(new FlashCommand(*timeline.model(), flash, moved,
                                                    tr("Move Camera Flash")));
        timeline.setPosition(moved.peak);
        return moved.displayId();
    } else if (action == "select") {
        timeline.setPosition(qBound(0, flash.peak, tractor->get_length() - 1));
    } else if (action == "edit") {
        edit(timeline, flash, flash, tr("Edit Camera Flash"));
    } else if (action == "menu") {
        QMenu menu(&timeline);
        menu.addAction(tr("Edit…"), &menu, [&] {
            edit(timeline, flash, flash, tr("Edit Camera Flash"));
        });
        menu.addAction(tr("Copy"), &menu, [&] { copyFlash(flash); });
        menu.addAction(tr("Duplicate…"), &menu, [&] {
            duplicateFlash(timeline, flash, flash.peak);
        });
        menu.addAction(tr("Delete"), &menu, [&] { deleteFlash(timeline, flash); });
        menu.exec(QCursor::pos());
    }
    return flash.displayId();
}

void CameraFlash::splitAnchors(Mlt::Producer &right, Mlt::Producer &left, int splitFrame)
{
    const auto stored = storedFlashes(right);
    if (stored.isEmpty())
        return;
    ClipAnchor::Mapping mapping(right);
    const auto boundary = mapping.sourceFrame(splitFrame);
    QJsonObject leftFlashes, rightFlashes;
    for (auto it = stored.begin(); it != stored.end(); ++it) {
        const auto payload = it.value().toObject();
        const int source = payload.value("source").toInt(-1);
        const int preferred = payload.value("output").toInt(-1);
        const bool inLeft = preferred >= 0 && mapping.sourceFrame(preferred) == source
                                ? preferred < splitFrame
                                : boundary && source < *boundary;
        if (inLeft)
            leftFlashes.insert(it.key(), it.value());
        else
            rightFlashes.insert(it.key(), it.value());
    }
    storeFlashes(left, leftFlashes);
    storeFlashes(right, rightFlashes);
}

void CameraFlash::retainAnchors(Mlt::Producer &from, Mlt::Producer &to)
{
    storeFlashes(to, storedFlashes(from));
}

void CameraFlash::synchronize(MultitrackModel &model)
{
    const auto tractor = model.tractor();
    if (!tractor)
        return;

    QHash<QString, Flash> pending;
    for (const auto &flash : flashes(model)) {
        if (!flash.clipId.isEmpty() && flash.active)
            pending.insert(flash.displayId(), flash);
    }

    bool changed = false;
    for (int i = tractor->filter_count() - 1; i >= 0; --i) {
        const std::unique_ptr<Mlt::Filter> filter(tractor->filter(i));
        if (!filter || !filter->get_int(derivedProperty))
            continue;
        const auto id = QString::fromUtf8(filter->get(idProperty));
        const auto match = pending.find(id);
        if (match == pending.end()) {
            tractor->detach(*filter);
            changed = true;
        } else {
            if (filter->get_int("peak") != match->peak || readParameters(*filter) != match->parameters) {
                tractor->lock();
                configureFilter(*filter, *match);
                tractor->unlock();
                changed = true;
            }
            pending.erase(match);
        }
    }
    auto ids = pending.keys();
    ids.sort();
    for (const auto &id : ids) {
        attachFilter(*tractor, pending[id]);
        changed = true;
    }
    if (changed)
        MLT.refreshConsumer();
}
