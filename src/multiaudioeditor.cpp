/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "multiaudioeditor.h"

#include "models/multitrackmodel.h"
#include "multiaudio.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QComboBox>
#include <QSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QToolButton>
#include <QUuid>
#include <algorithm>

namespace MultiAudio {
namespace {
QString text(const char *source)
{
    return QCoreApplication::translate("MultiAudio", source);
}

QString summarize(const QStringList &names)
{
    QStringList shortList;
    for (const auto &name : names.mid(0, 2))
        shortList.append(name.size() > 18 ? name.left(17) + QStringLiteral("…") : name);
    const auto prefix = shortList.join(QStringLiteral(", "));
    return names.size() > 2 ? text("%1 + %2 more").arg(prefix).arg(names.size() - 2) : prefix;
}
}

class Editor::Row : public QWidget
{
public:
    Row(MultitrackModel &model, QWidget *parent)
        : QWidget(parent)
        , m_model(model)
    {
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 4);
        layout->setSpacing(2);
        header = new QToolButton(this);
        header->setObjectName("audioOutputHeader");
        header->setCheckable(true);
        header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        header->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        layout->addWidget(header);
        m_summary = new QLabel(this);
        m_summary->setIndent(14);
        m_summary->setWordWrap(true);
        m_summary->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
        layout->addWidget(m_summary);

        auto body = new QWidget(this);
        auto form = new QFormLayout(body);
        form->setContentsMargins(14, 4, 0, 4);
        form->setRowWrapPolicy(QFormLayout::WrapAllRows);
        m_name = new QLineEdit(body);
        m_name->setObjectName("audioOutputName");
        form->addRow(text("Track name"), m_name);
        m_language = new QLineEdit(body);
        m_language->setObjectName("audioOutputLanguage");
        m_language->setPlaceholderText("deu, eng, fra");
        m_language->setValidator(new QRegularExpressionValidator(QRegularExpression("[a-z]{0,3}"), m_language));
        form->addRow(text("Language (ISO 639-2)"), m_language);
        m_default = new QCheckBox(text("Default audio track"), body);
        m_default->setObjectName("audioOutputDefault");
        form->addRow(m_default);
        m_export = new QCheckBox(text("Export this audio track"), body);
        m_export->setObjectName("audioOutputEnabled");
        form->addRow(m_export);
        m_codec = new QComboBox(body);
        m_codec->setObjectName("audioOutputCodec");
        m_codec->setEditable(true);
        m_codec->addItem(text("Use export codec"), QString());
        m_codec->addItem(text("Stream copy"), "copy");
        for (const auto codec : {"aac", "ac3", "eac3", "flac", "libopus", "libmp3lame", "pcm_s24le"})
            m_codec->addItem(codec, codec);
        form->addRow(text("Codec"), m_codec);
        m_bitrate = new QLineEdit(body);
        m_bitrate->setObjectName("audioOutputBitrate");
        m_bitrate->setPlaceholderText("192k");
        form->addRow(text("Bitrate"), m_bitrate);
        m_channels = new QSpinBox(body);
        m_channels->setObjectName("audioOutputChannels");
        m_channels->setRange(0, 32);
        m_channels->setSpecialValueText(text("Use export channels"));
        form->addRow(text("Channels"), m_channels);
        m_channelLayout = new QLineEdit(body);
        m_channelLayout->setObjectName("audioOutputLayout");
        m_channelLayout->setPlaceholderText("stereo, 5.1");
        form->addRow(text("Channel layout"), m_channelLayout);
        m_disposition = new QLineEdit(body);
        m_disposition->setObjectName("audioOutputDisposition");
        m_disposition->setPlaceholderText("forced+hearing_impaired+comment");
        form->addRow(text("Stream flags (FFmpeg dispositions)"), m_disposition);
        connect(m_export, &QCheckBox::clicked, this, [this] { editEncoding(); });
        connect(m_codec, &QComboBox::activated, this, [this] { editEncoding(); });
        connect(m_codec->lineEdit(), &QLineEdit::editingFinished, this, [this] { editEncoding(); });
        connect(m_bitrate, &QLineEdit::editingFinished, this, [this] { editEncoding(); });
        connect(m_channels, &QSpinBox::editingFinished, this, [this] { editEncoding(); });
        connect(m_channelLayout, &QLineEdit::editingFinished, this, [this] { editEncoding(); });
        connect(m_disposition, &QLineEdit::editingFinished, this, [this] { editEncoding(); });
        m_shutter = new QCheckBox(text("Include camera flash shutter sounds"), body);
        form->addRow(m_shutter);
        auto selection = new QWidget(body);
        auto buttons = new QHBoxLayout(selection);
        buttons->setContentsMargins(0, 0, 0, 0);
        auto all = new QPushButton(text("Select all"), selection);
        auto none = new QPushButton(text("Select none"), selection);
        buttons->addWidget(all);
        buttons->addWidget(none);
        form->addRow(selection);
        auto sources = new QWidget(body);
        m_sources = new QVBoxLayout(sources);
        m_sources->setContentsMargins(0, 0, 0, 0);
        m_sources->setSpacing(1);
        form->addRow(sources);
        m_remove = new QPushButton(text("Remove Audio Track"), body);
        form->addRow(m_remove);
        layout->addWidget(body);
        body->hide();
        header->setArrowType(Qt::RightArrow);
        connect(header, &QToolButton::toggled, body, [=](bool open) {
            header->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
            body->setVisible(open);
        });
        connect(m_name, &QLineEdit::editingFinished, this, [this] { editText(); });
        connect(m_language, &QLineEdit::editingFinished, this, [this] { editText(); });
        connect(m_default, &QCheckBox::clicked, this, [this](bool selected) {
            auto list = outputs(m_model, m_separate);
            if (valid(list)) {
                if (selected) {
                    for (auto &output : list) {
                        output.isDefault = false;
                        output.editedDefault = true;
                    }
                }
                list[m_index].isDefault = selected;
                list[m_index].editedDefault = true;
                setOutputs(m_model, list);
            }
        });
        connect(m_shutter, &QCheckBox::clicked, this, [this](bool checked) {
            auto list = outputs(m_model, m_separate);
            if (valid(list)) {
                list[m_index].shutter = checked;
                setOutputs(m_model, list);
            }
        });
        connect(all, &QPushButton::clicked, this, [this] { selectTracks(-1, true); });
        connect(none, &QPushButton::clicked, this, [this] { selectTracks(-1, false); });
        connect(m_remove, &QPushButton::clicked, this, [this] {
            if (valid(outputs(m_model, m_separate)))
                remove(m_model, m_index);
        });
    }

