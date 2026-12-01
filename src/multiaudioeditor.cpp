/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "multiaudioeditor.h"

#include "models/multitrackmodel.h"
#include "multiaudio.h"
#include "settings.h"
#include "widgets/codeccombo.h"

#include <QCheckBox>
#include <QRadioButton>
#include <QListWidget>
#include <QSplitter>
#include <QSignalBlocker>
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
    Row(MultitrackModel &model, const QStringList &encoders, QWidget *parent)
        : QWidget(parent)
        , m_model(model)
    {
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 4);
        layout->setSpacing(2);
        m_title = new QLabel(this);
        m_title->setTextFormat(Qt::PlainText);
        m_title->setWordWrap(true);
        auto font = m_title->font();
        font.setBold(true);
        m_title->setFont(font);
        layout->addWidget(m_title);
        m_encode = new QRadioButton(text("Encode again"), this);
        m_streamCopy = new QRadioButton(text("Copy without encoding"), this);
        m_exclude = new QRadioButton(text("Do not export"), this);
        m_encode->setObjectName("audioOutputEncode");
        m_streamCopy->setObjectName("audioOutputCopy");
        m_exclude->setObjectName("audioOutputExclude");
        for (auto button : {m_encode, m_streamCopy, m_exclude})
            layout->addWidget(button);
        m_notice = new QLabel(text("This audio track will be omitted from the output file."), this);
        m_notice->setWordWrap(true);
        layout->addWidget(m_notice);
        m_issue = new QLabel(this);
        m_issue->setTextFormat(Qt::PlainText);
        m_issue->setWordWrap(true);
        layout->addWidget(m_issue);

        auto body = new QGroupBox(text("Track metadata"), this);
        auto form = new QFormLayout(body);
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
        m_metadataForm = form;
        layout->addWidget(body);
        m_encoding = new QGroupBox(text("Encoding"), this);
        form = new QFormLayout(m_encoding);
        form->setRowWrapPolicy(QFormLayout::WrapAllRows);
        layout->addWidget(m_encoding);
        m_codec = new CodecCombo(body);
        m_codec->setObjectName("audioOutputCodec");
        m_codec->setEncoders(encoders, false, true);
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
        m_encodingForm = form;
        m_advancedButton = new QToolButton(this);
        m_advancedButton->setObjectName("audioOutputAdvanced");
        m_advancedButton->setText(text("Advanced track settings"));
        m_advancedButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        m_advancedButton->setCheckable(true);
        m_advancedButton->setArrowType(Qt::RightArrow);
        layout->addWidget(m_advancedButton);
        auto advanced = new QWidget(this);
        layout->addWidget(advanced);
        auto advancedForm = new QFormLayout(advanced);
        advancedForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
        advanced->hide();
        connect(m_advancedButton, &QToolButton::toggled, advanced, [this, advanced](bool open) {
            m_advancedButton->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
            advanced->setVisible(open);
        });
        m_channelLayout = new QLineEdit(advanced);
        m_channelLayout->setObjectName("audioOutputLayout");
        m_channelLayout->setPlaceholderText("stereo, 5.1");
        advancedForm->addRow(text("Channel layout"), m_channelLayout);
        m_disposition = new QLineEdit(advanced);
        m_disposition->setObjectName("audioOutputDisposition");
        m_disposition->setPlaceholderText("forced+hearing_impaired+comment");
        advancedForm->addRow(text("Stream flags (FFmpeg dispositions)"), m_disposition);
        m_advancedForm = advancedForm;
        for (auto button : {m_encode, m_streamCopy, m_exclude})
            connect(button, &QRadioButton::clicked, this, [this] { editMode(); });
        connect(m_codec, &QComboBox::activated, this, [this] {
            editOutput([this](Output &output) { output.codec = m_codec->currentData().toString(); });
        });
        connect(m_bitrate, &QLineEdit::textEdited, this, [this](const QString &value) {
            editOutput([&](Output &output) { output.bitrate = value.trimmed(); });
        });
        connect(m_channels, &QSpinBox::valueChanged, this, [this](int value) {
            if (!m_loading)
                editOutput([&](Output &output) { output.channels = value; });
        });
        connect(m_channelLayout, &QLineEdit::textEdited, this, [this](const QString &value) {
            editOutput([&](Output &output) { output.layout = value.trimmed(); });
        });
        connect(m_disposition, &QLineEdit::textEdited, this, [this](const QString &value) {
            editOutput([&](Output &output) {
                output.editedDisposition |= output.disposition != value.trimmed();
                output.disposition = value.trimmed();
            });
        });
        m_sourcesGroup = new QGroupBox(text("Audio sources"), this);
        form = new QFormLayout(m_sourcesGroup);
        m_sourceInfo = new QLabel(m_sourcesGroup);
        m_sourceInfo->setTextFormat(Qt::PlainText);
        m_sourceInfo->setWordWrap(true);
        form->addRow(m_sourceInfo);
        layout->addWidget(m_sourcesGroup);
        body = m_sourcesGroup;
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
        layout->addStretch();
        connect(m_name, &QLineEdit::textEdited, this, [this](const QString &value) {
            editOutput([&](Output &output) {
                const auto name = value.trimmed();
                output.editedName |= output.name != name;
                output.name = name;
            });
        });
        connect(m_language, &QLineEdit::textEdited, this, [this](const QString &value) {
            if (value.isEmpty() || value.size() == 3)
                editOutput([&](Output &output) {
                    output.editedLanguage |= output.language != value;
                    output.language = value;
                });
        });
        connect(m_default, &QCheckBox::clicked, this, [this](bool selected) {
            auto list = outputs(m_model, m_separate, true);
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
            editOutput([checked](Output &output) { output.shutter = checked; });
        });
        connect(all, &QPushButton::clicked, this, [this] { selectTracks(0, true); });
        connect(none, &QPushButton::clicked, this, [this] { selectTracks(0, false); });
    }

    void updateRow(int index, const Output &output, const QList<Track> &tracks,
                   bool copy, bool separate, const QString &issue)
    {
        m_loading = true;
        m_copy = copy;
        m_separate = separate;
        m_index = index;
        id = output.id;
        setObjectName(QStringLiteral("audioOutputRow%1").arg(index));
        m_title->setText(label(output, index));
        const auto updateText = [](QLineEdit *field, const QString &value) {
            if (!field->hasFocus() || !field->isModified())
                field->setText(value);
        };
        updateText(m_name, output.name);
        updateText(m_language, output.language);
        updateText(m_bitrate, output.bitrate);
        updateText(m_channelLayout, output.layout);
        updateText(m_disposition, output.disposition);
        const auto currentEncoder = output.codec == "copy" ? output.savedEncoder : output.codec;
        const auto codecIndex = m_codec->findData(currentEncoder);
        m_codec->setPlaceholderText(codecIndex < 0 ? currentEncoder : QString());
        m_codec->setCurrentIndex(codecIndex);
        m_channels->setValue(output.channels);
        const bool active = output.exportEnabled;
        const bool encode = active && !copy && output.codec != "copy";
        m_encode->setEnabled(!copy);
        m_encode->setToolTip(copy ? text("Turn off global audio stream copy to encode this track.")
                                  : QString());
        m_encode->setChecked(encode);
        m_streamCopy->setChecked(active && !encode);
        m_exclude->setChecked(!active);
        m_metadataForm->setRowVisible(m_language, active);
        m_metadataForm->setRowVisible(m_default, active);
        m_notice->setVisible(!active);
        m_encoding->setVisible(encode);
        m_sourcesGroup->setVisible(active);
        m_advancedButton->setVisible(active);
        if (!active)
            m_advancedButton->setChecked(false);
        const bool lossless = output.codec.startsWith("pcm_") || output.codec == "flac"
                              || output.codec == "alac" || output.codec == "truehd";
        m_encodingForm->setRowVisible(m_bitrate, !lossless);
        m_advancedForm->setRowVisible(m_channelLayout, encode);
        m_issue->setText(issue);
        m_issue->setVisible(!issue.isEmpty());
        m_default->setChecked(output.isDefault);
        m_default->setEnabled(separate || !output.isDefault);
        m_shutter->setChecked(output.shutter);
        while (m_checks.size() > tracks.size())
            delete m_checks.takeLast();
        QStringList selected;
        for (int i = 0; i < tracks.size(); ++i) {
            if (i == m_checks.size()) {
                auto box = new QCheckBox;
                box->setObjectName(QStringLiteral("audioOutputSource%1").arg(i));
                m_checks.append(box);
                m_sources->addWidget(box);
                connect(box, &QCheckBox::clicked, this, [this, box](bool on) {
                    selectTracks(box->property("trackIdentity").value<quintptr>(), on);
                });
            }
            const auto &track = tracks[i];
            const bool checked = output.automatic ? !track.muted : output.tracks.contains(track.id);
            auto box = m_checks[i];
            box->setProperty("trackIdentity", QVariant::fromValue(track.identity));
            box->setText(track.muted ? text("%1 (muted on timeline)").arg(track.name) : track.name);
            box->setChecked(checked);
            if (checked)
                selected.append(track.name);
        }
        QStringList description;
        if (active && !encode && selected.size() == 1) {
            for (const auto &track : tracks) {
                if (!(output.automatic ? !track.muted : output.tracks.contains(track.id)))
                    continue;
                description << track.source.value("codec_name").toString()
                            << track.source.value("channel_layout").toString();
                const auto rate = track.source.value("sample_rate").toString();
                if (!rate.isEmpty())
                    description << text("%1 Hz").arg(rate);
                break;
            }
        }
        description.removeAll(QString());
        m_sourceInfo->setText(description.join(QStringLiteral(" · ")));
        m_sourceInfo->setVisible(!description.isEmpty());
        m_loading = false;
    }

    QString id;

