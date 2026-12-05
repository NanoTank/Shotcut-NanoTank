/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "multiaudioeditor.h"

#include "models/multitrackmodel.h"
#include "widgets/codeccombo.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMouseEvent>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpressionValidator>
#include <QScreen>
#include <QScrollArea>
#include <QSpinBox>
#include <QUuid>
#include <algorithm>

namespace MultiAudio {
namespace {
QString text(const char *source)
{
    return QCoreApplication::translate("MultiAudio", source);
}

bool assigned(const Output &output, const Track &track)
{
    return output.automatic ? !track.muted : output.tracks.contains(track.id);
}

QJsonObject copySource(const Output &output, const QList<Track> &sources)
{
    const Track *selected = nullptr;
    for (const auto &source : sources) {
        if (assigned(output, source)) {
            if (selected)
                return {};
            selected = &source;
        }
    }
    return selected ? selected->source : QJsonObject();
}

QString globalValue(const QString &value)
{
    return text("Global (%1)").arg(value);
}

QString channelsLabel(int channels)
{
    if (channels == 1)
        return text("Mono");
    if (channels == 2)
        return text("Stereo");
    return channels > 0 ? text("%1 channels").arg(channels) : text("Channels unknown");
}

QString sourceBitrate(const QJsonObject &source)
{
    const auto rate = source.value("bit_rate").toVariant().toLongLong();
    return rate > 0 ? text("%1 kbit/s").arg(QLocale().toString(rate / 1000.0, 'g', 4))
                    : text("Bitrate unknown");
}

QString rateLabel(const Output &output, const EncodingDefaults &defaults, const QString &codec)
{
    static const QRegularExpression pcm(R"(^pcm_[suf](8|16|24|32|64)(?:le|be)?$)");
    const auto bits = pcm.match(codec).captured(1).toInt();
    const auto channels = output.channels ? output.channels : defaults.channels;
    if (bits && channels > 0 && defaults.sampleRate > 0)
        return text("%1 kbit/s").arg(QLocale().toString(double(bits) * channels * defaults.sampleRate / 1000.0,
                                                      'g', 6));
    if (codec.startsWith("pcm_") || codec == "flac" || codec == "alac" || codec == "truehd")
        return text("Lossless");
    if (!output.bitrate.isEmpty())
        return output.bitrate;
    // The individual render removes aq when either codec or bitrate is overridden.
    if (output.codec.isEmpty() && !defaults.quality.isEmpty())
        return text("Variable (quality %1)").arg(defaults.quality);
    if (!defaults.bitrate.isEmpty())
        return defaults.bitrate;
    if (!defaults.compression.isEmpty())
        return text("Variable (compression %1)").arg(defaults.compression);
    return text("Encoder default bitrate");
}

QLabel *wrappedLabel(QWidget *parent)
{
    auto label = new QLabel(parent);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    return label;
}

class TrackDialog : public QDialog
{
public:
    TrackDialog(const Output &output, int index, const QList<Track> &tracks,
                const QStringList &encoders, const EncodingDefaults &defaults,
                const QString &globalCodec, bool globalCopy, bool separate, QWidget *parent)
        : QDialog(parent)
        , m_original(output)
        , m_defaults(defaults)
        , m_globalCopy(globalCopy)
        , m_copyRequested(output.codec == "copy")
    {
        setObjectName("audioOutputDialog");
        setWindowTitle(text("Edit audio output — %1").arg(label(output, index)));
        setWindowModality(Qt::WindowModal);
        setAttribute(Qt::WA_DeleteOnClose);
        auto layout = new QVBoxLayout(this);
        auto scroll = new QScrollArea(this);
        scroll->setObjectName("audioOutputDialogScroll");
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        layout->addWidget(scroll, 1);
        auto body = new QWidget;
        scroll->setWidget(body);
        auto content = new QVBoxLayout(body);
        content->setContentsMargins(0, 0, 8, 0);

        auto metadata = new QGroupBox(text("Track metadata"), body);
        auto form = new QFormLayout(metadata);
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        m_name = new QLineEdit(output.name, metadata);
        m_name->setObjectName("audioOutputName");
        m_name->setPlaceholderText(label(Output{}, index));
        form->addRow(text("Track name"), m_name);
        m_language = new QLineEdit(output.language, metadata);
        m_language->setObjectName("audioOutputLanguage");
        m_language->setPlaceholderText("deu, eng, fra");
        m_language->setValidator(new QRegularExpressionValidator(QRegularExpression("(?:[a-z]{3})?"), m_language));
        form->addRow(text("Language (ISO 639-2)"), m_language);
        m_default = new QCheckBox(text("Default audio track"), metadata);
        m_default->setObjectName("audioOutputDefault");
        m_default->setChecked(output.isDefault);
        m_default->setEnabled(separate || !output.isDefault);
        form->addRow(m_default);
        m_disposition = new QLineEdit(output.disposition, metadata);
        m_disposition->setObjectName("audioOutputDisposition");
        m_disposition->setPlaceholderText("forced+hearing_impaired+comment");
        form->addRow(text("Stream flags (FFmpeg dispositions)"), m_disposition);
        content->addWidget(metadata);

        auto encoding = new QGroupBox(text("Encoding"), body);
        auto encodingLayout = new QVBoxLayout(encoding);
        auto modes = new QButtonGroup(this);
        auto encode = new QRadioButton(text("Encode again"), encoding);
        auto copy = new QRadioButton(text("Copy without encoding"), encoding);
        m_exclude = new QRadioButton(text("Do not export"), encoding);
        encode->setObjectName("audioOutputEncode");
        copy->setObjectName("audioOutputCopy");
        m_exclude->setObjectName("audioOutputExclude");
        for (auto button : {encode, copy, m_exclude}) {
            modes->addButton(button);
            encodingLayout->addWidget(button);
        }
        encode->setEnabled(!globalCopy);
        if (globalCopy)
            copy->setText(globalValue(text("Copy without encoding")));
        if (!output.exportEnabled)
            m_exclude->setChecked(true);
        else if (globalCopy || m_copyRequested)
            copy->setChecked(true);
        else
            encode->setChecked(true);
        auto sourceInfo = wrappedLabel(encoding);
        sourceInfo->setObjectName("audioOutputCopyInfo");
        encodingLayout->addWidget(sourceInfo);
        auto encoderFields = new QWidget(encoding);
        encodingLayout->addWidget(encoderFields);
        form = new QFormLayout(encoderFields);
        form->setContentsMargins(0, 0, 0, 0);
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        m_codec = new CodecCombo(encoderFields);
        m_codec->setObjectName("audioOutputCodec");
        m_codec->setEncoders(encoders, false, true);
        m_codec->setItemText(0, globalValue(globalCodec));
        m_codec->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_codec->setMinimumContentsLength(14);
        const auto encoder = m_copyRequested ? output.savedEncoder : output.codec;
        if (m_codec->findData(encoder) < 0)
            m_codec->addItem(encoder, encoder);
        m_codec->setCurrentIndex(m_codec->findData(encoder));
        form->addRow(text("Codec"), m_codec);
        auto rateField = new QWidget(encoderFields);
        auto rateLayout = new QHBoxLayout(rateField);
        rateLayout->setContentsMargins(0, 0, 0, 0);
        m_bitrate = new QLineEdit(output.bitrate, rateField);
        m_bitrate->setObjectName("audioOutputBitrate");
        m_overrideRate = new QCheckBox(text("Override"), rateField);
        m_overrideRate->setAccessibleName(text("Override global bitrate"));
        m_overrideRate->setObjectName("audioOutputBitrateOverride");
        m_overrideRate->setChecked(!output.bitrate.isEmpty());
        rateLayout->addWidget(m_bitrate, 1);
        rateLayout->addWidget(m_overrideRate);
        form->addRow(text("Bitrate"), rateField);
        m_channels = new QSpinBox(encoderFields);
        m_channels->setObjectName("audioOutputChannels");
        m_channels->setRange(0, qMax(32, output.channels));
        m_channels->setSpecialValueText(globalValue(channelsLabel(defaults.channels)));
        m_channels->setValue(output.channels);
        form->addRow(text("Channels"), m_channels);
        m_channelLayout = new QLineEdit(output.layout, encoderFields);
        m_channelLayout->setObjectName("audioOutputLayout");
        form->addRow(text("Channel layout"), m_channelLayout);
        content->addWidget(encoding);

        auto routing = new QGroupBox(text("Audio sources"), body);
        auto routes = new QVBoxLayout(routing);
        m_shutter = new QCheckBox(text("Include camera flash shutter sounds"), routing);
        m_shutter->setObjectName("audioOutputShutter");
        m_shutter->setChecked(output.shutter);
        routes->addWidget(m_shutter);
        auto buttons = new QHBoxLayout;
        auto all = new QPushButton(text("Select all"), routing);
        auto none = new QPushButton(text("Select none"), routing);
        buttons->addWidget(all);
        buttons->addWidget(none);
        buttons->addStretch();
        routes->addLayout(buttons);
        for (int i = 0; i < tracks.size(); ++i) {
            const auto &track = tracks[i];
            auto check = new QCheckBox(track.muted ? text("%1 (muted on timeline)").arg(track.name)
                                                    : track.name, routing);
            check->setObjectName(QStringLiteral("audioOutputSource%1").arg(i));
            check->setChecked(assigned(output, track));
            m_sources.append({track, check});
            routes->addWidget(check);
            connect(check, &QCheckBox::clicked, this, [this] { m_routesEdited = true; });
        }
        const auto selectSources = [this](bool on) {
            m_routesEdited = true;
            for (const auto &[track, check] : m_sources)
                check->setChecked(on);
        };
        connect(all, &QPushButton::clicked, this, [selectSources] { selectSources(true); });
        connect(none, &QPushButton::clicked, this, [selectSources] { selectSources(false); });
        content->addWidget(routing);
        content->addStretch();

        auto actions = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
        auto apply = actions->addButton(text("Apply"), QDialogButtonBox::AcceptRole);
        apply->setObjectName("audioOutputApply");
        auto cancel = actions->button(QDialogButtonBox::Cancel);
        cancel->setObjectName("audioOutputCancel");
        cancel->setText(text("Cancel"));
        layout->addWidget(actions);
        connect(actions, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(actions, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(m_language, &QLineEdit::textChanged, apply, [this, apply] {
            apply->setEnabled(m_language->hasAcceptableInput());
        });
        apply->setEnabled(m_language->hasAcceptableInput());
        apply->setDefault(true);
        m_name->setFocus();

        const auto updateEncoding = [this, encoderFields, sourceInfo] {
            const bool copying = m_globalCopy || m_copyRequested;
            encoderFields->setVisible(!copying);
            const Track *source = nullptr;
            for (const auto &[track, check] : m_sources) {
                if (!check->isChecked())
                    continue;
                if (source) {
                    source = nullptr;
                    break;
                }
                source = &track;
            }
            const auto info = source ? source->source : QJsonObject();
            const auto codec = info.value("codec_name").toString();
            sourceInfo->setVisible(copying);
            sourceInfo->setText(codec.isEmpty() ? text("Copy uses the source audio settings.")
                : QStringLiteral("%1 · %2 · %3").arg(codec, sourceBitrate(info),
                                                     channelsLabel(info.value("channels").toInt())));
            if (!m_overrideRate->isChecked()) {
                Output inherited;
                inherited.codec = m_codec->currentData().toString();
                inherited.channels = m_channels->value();
                const auto effective = inherited.codec.isEmpty()
                    ? (m_defaults.codec.isEmpty() ? m_defaults.formatCodec : m_defaults.codec)
                    : inherited.codec;
                m_bitrate->setText(globalValue(rateLabel(inherited, m_defaults, effective)));
            }
            const auto overridesChannels = m_channels->value() > 0;
            const auto channels = overridesChannels ? m_channels->value() : m_defaults.channels;
            auto channelLayout = overridesChannels ? mlt_channel_auto
                : mlt_audio_channel_layout_id(qUtf8Printable(m_defaults.layout));
            // MLT's avformat consumer resolves automatic and incompatible layouts
            // against the effective channel count of the individual render.
            if (channelLayout == mlt_channel_auto || channelLayout == mlt_channel_independent
                || mlt_audio_channel_layout_channels(channelLayout) != channels)
                channelLayout = mlt_audio_channel_layout_default(channels);
            const auto effectiveLayout = QString::fromUtf8(mlt_audio_channel_layout_name(channelLayout));
            m_channelLayout->setPlaceholderText(channels <= 0 ? text("Automatic for channel count")
                : overridesChannels ? text("Automatic (%1)").arg(effectiveLayout)
                                    : globalValue(effectiveLayout));
        };
        connect(encode, &QRadioButton::clicked, this, [this, updateEncoding] {
            m_copyRequested = false;
            updateEncoding();
        });
        connect(copy, &QRadioButton::clicked, this, [this, updateEncoding] {
            if (!m_globalCopy)
                m_copyRequested = true;
            updateEncoding();
        });
        connect(m_overrideRate, &QCheckBox::toggled, this, [this, updateEncoding](bool override) {
            if (override)
                m_bitrate->setText(m_customRate);
            else
                m_customRate = m_bitrate->text();
            m_bitrate->setReadOnly(!override);
            updateEncoding();
        });
        for (const auto &[track, check] : m_sources)
            connect(check, &QCheckBox::toggled, this, updateEncoding);
        connect(m_codec, &QComboBox::currentIndexChanged, this, updateEncoding);
        connect(m_channels, &QSpinBox::valueChanged, this, updateEncoding);
        m_customRate = output.bitrate;
        m_bitrate->setReadOnly(!m_overrideRate->isChecked());
        updateEncoding();
        resize(QSize(570, 700).boundedTo(screen()->availableGeometry().size() - QSize(32, 54)));
    }

    Output output() const
    {
        auto output = m_original;
        if (m_name->text() != output.name)
            output.name = m_name->text().trimmed();
        output.language = m_language->text();
        output.isDefault = m_default->isChecked();
        if (m_disposition->text() != output.disposition)
            output.disposition = m_disposition->text().trimmed();
        if (m_channelLayout->text() != output.layout)
            output.layout = m_channelLayout->text().trimmed();
        output.shutter = m_shutter->isChecked();
        output.channels = m_channels->value();
        output.exportEnabled = !m_exclude->isChecked();
        if (!m_overrideRate->isChecked())
            output.bitrate.clear();
        else if (m_bitrate->text() != output.bitrate)
            output.bitrate = m_bitrate->text().trimmed();
        output.editedName |= output.name != m_original.name;
        output.editedLanguage |= output.language != m_original.language;
        output.editedDefault |= output.isDefault != m_original.isDefault;
        output.editedDisposition |= output.disposition != m_original.disposition;
        if (!m_globalCopy) {
            const auto encoder = m_codec->currentData().toString();
            output.codec = m_copyRequested ? QStringLiteral("copy") : encoder;
            output.savedEncoder = m_copyRequested ? encoder : QString();
        }
        return output;
    }

    bool routesEdited() const { return m_routesEdited; }
    QSet<quintptr> selectedSources() const
    {
        QSet<quintptr> selected;
        for (const auto &[track, check] : m_sources) {
            if (check->isChecked())
                selected.insert(track.identity);
        }
        return selected;
    }

private:
    const Output m_original;
    const EncodingDefaults m_defaults;
    const bool m_globalCopy;
    bool m_copyRequested;
    bool m_routesEdited = false;
    QString m_customRate;
    QLineEdit *m_name;
    QLineEdit *m_language;
    QCheckBox *m_default;
    QLineEdit *m_disposition;
    CodecCombo *m_codec;
    QRadioButton *m_exclude;
    QLineEdit *m_bitrate;
    QCheckBox *m_overrideRate;
    QSpinBox *m_channels;
    QLineEdit *m_channelLayout;
    QCheckBox *m_shutter;
    QList<QPair<Track, QCheckBox *>> m_sources;
};
} // namespace

class Editor::Row : public QFrame
{
public:
    Row(Editor &editor, int index, QWidget *parent)
        : QFrame(parent)
        , m_editor(editor)
        , m_index(index)
    {
        setObjectName(QStringLiteral("audioOutputRow%1").arg(index));
        setFrameShape(QFrame::StyledPanel);
        auto layout = new QGridLayout(this);
        layout->setContentsMargins(6, 3, 6, 3);
        layout->setVerticalSpacing(1);
        layout->setColumnStretch(1, 1);
        m_enabled = new QCheckBox(this);
        m_enabled->setObjectName("audioOutputEnabled");
        layout->addWidget(m_enabled, 0, 0, Qt::AlignTop);
        m_name = wrappedLabel(this);
        m_name->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto bold = m_name->font();
        bold.setBold(true);
        m_name->setFont(bold);
        m_name->setObjectName("audioOutputSummaryName");
        layout->addWidget(m_name, 0, 1);
        m_edit = new QPushButton(text("Edit"), this);
        m_edit->setObjectName("audioOutputEdit");
        layout->addWidget(m_edit, 0, 2);
        m_status = wrappedLabel(this);
        m_status->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_status->setObjectName("audioOutputSummaryValues");
        layout->addWidget(m_status, 1, 1, 1, 2);
        connect(m_edit, &QPushButton::clicked, this, [this] { m_editor.editOutput(m_index); });
        connect(m_enabled, &QCheckBox::clicked, this, [this](bool enabled) {
            m_editor.enableOutput(m_index, enabled);
        });
    }