    void updateRow(int index, const Output &output, const QList<Track> &tracks, bool removable,
                   bool copy, bool separate)
    {
        m_copy = copy;
        m_separate = separate;
        m_index = index;
        id = output.id;
        setObjectName(QStringLiteral("audioOutputRow%1").arg(index));
        const auto title = label(output, index);
        const auto shown = output.isDefault ? text("%1 (Default)").arg(title) : title;
        header->setText(shown);
        header->setToolTip(shown);
        if (!m_name->isModified() || !m_name->hasFocus())
            m_name->setText(output.name);
        if (!m_language->isModified() || !m_language->hasFocus())
            m_language->setText(output.language);
        m_export->setChecked(output.exportEnabled);
        const auto codecIndex = m_codec->findData(copy ? QStringLiteral("copy") : output.codec);
        if (codecIndex >= 0)
            m_codec->setCurrentIndex(codecIndex);
        else
            m_codec->setEditText(output.codec);
        m_bitrate->setText(output.bitrate);
        m_channels->setValue(output.channels);
        m_channelLayout->setText(output.layout);
        m_disposition->setText(output.disposition);
        m_codec->setEnabled(!copy && output.exportEnabled);
        const bool encode = !copy && output.codec != "copy" && output.exportEnabled;
        const bool lossless = output.codec.startsWith("pcm_") || output.codec == "flac"
                              || output.codec == "alac" || output.codec == "truehd";
        m_bitrate->setEnabled(encode && !lossless);
        m_channels->setEnabled(encode);
        m_channelLayout->setEnabled(encode);
        m_default->setChecked(output.isDefault);
        m_default->setEnabled(separate || !output.isDefault);
        m_shutter->setChecked(output.shutter);
        m_remove->setEnabled(removable);
        while (m_checks.size() > tracks.size())
            delete m_checks.takeLast();
        QStringList selected;
        for (int i = 0; i < tracks.size(); ++i) {
            if (i == m_checks.size()) {
                auto box = new QCheckBox;
                box->setObjectName(QStringLiteral("audioOutputSource%1").arg(i));
                m_checks.append(box);
                m_sources->addWidget(box);
                connect(box, &QCheckBox::clicked, this, [this, i](bool on) { selectTracks(i, on); });
            }
            const auto &track = tracks[i];
            const bool checked = output.automatic ? !track.muted : output.tracks.contains(track.id);
            auto box = m_checks[i];
            box->setText(track.muted ? text("%1 (muted)").arg(track.name) : track.name);
            box->setChecked(checked);
            if (checked)
                selected.append(track.name);
        }
        if (output.automatic)
            m_summary->setText(text("Normal timeline mix"));
        else
            m_summary->setText(selected.isEmpty() ? text("No timeline tracks assigned") : summarize(selected));
        m_summary->setToolTip(selected.join(QStringLiteral(", ")));
        if (separate && output.tracks.size() == 1) {
            for (const auto &track : tracks) {
                if (!output.tracks.contains(track.id) || track.source.isEmpty())
                    continue;
                const auto codec = track.source.value("codec_name").toString();
                const auto layout = track.source.value("channel_layout").toString();
                const auto rate = track.source.value("sample_rate").toString();
                auto description = QStringList{codec, layout, rate.isEmpty() ? rate : rate + " Hz"};
                description.removeAll(QString());
                if (!description.isEmpty())
                    m_summary->setText(m_summary->text() + QStringLiteral(" · ") + description.join(" · "));
                break;
            }
        }
    }