private:
    bool valid(const Outputs &list) const
    {
        return m_model.tractor() && m_index >= 0 && m_index < list.size()
               && list[m_index].id == id;
    }

    template<typename Edit>
    void editOutput(Edit edit)
    {
        auto list = outputs(m_model, m_separate, true);
        if (!valid(list))
            return;
        edit(list[m_index]);
        setOutputs(m_model, list);
        // Making the implicit mix explicit assigns its persistent ID.
        if (id.isEmpty()) {
            const auto saved = outputs(m_model, m_separate, true);
            if (m_index < saved.size())
                id = saved[m_index].id;
        }
    }

    void editMode()
    {
        editOutput([this](Output &output) {
            output.exportEnabled = !m_exclude->isChecked();
            if (!output.exportEnabled || m_copy)
                return;
            if (m_streamCopy->isChecked() && output.codec != "copy") {
                output.savedEncoder = output.codec;
                output.codec = "copy";
            } else if (m_encode->isChecked() && output.codec == "copy") {
                output.codec = output.savedEncoder;
                output.savedEncoder.clear();
            }
        });
    }

    void selectTracks(quintptr identity, bool checked)
    {
        if (!m_model.tractor())
            return;
        const auto entries = tracks(m_model, true);
        const auto selected = std::find_if(entries.cbegin(), entries.cend(), [identity](const Track &track) {
            return track.identity == identity;
        });
        if (identity && selected == entries.cend())
            return;
        editOutput([&](Output &output) {
            if (output.automatic) {
                output.automatic = false;
                for (const auto &track : entries)
                    if (!track.muted)
                        output.tracks.insert(track.id);
            }
            if (!identity) {
                output.tracks.clear();
                if (checked)
                    for (const auto &track : entries)
                        output.tracks.insert(track.id);
            } else if (checked) {
                output.tracks.insert(selected->id);
            } else {
                output.tracks.remove(selected->id);
            }
        });
    }

    MultitrackModel &m_model;
    int m_index = -1;
    bool m_copy = false;
    bool m_separate = false;
    bool m_loading = false;
    QLabel *m_title;
    QLabel *m_notice;
    QLabel *m_issue;
    QRadioButton *m_encode;
    QRadioButton *m_streamCopy;
    QRadioButton *m_exclude;
    QFormLayout *m_metadataForm;
    QGroupBox *m_encoding;
    QGroupBox *m_sourcesGroup;
    QFormLayout *m_encodingForm;
    QFormLayout *m_advancedForm;
    QToolButton *m_advancedButton;
    CodecCombo *m_codec;
    QLineEdit *m_bitrate;
    QSpinBox *m_channels;
    QLineEdit *m_channelLayout;
    QLineEdit *m_disposition;
    QLabel *m_sourceInfo;
    QLineEdit *m_name;
    QLineEdit *m_language;
    QCheckBox *m_default;
    QCheckBox *m_shutter;
    QVBoxLayout *m_sources;
    QList<QCheckBox *> m_checks;
};