    void update(const Output &output, const QString &title, const QString &details, const QString &issue)
    {
        id = output.id;
        m_name->setText(title);
        m_status->setText(details);
        m_enabled->setAccessibleName(text("Export %1").arg(title));
        m_edit->setAccessibleName(text("Edit %1").arg(title));
        m_enabled->setChecked(output.exportEnabled);
        setToolTip(issue.isEmpty() ? QString() : issue);
    }

    void setSelected(bool selected)
    {
        setBackgroundRole(QPalette::AlternateBase);
        setAutoFillBackground(selected);
        setFrameShadow(selected ? QFrame::Sunken : QFrame::Plain);
    }

    QString id;

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_editor.selectRow(m_index);
            event->accept();
        } else {
            QFrame::mousePressEvent(event);
        }
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_editor.editOutput(m_index);
            event->accept();
        } else {
            QFrame::mouseDoubleClickEvent(event);
        }
    }

private:
    Editor &m_editor;
    int m_index;
    QCheckBox *m_enabled;
    QPushButton *m_edit;
    QLabel *m_name;
    QLabel *m_status;
};

Editor::Editor(MultitrackModel &model, QWidget *parent)
    : QWidget(parent)
    , m_model(model)
    , m_count(new QLabel(this))
    , m_remove(new QPushButton(text("Remove Audio Track"), this))
    , m_unassigned(wrappedLabel(this))
    , m_empty(wrappedLabel(this))
    , m_add(new QPushButton(text("+ Add Audio Track"), this))
{
    setObjectName("audioOutputsGroup");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    auto tools = new QHBoxLayout;
    tools->addWidget(m_add);
    tools->addWidget(m_remove);
    tools->addStretch();
    layout->addLayout(tools);
    m_count->setObjectName("audioOutputCount");
    layout->addWidget(m_count);
    auto list = new QWidget(this);
    list->setObjectName("audioOutputList");
    list->setAccessibleName(text("Audio Output Tracks"));
    m_list = new QVBoxLayout(list);
    m_list->setContentsMargins(0, 0, 0, 0);
    m_list->setSpacing(2);
    layout->addWidget(list);
    m_unassigned->setObjectName("unassignedAudioSources");
    for (auto notice : {m_empty, m_unassigned}) {
        layout->addWidget(notice);
        notice->hide();
    }
    layout->addStretch();
    connect(&model, &MultitrackModel::aboutToClose, this, [this] {
        if (m_dialog)
            m_dialog->reject();
        qDeleteAll(m_rows);
        m_rows.clear();
        m_selected = -1;
        m_selectedId.clear();
    });
    connect(m_remove, &QPushButton::clicked, this, [this] {
        const auto list = outputs(m_model, m_separate, true);
        if (!m_separate && m_selected >= 0 && m_selected < list.size()
            && m_rows.value(m_selected) && list[m_selected].id == m_rows[m_selected]->id)
            remove(m_model, m_selected);
    });
    connect(m_add, &QPushButton::clicked, this, [this] {
        auto list = outputs(m_model, m_separate, true);
        Output output;
        output.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        list.append(output);
        m_selectedId = output.id;
        setOutputs(m_model, list);
        updateTracks();
        selectOutput(output.id);
    });
}

