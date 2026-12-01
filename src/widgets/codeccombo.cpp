/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "codeccombo.h"

#include "streamcopy.h"

#include <QHash>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPersistentModelIndex>
#include <QProcess>
#include <QRegularExpression>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <algorithm>

namespace {
enum EncoderRole {
    SearchRole = Qt::UserRole + 1,
    FamilyRole,
    CodecIdRole,
    BackendRole,
    HardwareRole,
    MediaTypeRole,
};

struct Encoder {
    QString family;
    QString description;
    QChar type;
};

QHash<QString, Encoder> registeredEncoders()
{
    QHash<QString, Encoder> result;
    const auto executable = StreamCopy::executable("ffmpeg");
    if (executable.isEmpty())
        return result;
    QProcess process;
    process.start(executable, {"-hide_banner", "-encoders"});
    if (!process.waitForFinished(3000)) {
        process.kill();
        process.waitForFinished();
        return result;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode())
        return result;
    static const QRegularExpression line(R"(^\s*([VA])\S{5}\s+(\S+)\s+(.+?)\s*$)");
    static const QRegularExpression family(R"(\s+\(codec ([^)]+)\)$)");
    for (const auto &entry : QString::fromUtf8(process.readAllStandardOutput()).split('\n')) {
        const auto match = line.match(entry);
        if (!match.hasMatch())
            continue;
        const auto name = match.captured(2);
        auto description = match.captured(3);
        const auto codec = family.match(description);
        if (codec.hasMatch())
            description.truncate(codec.capturedStart());
        result.insert(name, {codec.hasMatch() ? codec.captured(1) : name,
                             description, match.captured(1).front()});
    }
    return result;
}

QString familyLabel(const QString &id, const QString &description)
{
    static const QHash<QString, QString> names{
        {"av1", "AV1"}, {"h264", "H.264"}, {"hevc", "H.265 / HEVC"},
        {"mpeg4", "MPEG-4"}, {"mpeg2video", "MPEG-2"}, {"prores", "ProRes"},
        {"vp8", "VP8"}, {"vp9", "VP9"}, {"ffv1", "FFV1"}, {"h263", "H.263"},
        {"aac", "AAC"}, {"ac3", "AC3"}, {"eac3", "E-AC3"}, {"dts", "DTS"},
        {"mp3", "MP3"}, {"flac", "FLAC"}, {"opus", "Opus"}, {"vorbis", "Vorbis"},
        {"alac", "ALAC"}, {"truehd", "TrueHD"},
    };
    if (id.startsWith("pcm_"))
        return QStringLiteral("PCM");
    return names.value(id, description.isEmpty()
                               ? QString(id).replace('_', ' ').toUpper() : description);
}

QString hardwareBackend(const QString &id)
{
    static const QHash<QString, QString> backends{
        {"nvenc", "NVIDIA NVENC"}, {"qsv", "Intel Quick Sync (QSV)"},
        {"amf", "AMD AMF"}, {"vaapi", "VAAPI"}, {"videotoolbox", "Apple VideoToolbox"},
        {"v4l2m2m", "Video4Linux2 M2M"}, {"mf", "Microsoft Media Foundation"},
        {"vulkan", "Vulkan"}, {"mediacodec", "Android MediaCodec"},
    };
    return backends.value(id.section('_', -1));
}

QString encoderLabel(const QString &id, const QString &family, const QString &description)
{
    static const QHash<QString, QString> names{
        {"libaom-av1", "AOM"}, {"libsvtav1", "SVT"}, {"libx264", "x264"},
        {"libx264rgb", "x264 RGB"}, {"libx265", "x265"}, {"prores_ks", "Kostya"},
        {"libfdk_aac", "Fraunhofer FDK"}, {"ac3", "Dolby Digital"},
        {"eac3", "Dolby Digital Plus"}, {"libmp3lame", ""},
    };
    static const QRegularExpression pcm(R"(^pcm_[suf](\d+)(le|be)$)");
    const auto bits = pcm.match(id);
    if (bits.hasMatch())
        return CodecCombo::tr("%1 bit %2").arg(bits.captured(1), bits.captured(2).toUpper());
    if (names.contains(id))
        return names.value(id);
    if (const auto hardware = hardwareBackend(id); !hardware.isEmpty())
        return hardware;
    if (id == family || id == "dca" || id == "libvpx-vp9" || id == "libopus"
        || id == "libvorbis" || id == "libvpx")
        return {};
    return description;
}
}