Editor::Editor(MultitrackModel &model, QWidget *parent)
    : QGroupBox(text("Audio Output Tracks"), parent)
    , m_model(model)
    , m_list(new QListWidget(this))
    , m_detail(new QScrollArea(this))
    , m_count(new QLabel(this))
    , m_remove(new QPushButton(text("Remove Audio Track"), this))
    , m_unassigned(new QLabel(this))
    , m_empty(new QLabel(this))
    , m_add(new QPushButton(text("+ Add Audio Track"), this))
{
    setObjectName("audioOutputsGroup");
    auto layout = new QVBoxLayout(this);
    auto splitter = new QSplitter(this);
    splitter->setChildrenCollapsible(false);
    layout->addWidget(splitter);
    auto master = new QWidget(splitter);
    auto masterLayout = new QVBoxLayout(master);
    masterLayout->setContentsMargins(0, 0, 0, 0);
    masterLayout->addWidget(m_count);
    masterLayout->addWidget(m_list, 1);
    masterLayout->addWidget(m_add);
    masterLayout->addWidget(m_remove);
    m_list->setObjectName("audioOutputList");
    m_list->setWordWrap(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setAccessibleName(text("Audio Output Tracks"));
    m_detail->setObjectName("audioOutputDetails");
    m_detail->setWidgetResizable(true);
    m_detail->setFrameShape(QFrame::NoFrame);
    splitter->addWidget(master);
    splitter->addWidget(m_detail);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({200, 320});
    splitter->restoreState(Settings.exportAudioSplitter());
    connect(splitter, &QSplitter::splitterMoved, this, [splitter] {
        Settings.setExportAudioSplitter(splitter->saveState());
    });
    for (auto notice : {m_unassigned, m_empty}) {
        notice->setTextFormat(Qt::PlainText);
        notice->setWordWrap(true);
        notice->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
        layout->addWidget(notice);
        notice->hide();
    }
    m_unassigned->setObjectName("unassignedAudioSources");
    connect(m_list, &QListWidget::currentRowChanged, this, [this] { showSelected(); });
    connect(&model, &MultitrackModel::aboutToClose, this, [this] {
        m_detail->takeWidget();
        qDeleteAll(m_rows);
        m_rows.clear();
        m_list->clear();
        m_selectedId.clear();
    });
    connect(m_remove, &QPushButton::clicked, this, [this] {
        const auto row = m_list->currentRow();
        const auto list = outputs(m_model, m_separate, true);
        if (!m_separate && row >= 0 && row < list.size() && row < m_rows.size()
            && list[row].id == m_rows[row]->id)
            remove(m_model, row);
    });
    connect(m_add, &QPushButton::clicked, this, [this] {
        auto list = outputs(m_model, m_separate, true);
        Output output;
        output.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        list.append(output);
        setOutputs(m_model, list);
        m_selectedId = output.id;
        updateTracks();
    });
}

void Editor::setEncoders(const QStringList &names)
{
    m_encoders = names;
    CodecCombo choices;
    choices.setEncoders(names, false, true);
    for (int i = 0; i < choices.count(); ++i) {
        m_labels.append(choices.itemData(i).toString());
        m_aliases.append(choices.itemText(i));
    }
}

void Editor::setDefaults(const QString &codec, const QString &bitrate, int channels)
{
    m_defaultCodec = codec;
    m_defaultBitrate = bitrate;
    m_defaultChannels = channels;
}

QString Editor::summary(const Output &output, bool copy, const QString &codec,
                        const QString &bitrate, int channels) const
{
    if (!output.exportEnabled)
        return text("Will not be exported");
    if (copy || output.codec == "copy")
        return text("Copy without encoding");
    const auto encoder = output.codec.isEmpty() ? codec : output.codec;
    const auto i = m_labels.indexOf(encoder);
    QStringList parts{text("Encode again"), i >= 0 ? m_aliases.value(i) : encoder};
    if (encoder.isEmpty())
        parts[1] = text("Default for format");
    const auto rate = output.bitrate.isEmpty() ? bitrate : output.bitrate;
    const bool lossless = encoder.startsWith("pcm_") || encoder == "flac"
                          || encoder == "alac" || encoder == "truehd";
    if (!rate.isEmpty() && !lossless)
        parts << rate;
    const auto count = output.channels ? output.channels : channels;
    if (!output.layout.isEmpty())
        parts << output.layout;
    else if (count)
        parts << (count == 2 ? text("Stereo") : text("%1 channels").arg(count));
    return parts.join(QStringLiteral(" · "));
}

void Editor::setIssue(const QString &id, const QString &message, bool warning)
{
    if (m_issueId == id && m_issue == message && m_warning == warning)
        return;
    m_issueId = id;
    m_issue = message;
    m_warning = warning;
    if (isVisible())
        updateTracks();
}

void Editor::selectOutput(const QString &id)
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows[i]->id == id) {
            m_list->setCurrentRow(i);
            m_list->setFocus();
            return;
        }
    }
}