void Editor::setEncoders(const QStringList &names)
{
    m_encoders = names;
    m_codecLabels.clear();
    CodecCombo choices;
    choices.setEncoders(names, false, true);
    for (int i = 1; i < choices.count(); ++i)
        m_codecLabels.insert(choices.itemData(i).toString(), choices.itemText(i));
}

void Editor::setDefaults(const EncodingDefaults &defaults, bool originalMetadata)
{
    m_defaults = defaults;
    m_originalMetadata = originalMetadata;
}

QString Editor::codecLabel(const QString &codec) const
{
    const auto resolved = !codec.isEmpty() ? codec : m_defaults.formatCodec;
    return resolved.isEmpty() ? text("Default for format") : m_codecLabels.value(resolved, resolved);
}

QString Editor::summary(const Output &output, bool copy) const
{
    QStringList parts;
    const bool copying = copy || output.codec == "copy";
    const auto source = copying ? copySource(output, m_sources) : QJsonObject();
    if (!output.exportEnabled)
        parts << text("Will not be exported");
    if (copying) {
        parts << text("Copy without encoding");
        const auto codec = source.value("codec_name").toString();
        if (!codec.isEmpty())
            parts << codecLabel(codec);
        parts << sourceBitrate(source) << channelsLabel(source.value("channels").toInt());
    } else {
        const auto codec = output.codec.isEmpty() ? m_defaults.codec : output.codec;
        const auto effective = codec.isEmpty() ? m_defaults.formatCodec : codec;
        parts << codecLabel(codec) << rateLabel(output, m_defaults, effective)
              << channelsLabel(output.channels ? output.channels : m_defaults.channels);
    }
    auto language = output.language;
    auto isDefault = output.isDefault;
    if (copying && output.derived && !output.editedDefault && !source.isEmpty())
        isDefault = m_originalMetadata && source.value("disposition").toObject().value("default").toInt() != 0;
    if (output.imported && !m_originalMetadata) {
        if (!output.editedLanguage)
            language.clear();
        if (!output.editedDefault)
            isDefault = false;
    }
    parts << (language.isEmpty() ? text("Language unspecified") : language);
    if (isDefault)
        parts << text("Default audio track");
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

void Editor::selectRow(int index, bool scroll)
{
    m_selected = index;
    auto row = m_rows.value(index);
    m_selectedId = row ? row->id : QString();
    for (auto item : m_rows)
        item->setSelected(item == row);
    m_remove->setEnabled(row && m_rows.size() > 1);
    if (scroll && row) {
        for (auto ancestor = parentWidget(); ancestor; ancestor = ancestor->parentWidget()) {
            if (auto area = qobject_cast<QScrollArea *>(ancestor)) {
                area->ensureWidgetVisible(row);
                break;
            }
        }
    }
}

void Editor::selectOutput(const QString &id)
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows[i]->id == id) {
            selectRow(i, true);
            m_rows[i]->findChild<QPushButton *>("audioOutputEdit")->setFocus();
            return;
        }
    }
}