    QString id;
    QToolButton *header;

private:
    bool valid(const Outputs &list) const
    {
        return m_model.tractor() && m_index >= 0 && m_index < list.size()
               && (id.isEmpty() || list[m_index].id == id);
    }

    void editEncoding()
    {
        auto list = outputs(m_model, m_separate);
        if (!valid(list))
            return;
        auto &output = list[m_index];
        output.exportEnabled = m_export->isChecked();
        if (!m_copy && m_codec->isEnabled()) {
            const auto index = m_codec->findText(m_codec->currentText());
            output.codec = index < 0 ? m_codec->currentText().trimmed()
                                     : m_codec->itemData(index).toString();
            output.bitrate = m_bitrate->text().trimmed();
            output.channels = m_channels->value();
            output.layout = m_channelLayout->text().trimmed();
        }
        const auto disposition = m_disposition->text().trimmed();
        output.editedDisposition |= output.disposition != disposition;
        output.disposition = disposition;
        if (output.codec == "copy") {
            m_bitrate->setEnabled(false);
            m_channels->setEnabled(false);
            m_channelLayout->setEnabled(false);
        }
        setOutputs(m_model, list);
    }

    void editText()
    {
        auto list = outputs(m_model, m_separate);
        if (!valid(list))
            return;
        auto &output = list[m_index];
        const auto name = m_name->text().trimmed();
        output.editedName |= output.name != name;
        output.name = name;
        const auto language = m_language->text();
        if (language.isEmpty() || language.size() == 3) {
            output.editedLanguage |= output.language != language;
            output.language = language;
        }
        m_name->setModified(false);
        m_language->setText(output.language);
        setOutputs(m_model, list);
    }

    void selectTracks(int index, bool checked)
    {
        auto list = outputs(m_model, m_separate);
        if (!valid(list))
            return;
        auto &output = list[m_index];
        const auto entries = tracks(m_model, true);
        if (output.automatic) {
            output.automatic = false;
            for (const auto &track : entries)
                if (!track.muted)
                    output.tracks.insert(track.id);
        }
        if (index < 0) {
            output.tracks.clear();
            if (checked)
                for (const auto &track : entries)
                    output.tracks.insert(track.id);
        } else if (index < entries.size()) {
            if (checked)
                output.tracks.insert(entries[index].id);
            else
                output.tracks.remove(entries[index].id);
        }
        setOutputs(m_model, list);
    }