void Editor::showSelected()
{
    auto next = m_rows.value(m_list->currentRow());
    if (next != m_detail->widget()) {
        if (auto previous = m_detail->takeWidget()) {
            previous->hide();
            previous->setParent(this);
        }
        if (next) {
            m_detail->setWidget(next);
            next->show();
        }
    }
    if (next)
        m_selectedId = next->id;
    m_remove->setEnabled(next && m_rows.size() > 1);
}

void Editor::updateTracks()
{
    const auto list = outputs(m_model, m_separate, true);
    const auto sources = tracks(m_model, false, true);
    auto previous = m_rows;
    const auto selected = m_rows.value(m_list->currentRow());
    const auto preferred = m_selectedId.isEmpty() && selected ? selected->id : m_selectedId;
    const auto previousIndex = m_list->currentRow();
    const QSignalBlocker block(m_list);
    m_rows.clear();
    QStringList empty;
    QSet<QString> used;
    const bool standard = isStandard(list);
    m_add->setVisible(!m_separate);
    m_remove->setVisible(!m_separate);
    int active = 0;
    int selection = -1;
    for (int i = 0; i < list.size(); ++i) {
        const auto &output = list[i];
        auto match = std::find_if(previous.begin(), previous.end(), [&](Row *row) {
            return !output.id.isEmpty() && row->id == output.id;
        });
        if (match == previous.end() && i < previous.size() && previous[i]->id.isEmpty()
            && output.id.isEmpty())
            match = previous.begin() + i;
        auto row = match == previous.end() ? new Row(m_model, m_encoders, this) : *match;
        if (match != previous.end())
            previous.erase(match);
        else
            row->hide();
        m_rows.append(row);
        const bool hasSource = hasSources(output, sources);
        const bool omitted = !output.exportEnabled;
        const auto error = !m_issue.isEmpty() && m_issueId == output.id ? m_issue : QString();
        row->updateRow(i, output, sources, m_copy, m_separate,
                       m_warning && !error.isEmpty() ? text("Warning: %1").arg(error) : error);
        const auto title = label(output, i);
        auto description = summary(output, m_copy, m_defaultCodec, m_defaultBitrate,
                                   m_defaultChannels);
        QStringList assigned;
        for (const auto &source : sources) {
            if (output.automatic ? !source.muted : output.tracks.contains(source.id))
                assigned.append(source.name);
        }
        if (!omitted && (m_copy || output.codec == "copy") && assigned.size() == 1) {
            for (const auto &source : sources) {
                if (output.automatic ? !source.muted : output.tracks.contains(source.id)) {
                    const auto codec = source.source.value("codec_name").toString();
                    if (!codec.isEmpty())
                        description += QStringLiteral(" · ") + codec;
                    break;
                }
            }
        }
        if (!omitted && !assigned.isEmpty())
            description += QStringLiteral(" · ") + summarize(assigned);
        if (!error.isEmpty())
            description += QStringLiteral("\n") + (m_warning ? text("Warning") : text("Export conflict"));
        else if (!standard && !omitted && !hasSource)
            description += QStringLiteral("\n") + text("No timeline tracks assigned");
        if (i >= m_list->count())
            m_list->addItem(new QListWidgetItem);
        auto item = m_list->item(i);
        item->setText(title + QStringLiteral("\n") + description);
        item->setToolTip(error.isEmpty() ? item->text() : item->text() + '\n' + error);
        item->setForeground(palette().brush(omitted ? QPalette::Disabled : QPalette::Active,
                                            QPalette::Text));
        if (output.id == preferred)
            selection = i;
        if (!omitted)
            ++active;
        used.unite(output.tracks);
        if (!standard && !omitted && !hasSource)
            empty.append(title);
    }
    while (m_list->count() > list.size())
        delete m_list->takeItem(m_list->count() - 1);
    if (previous.contains(static_cast<Row *>(m_detail->widget())))
        m_detail->takeWidget();
    qDeleteAll(previous);
    m_list->setCurrentRow(selection >= 0 ? selection : qBound(0, previousIndex, qMax(0, int(list.size()) - 1)));
    showSelected();
    m_count->setText(text("%1 of %2 active").arg(active).arg(list.size()));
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