void Editor::enableOutput(int index, bool enabled)
{
    auto list = outputs(m_model, m_separate, true);
    if (!m_model.tractor() || index < 0 || index >= list.size() || !m_rows.value(index)
        || list[index].id != m_rows[index]->id)
        return;
    selectRow(index);
    list[index].exportEnabled = enabled;
    setOutputs(m_model, list);
    updateTracks();
}

void Editor::editOutput(int index)
{
    const auto list = outputs(m_model, m_separate, true);
    if (m_dialog || !m_model.tractor() || index < 0 || index >= list.size()
        || !m_rows.value(index) || list[index].id != m_rows[index]->id)
        return;
    selectRow(index);
    const auto id = list[index].id;
    const auto separate = m_separate;
    auto dialog = new TrackDialog(list[index], index, tracks(m_model, false, true), m_encoders,
                                  m_defaults, codecLabel(m_defaults.codec), m_copy, separate, window());
    m_dialog = dialog;
    connect(dialog, &QDialog::finished, this, [this, dialog, id, index, separate](int result) {
        m_dialog.clear();
        if (result != QDialog::Accepted || !m_model.tractor())
            return;
        auto list = outputs(m_model, separate, true);
        if (index >= list.size() || list[index].id != id)
            return;
        auto output = dialog->output();
        if (dialog->routesEdited()) {
            const auto selected = dialog->selectedSources();
            output.automatic = false;
            output.tracks.clear();
            for (const auto &track : tracks(m_model, true)) {
                if (selected.contains(track.identity))
                    output.tracks.insert(track.id);
            }
        }
        if (output.isDefault && !list[index].isDefault) {
            for (auto &entry : list) {
                entry.isDefault = false;
                entry.editedDefault = true;
            }
        }
        list[index] = output;
        setOutputs(m_model, list);
        updateTracks();
    });
    dialog->open();
}