    MultitrackModel &m_model;
    int m_index = -1;
    bool m_copy = false;
    bool m_separate = false;
    QCheckBox *m_export;
    QComboBox *m_codec;
    QLineEdit *m_bitrate;
    QSpinBox *m_channels;
    QLineEdit *m_channelLayout;
    QLineEdit *m_disposition;
    QLabel *m_summary;
    QLineEdit *m_name;
    QLineEdit *m_language;
    QCheckBox *m_default;
    QCheckBox *m_shutter;
    QVBoxLayout *m_sources;
    QPushButton *m_remove;
    QList<QCheckBox *> m_checks;
};

Editor::Editor(MultitrackModel &model, QWidget *parent)
    : QGroupBox(text("Audio Output Tracks"), parent)
    , m_model(model)
    , m_rowsLayout(new QVBoxLayout)
    , m_unassigned(new QLabel(this))
    , m_empty(new QLabel(this))
    , m_add(new QPushButton(text("+ Add Audio Track"), this))
{
    setObjectName("audioOutputsGroup");
    auto layout = new QVBoxLayout(this);
    layout->addLayout(m_rowsLayout);
    layout->addWidget(m_add);
    m_unassigned->setObjectName("unassignedAudioSources");
    for (auto notice : {m_unassigned, m_empty}) {
        notice->setWordWrap(true);
        notice->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
        layout->addWidget(notice);
        notice->hide();
    }
    connect(&model, &MultitrackModel::aboutToClose, this, [this] {
        while (!m_rows.isEmpty())
            delete m_rows.takeLast();
    });
    connect(m_add, &QPushButton::clicked, this, [this] {
        auto list = outputs(m_model, m_separate);
        Output output;
        output.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        list.append(output);
        setOutputs(m_model, list);
        updateTracks();
        m_rows.last()->header->setChecked(true);
        for (auto parent = parentWidget(); parent; parent = parent->parentWidget()) {
            if (auto scroll = qobject_cast<QScrollArea *>(parent)) {
                scroll->ensureWidgetVisible(m_rows.last()->header);
                break;
            }
        }
    });
}

void Editor::updateTracks()
{
    const auto list = outputs(m_model, m_separate);
    const auto sources = tracks(m_model, m_separate);
    auto previous = m_rows;
    m_rows.clear();
    QStringList empty;
    QSet<QString> used;
    const bool standard = isStandard(list);
    m_add->setVisible(!m_separate);
    for (int i = 0; i < list.size(); ++i) {
        const auto &output = list[i];
        auto match = std::find_if(previous.begin(), previous.end(), [&](Row *row) {
            return !output.id.isEmpty() && row->id == output.id;
        });
        if (match == previous.end() && i < previous.size() && previous[i]->id.isEmpty())
            match = previous.begin() + i;
        auto row = match == previous.end() ? new Row(m_model, this) : *match;
        if (match != previous.end())
            previous.erase(match);
        else
            row->header->setChecked(i == 0);
        m_rows.append(row);
        if (m_rowsLayout->indexOf(row) != i)
            m_rowsLayout->insertWidget(i, row);
        row->updateRow(i, output, sources, list.size() > 1 && !m_separate, m_copy, m_separate);
        used.unite(output.tracks);
        if (!standard && !hasSources(output, sources))
            empty.append(label(output, i));
    }
    qDeleteAll(previous);
    QStringList unassigned;
    if (!standard)
        for (const auto &track : sources)
            if (!used.contains(track.id))
                unassigned.append(track.name);
    m_empty->setText(text("Assign a timeline track to %1.").arg(empty.join(QStringLiteral(", "))));
    m_empty->setVisible(!empty.isEmpty());
    m_unassigned->setText(text("Not assigned for export: %1").arg(summarize(unassigned)));
    m_unassigned->setToolTip(unassigned.join(QStringLiteral(", ")));
    m_unassigned->setVisible(!unassigned.isEmpty());
}
}