CodecCombo::CodecCombo(QWidget *parent)
    : QComboBox(parent)
{
    setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    setMinimumContentsLength(14);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(this, &QComboBox::currentIndexChanged, this, [this](int index) {
        setToolTip(itemData(index, Qt::ToolTipRole).toString());
    });
}

QString CodecCombo::containerLabel(const QString &id)
{
    static const QHash<QString, QString> names{
        {"matroska", "Matroska – MKV"}, {"mp4", "MPEG-4 – MP4"},
        {"mov", "QuickTime – MOV"}, {"webm", "WebM"}, {"avi", "AVI"},
        {"mpegts", "MPEG Transport Stream – TS"}, {"wav", "Waveform Audio – WAV"},
        {"ogg", "Ogg"}, {"flac", "FLAC"}, {"mp3", "MP3"},
    };
    return names.contains(id) ? QStringLiteral("%1 (%2)").arg(names.value(id), id) : id;
}

void CodecCombo::setContainers(QStringList names)
{
    names.removeDuplicates();
    std::sort(names.begin(), names.end(), [](const QString &a, const QString &b) {
        return containerLabel(a).compare(containerLabel(b), Qt::CaseInsensitive) < 0;
    });
    clear();
    addItem(tr("Automatic from extension"), QString());
    for (const auto &id : names)
        addItem(containerLabel(id), id);
}

void CodecCombo::setEncoders(const QStringList &names, bool video, bool individual)
{
    static const auto registered = registeredEncoders();
    struct Choice {
        QString id;
        QString family;
        QString label;
        QString description;
        QString codecId;
        QString backend;
        QString hardware;
    };
    static const QHash<QString, QString> canonicalNames{
        {"libx264", "h264"}, {"libx264rgb", "h264"}, {"libx265", "hevc"},
        {"libaom-av1", "av1"}, {"libsvtav1", "av1"}, {"libmp3lame", "mp3"},
        {"libopus", "opus"}, {"libvorbis", "vorbis"}, {"libfdk_aac", "aac"},
        {"libvpx", "vp8"}, {"libvpx-vp9", "vp9"},
    };
    QList<Choice> choices;
    for (const auto &id : names) {
        if (id.isEmpty() || id == "none" || id == "nvenc" || id == "wrapped_avframe")
            continue;
        const auto prefix = id.section('_', 0, 0);
        const auto hardwareFamily = hardwareBackend(id).isEmpty() ? id : prefix;
        const auto encoder = registered.value(id, {canonicalNames.value(id, hardwareFamily), {}, {}});
        if (!encoder.type.isNull() && encoder.type != (video ? QLatin1Char('V') : QLatin1Char('A')))
            continue;
        const auto canonical = registered.value(encoder.family);
        const auto family = familyLabel(encoder.family, canonical.description.isEmpty()
                                                           ? encoder.description : canonical.description);
        const auto backend = encoderLabel(id, encoder.family, encoder.description);
        const auto label = encoder.type.isNull() && family == id.toUpper() ? id
                         : backend.isEmpty() ? QStringLiteral("%1 (%2)").arg(family, id)
                                             : QStringLiteral("%1 – %2 (%3)").arg(family, backend, id);
        choices.append({id, family, label, encoder.description, encoder.family, backend,
                        hardwareBackend(id)});
    }
    std::sort(choices.begin(), choices.end(), [](const Choice &a, const Choice &b) {
        const int family = a.family.compare(b.family, Qt::CaseInsensitive);
        return family ? family < 0 : a.label.compare(b.label, Qt::CaseInsensitive) < 0;
    });
    clear();
    addItem(individual ? tr("Use export codec") : tr("Default for format"), QString());
    for (const auto &choice : choices) {
        addItem(choice.label, choice.id);
        const auto row = count() - 1;
        auto description = choice.description.isEmpty() ? choice.label : choice.description;
        if (!choice.hardware.isEmpty())
            description += '\n' + tr("Hardware encoder. Availability depends on the system.");
        setItemData(row, description, Qt::ToolTipRole);
        setItemData(row, choice.family, FamilyRole);
        setItemData(row, choice.codecId, CodecIdRole);
        setItemData(row, choice.backend, BackendRole);
        setItemData(row, !choice.hardware.isEmpty(), HardwareRole);
        setItemData(row, video ? "video" : "audio", MediaTypeRole);
        auto search = QStringList{choice.label, choice.id, choice.codecId, choice.family,
                                  choice.description, choice.backend, choice.hardware};
        if (choice.codecId == "h264")
            search << "AVC H264";
        else if (choice.codecId == "hevc")
            search << "H265 H.265 HEVC";
        else if (choice.codecId == "ac3")
            search << "AC-3";
        else if (choice.codecId == "eac3")
            search << "EAC3 E-AC-3";
        setItemData(row, search.join(' '), SearchRole);
    }
}