void Editor::updateTracks()
{
    const auto list = outputs(m_model, m_separate, true);
    m_sources = tracks(m_model, false, true);
    while (m_rows.size() > list.size())
        delete m_rows.takeLast();
    while (m_rows.size() < list.size()) {
        auto row = new Row(*this, m_rows.size(), m_list->parentWidget());
        m_rows.append(row);
        m_list->addWidget(row);
    }
    m_add->setVisible(!m_separate);
    m_remove->setVisible(!m_separate);
    int active = 0;
    int selected = list.isEmpty() ? -1 : qBound(0, m_selected, int(list.size()) - 1);
    QSet<QString> used;
    QStringList empty;
    const auto standard = isStandard(list);
    for (int i = 0; i < list.size(); ++i) {
        const auto &output = list[i];
        const auto title = label(output, i);
        const auto error = m_issueId == output.id ? m_issue : QString();
        auto description = summary(output, m_copy);
        if (!error.isEmpty())
            description += QStringLiteral(" · ") + (m_warning ? text("Warning") : text("Export conflict"));
        else if (!standard && output.exportEnabled && !hasSources(output, m_sources))
            description += QStringLiteral(" · ") + text("No timeline tracks assigned");
        m_rows[i]->update(output, title, description, error);
        if (!m_selectedId.isEmpty() && output.id == m_selectedId)
            selected = i;
        if (output.exportEnabled) {
            ++active;
            if (!standard && !hasSources(output, m_sources))
                empty.append(title);
        }
        used.unite(output.tracks);
    }
    selectRow(selected);
    m_count->setText(text("%1 of %2 active").arg(active).arg(list.size()));
    QStringList unassigned;
    if (!standard) {
        for (const auto &track : m_sources) {
            if (!used.contains(track.id))
                unassigned.append(track.name);
        }
    }
    m_empty->setText(text("Assign a timeline track to %1.").arg(empty.join(QStringLiteral(", "))));
    m_empty->setVisible(!empty.isEmpty());
    auto shortNames = unassigned.mid(0, 2).join(QStringLiteral(", "));
    if (unassigned.size() > 2)
        shortNames = text("%1 + %2 more").arg(shortNames).arg(unassigned.size() - 2);
    m_unassigned->setText(text("Not assigned for export: %1").arg(shortNames));
    m_unassigned->setToolTip(unassigned.join(QStringLiteral(", ")));
    m_unassigned->setVisible(!unassigned.isEmpty());
}
}