void CodecCombo::showPopup()
{
    if (m_popup || !isEnabled() || count() == 0)
        return;
    auto menu = new QMenu(this);
    menu->setObjectName("codecSearchPopup");
    m_popup = menu;
    auto body = new QWidget(menu);
    auto layout = new QVBoxLayout(body);
    layout->setContentsMargins(6, 6, 6, 6);
    m_search = new QLineEdit(body);
    m_search->setObjectName("codecSearch");
    m_search->setPlaceholderText(tr("Search by name or ID"));
    m_search->setAccessibleName(m_search->placeholderText());
    m_search->setClearButtonEnabled(true);
    layout->addWidget(m_search);
    m_results = new QListWidget(body);
    m_results->setObjectName("codecSearchResults");
    m_results->setAccessibleName(tr("Available choices"));
    m_results->setUniformItemSizes(true);
    m_results->setTextElideMode(Qt::ElideRight);
    m_results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout->addWidget(m_results);
    body->setFixedSize(qBound(260, width(), 460), 290);
    auto action = new QWidgetAction(menu);
    action->setDefaultWidget(body);
    menu->addAction(action);
    m_search->installEventFilter(this);
    m_results->installEventFilter(this);
    connect(m_search, &QLineEdit::textChanged, this, &CodecCombo::filter);
    connect(m_results, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        selectRow(item->data(Qt::UserRole).toInt());
    });
    connect(menu, &QMenu::aboutToHide, this, [this, menu] {
        m_popup.clear();
        m_search.clear();
        m_results.clear();
        menu->deleteLater();
        QComboBox::hidePopup();
    });
    filter({});
    menu->popup(mapToGlobal(QPoint(0, height())));
    m_search->setFocus(Qt::PopupFocusReason);
}

void CodecCombo::hidePopup()
{
    if (m_popup)
        m_popup->hide();
    else
        QComboBox::hidePopup();
}

void CodecCombo::filter(const QString &query)
{
    if (!m_results)
        return;
    m_results->clear();
    const auto terms = query.simplified().split(' ', Qt::SkipEmptyParts);
    int selection = -1;
    for (int row = 0; row < count(); ++row) {
        const auto description = itemData(row, SearchRole).toString();
        const auto text = description.isEmpty() ? itemText(row) : description;
        if (!std::all_of(terms.cbegin(), terms.cend(), [&](const QString &term) {
                return text.contains(term, Qt::CaseInsensitive);
            }))
            continue;
        auto item = new QListWidgetItem(itemText(row), m_results);
        item->setToolTip(itemData(row, Qt::ToolTipRole).toString());
        item->setData(Qt::UserRole, row);
        if (row == currentIndex())
            selection = m_results->count() - 1;
    }
    if (m_results->count())
        m_results->setCurrentRow(selection >= 0 ? selection : 0);
}

bool CodecCombo::eventFilter(QObject *object, QEvent *event)
{
    if ((object == m_search || object == m_results) && event->type() == QEvent::KeyPress
        && m_results) {
        const auto key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Escape) {
            hidePopup();
            return true;
        }
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            if (const auto item = m_results->currentItem())
                selectRow(item->data(Qt::UserRole).toInt());
            return true;
        }
        if (object == m_search && m_results->count()
            && (key == Qt::Key_Up || key == Qt::Key_Down)) {
            const int delta = key == Qt::Key_Up ? -1 : 1;
            m_results->setCurrentRow(qBound(0, m_results->currentRow() + delta,
                                           m_results->count() - 1));
            return true;
        }
    }
    return QComboBox::eventFilter(object, event);
}

void CodecCombo::selectRow(int row)
{
    const QPersistentModelIndex index(model()->index(row, modelColumn(), rootModelIndex()));
    const auto popup = m_popup;
    // The results view still handles the mouse release after itemClicked returns.
    // Hiding its menu or running activation slots can reenter the event loop.
    QMetaObject::invokeMethod(this, [this, index, popup] {
        if (!popup || popup != m_popup)
            return;
        const QPointer<CodecCombo> combo(this);
        hidePopup();
        if (!combo || !index.isValid() || index.model() != model()
            || index.parent() != rootModelIndex())
            return;
        setCurrentIndex(index.row());
        if (!combo)
            return;
        emit activated(index.row());
        if (combo)
            emit textActivated(currentText());
    }, Qt::QueuedConnection);
}
