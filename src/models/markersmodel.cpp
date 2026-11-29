/*
 * Copyright (c) 2021-2026 Meltytech, LLC
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "markersmodel.h"

#include "Logger.h"
#include "commands/markercommands.h"
#include "mainwindow.h"
#include "docks/timelinedock.h"
#ifdef SHOTCUT_OWN_EXTENSIONS
#include "extensions/timeline/clipanchor.h"
#endif
#include "settings.h"
#include <QJsonDocument>
#include "shotcut_mlt_properties.h"

enum Columns {
    COLUMN_COLOR = 0,
    COLUMN_NAME,
    COLUMN_START,
    COLUMN_END,
    COLUMN_DURATION,
    COLUMN_COUNT
};

static void markerToProperties(const Markers::Marker &marker,
                               Mlt::Properties *properties,
                               Mlt::Producer *producer)
{
    properties->set("chapter", int(marker.chapter));
    if (marker.importedChapter) {
        properties->set("importedChapter", 1);
        properties->set("preciseChapterTiming", int(marker.preciseChapterTiming));
        properties->set("chapterStartOffsetNs", int64_t(marker.chapterStartOffsetNs));
        properties->set("chapterEndOffsetNs", int64_t(marker.chapterEndOffsetNs));
        properties->set("chapterDurationNs", int64_t(marker.chapterDurationNs));
        properties->set("chapterTags",
                        QJsonDocument(marker.chapterTags).toJson(QJsonDocument::Compact).constData());
    }
    properties->set("clipId", qUtf8Printable(marker.clipId));
    properties->set("active", int(marker.active));
    properties->set("sourceStart", marker.sourceStart);
    properties->set("sourceEnd", marker.sourceEnd);
    properties->set("outputStart", marker.outputStart);
    properties->set("outputEnd", marker.outputEnd);
    properties->set("anchorRange", int(marker.range));
    properties->set("text", qUtf8Printable(marker.text));
    properties->set("start", producer->frames_to_time(marker.start, mlt_time_clock));
    properties->set("end", producer->frames_to_time(marker.end, mlt_time_clock));
    auto s = QString::asprintf("#%02X%02X%02X",
                               marker.color.red(),
                               marker.color.green(),
                               marker.color.blue());
    properties->set("color", s.toLatin1().constData());
}

static void propertiesToMarker(Mlt::Properties *properties,
                               Markers::Marker &marker,
                               Mlt::Producer *producer)
{
    if (properties && properties->is_valid()) {
        marker.chapter = properties->get_int("chapter");
        marker.importedChapter = properties->get_int("importedChapter");
        if (marker.importedChapter) {
            marker.preciseChapterTiming = properties->get_int("preciseChapterTiming");
            marker.chapterStartOffsetNs = properties->get_int64("chapterStartOffsetNs");
            marker.chapterEndOffsetNs = properties->get_int64("chapterEndOffsetNs");
            marker.chapterDurationNs = properties->get_int64("chapterDurationNs");
            marker.chapterTags = QJsonDocument::fromJson(properties->get("chapterTags")).object();
        }
        marker.clipId = QString::fromUtf8(properties->get("clipId"));
        marker.clipBound = !marker.clipId.isEmpty();
        marker.active = !marker.clipBound || properties->get_int("active");
        if (marker.clipBound) {
            marker.sourceStart = properties->get_int("sourceStart");
            marker.sourceEnd = properties->get_int("sourceEnd");
            marker.outputStart = properties->get_int("outputStart");
            marker.outputEnd = properties->get_int("outputEnd");
            marker.range = properties->get_int("anchorRange");
        }
        marker.text = QString::fromUtf8(properties->get("text"));
        marker.start = producer->time_to_frames(properties->get("start"));
        marker.end = producer->time_to_frames(properties->get("end"));
        mlt_color color = properties->get_color("color");
        marker.color = QColor::fromRgb(color.r, color.g, color.b, 0xFF);
    }
}

/*!
    \qmltype MarkersModel
    \inqmlmodule org.shotcut.qml
    \brief A model of timeline markers (cue points with optional range spans and colors).

    \c MarkersModel is available as the \c markers context property in the Timeline dock.
    Each row represents one marker.

    \section2 Roles

    \table
    \header \li Role name \li Description
    \row \li \c text \li Marker label text
    \row \li \c start \li Start position in frames
    \row \li \c end \li End position in frames (\c == \c start for point markers)
    \row \li \c color \li Marker color (\c color type)
    \endtable
*/

/*!
    \qmlsignal MarkersModel::rangesChanged()
    \brief Emitted when any marker's start/end range changes.
*/

/*!
    \qmlsignal MarkersModel::modified()
    \brief Emitted whenever any marker is added, removed, or edited.
*/

/*!
    \qmlsignal MarkersModel::recentColorsChanged()
    \brief Emitted when the recent-colors list is updated.
*/

MarkersModel::MarkersModel(QObject *parent)
    : QAbstractItemModel(parent)
    , m_producer(nullptr)
{}

MarkersModel::~MarkersModel() {}

void MarkersModel::bind(Markers::Marker &marker)
{
    marker.clipId.clear();
    marker.active = true;
    marker.range = marker.end > marker.start;
#ifdef SHOTCUT_OWN_EXTENSIONS
    if (marker.clipBound && m_timeline) {
        const auto selection = m_timeline->selection();
        int priority = -1;
        mlt_producer chosen = nullptr;
        ClipAnchor::visitClips(*m_timeline->model(), marker.start,
                              [&](Mlt::ClipInfo &clip, int track, int index) {
            const int rank = selection.contains(QPoint(index, track)) ? 1 : 0;
            auto &producer = *clip.producer;
            const int lastFrame = marker.range ? marker.end - 1 : marker.start;
            if (rank <= priority || lastFrame - clip.start >= clip.frame_count
                || producer.get_int("set.test_image")
                || (producer.property_exists("video_index") && producer.get_int("video_index") < 0))
                return false;
            ClipAnchor::Mapping mapping(producer);
            const int first = clip.frame_in + marker.start - clip.start;
            const int last = clip.frame_in + lastFrame - clip.start;
            const auto start = mapping.sourceFrame(first);
            const auto end = mapping.sourceFrame(last);
            if (start && end) {
                priority = rank;
                chosen = producer.get_producer();
                marker.sourceStart = *start;
                marker.sourceEnd = *end;
                marker.outputStart = first;
                marker.outputEnd = last;
            }
            return false;
        });
        if (chosen) {
            int occurrences = 0;
            ClipAnchor::visitClips(*m_timeline->model(), {}, [&](Mlt::ClipInfo &clip, int, int) {
                occurrences += clip.producer->get_producer() == chosen;
                return occurrences > 1;
            });
            if (occurrences == 1) {
                Mlt::Producer producer(chosen);
                marker.clipId = ClipAnchor::ensureIdentity(producer);
            }
        }
    }
#endif
    marker.clipBound = !marker.clipId.isEmpty();
}

void MarkersModel::refreshAnchors()
{
#ifdef SHOTCUT_OWN_EXTENSIONS
    if (!m_producer || !m_timeline || m_keys.isEmpty())
        return;
    const auto timeline = m_timeline->model();
    if (timeline->tractor() != m_producer || timeline->isBulkUpdating())
        return;

    struct Pending {
        int row;
        Markers::Marker marker;
        std::optional<int> start;
        std::optional<int> end;
        int startMatches = 0;
        int endMatches = 0;
        bool preferredStart = false;
        bool preferredEnd = false;
        bool precise = false;
    };
    QList<Pending> pending;
    QMultiHash<QString, int> byClip;
    for (int row = 0; row < m_keys.size(); ++row) {
        const auto marker = getMarker(row);
        if (marker.clipBound) {
            byClip.insert(marker.clipId, pending.size());
            pending.append(Pending{row, marker, {}, {}});
        }
    }
    if (pending.isEmpty())
        return;

    ClipAnchor::visitClips(*m_timeline->model(), {}, [&](Mlt::ClipInfo &clip, int, int) {
        const auto ids = ClipAnchor::identities(*clip.producer);
        for (const auto &id : ids) {
            const auto matches = byClip.values(id);
            if (matches.isEmpty())
                continue;
            ClipAnchor::Mapping mapping(*clip.producer);
            for (int i : matches) {
                auto &item = pending[i];
                const auto &marker = item.marker;
                const auto start = mapping.outputFrame(marker.sourceStart, clip.frame_in,
                                                       clip.frame_out, marker.outputStart);
                if (start) {
                    const bool preferred = *start == marker.outputStart;
                    if (!item.preferredStart || preferred) {
                        if (preferred && !item.preferredStart)
                            item.startMatches = 0;
                        item.start = clip.start + *start - clip.frame_in;
                        ++item.startMatches;
                        item.preferredStart = preferred;
                        item.precise = mapping.unchangedTiming()
                                       && qstrcmp(clip.producer->get("mlt_service"), "timewarp");
                    }
                } else if (id == ids.first() && !item.start) {
                    const auto first = mapping.sourceFrame(clip.frame_in);
                    item.marker.start = clip.start;
                    if (first && marker.sourceStart > *first)
                        item.marker.start += clip.frame_count - 1;
                }
                if (marker.range) {
                    const auto end = mapping.outputFrame(marker.sourceEnd, clip.frame_in,
                                                         clip.frame_out, marker.outputEnd);
                    if (end) {
                        const bool preferred = *end == marker.outputEnd;
                        if (!item.preferredEnd || preferred) {
                            if (preferred && !item.preferredEnd)
                                item.endMatches = 0;
                            item.end = clip.start + *end - clip.frame_in + 1;
                            ++item.endMatches;
                            item.preferredEnd = preferred;
                        }
                    }
                }
            }
        }
        return false;
    });

    bool changed = false;
    for (auto &item : pending) {
        auto &marker = item.marker;
        marker.active = item.startMatches == 1
                        && (!marker.range || (item.endMatches == 1 && *item.end > *item.start));
        marker.start = qBound(0, item.start.value_or(marker.start), qMax(0, m_producer->get_length() - 1));
        marker.end = marker.active && marker.range ? *item.end : marker.start;
        marker.preciseChapterTiming = marker.importedChapter && marker.active && item.precise;
        QScopedPointer<Mlt::Properties> properties(getMarkerProperties(item.row));
        Markers::Marker before;
        propertiesToMarker(properties.get(), before, m_producer);
        if (before.start != marker.start || before.end != marker.end || before.active != marker.active
            || before.preciseChapterTiming != marker.preciseChapterTiming) {
            markerToProperties(marker, properties.get(), m_producer);
            emit dataChanged(index(item.row, 0), index(item.row, COLUMN_COUNT - 1),
                             {Qt::DisplayRole, StartRole, EndRole, ActiveRole});
            changed |= marker.end > marker.start || before.end > before.start;
        }
    }
    if (changed)
        emit rangesChanged();
#endif
}

void MarkersModel::load(Mlt::Producer *producer, TimelineDock *timeline)
{
    beginResetModel();
    m_producer = producer;
    m_timeline = timeline;
    m_keys.clear();
    if (m_producer && m_producer->is_valid()) {
        Mlt::Properties *markerList = m_producer->get_props(kShotcutMarkersProperty);
        if (markerList && markerList->is_valid()) {
            int count = markerList->count();
            for (int i = 0; i < count; i++) {
                Mlt::Properties *markerProperties = markerList->get_props_at(i);
                if (markerProperties && markerProperties->is_valid()) {
                    char *key = markerList->get_name(i);
                    int intKey = QString(key).toInt();
                    m_keys << intKey;
                    Markers::Marker marker;
                    propertiesToMarker(markerProperties, marker, producer);
                    updateRecentColors(marker.color);
                }
                delete markerProperties;
            }
        }
        delete markerList;
    }
    endResetModel();
    refreshAnchors();
}

Markers::Marker MarkersModel::getMarker(int markerIndex)
{
    Markers::Marker retMarker;
    Mlt::Properties *markerProperties = getMarkerProperties(markerIndex);
    if (!markerProperties || !markerProperties->is_valid()) {
        LOG_ERROR() << "Marker does not exist" << markerIndex;
        delete markerProperties;
    } else {
        propertiesToMarker(markerProperties, retMarker, m_producer);
        delete markerProperties;
    }
    return retMarker;
}

/*!
    \qmlmethod void MarkersModel::remove(int markerIndex)
    \brief Removes the marker at \a markerIndex.
*/

void MarkersModel::remove(int markerIndex)
{
    Mlt::Properties *markerProperties = getMarkerProperties(markerIndex);
    if (!markerProperties || !markerProperties->is_valid()) {
        LOG_ERROR() << "Marker does not exist" << markerIndex;
        delete markerProperties;
        return;
    }
    Markers::Marker oldMarker;
    propertiesToMarker(markerProperties, oldMarker, m_producer);
    Markers::DeleteCommand *command = new Markers::DeleteCommand(*this, oldMarker, markerIndex);
    MAIN.undoStack()->push(command);
    delete markerProperties;
}

void MarkersModel::doRemove(int markerIndex)
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return;
    }
    QModelIndex modelIndex = index(markerIndex, 0);
    if (!modelIndex.isValid()) {
        LOG_ERROR() << "Invalid Index: " << markerIndex;
        return;
    }
    if (modelIndex.row() >= m_keys.count()) {
        LOG_ERROR() << "Index out of bounds: " << modelIndex.row() << m_keys.count();
        return;
    }
    Mlt::Properties *markersListProperties = m_producer->get_props(kShotcutMarkersProperty);
    if (!markersListProperties || !markersListProperties->is_valid()) {
        LOG_ERROR() << "No Markers";
        delete markersListProperties;
        return;
    }
    auto marker = getMarker(markerIndex);
    beginRemoveRows(QModelIndex(), modelIndex.row(), modelIndex.row());
    markersListProperties->clear(qUtf8Printable(QString::number(m_keys[modelIndex.row()])));
    m_keys.removeAt(modelIndex.row());
    endRemoveRows();
    if (marker.end > marker.start)
        emit rangesChanged();

    delete markersListProperties;
    emit modified();
}

void MarkersModel::doInsert(int markerIndex, const Markers::Marker &marker)
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return;
    }

    QModelIndex modelIndex;
    if (markerIndex == markerCount())
        // Allow inserting after the last marker
        modelIndex = createIndex(markerIndex, 0, (int) 0);
    else
        modelIndex = index(markerIndex, 0);
    if (!modelIndex.isValid()) {
        LOG_ERROR() << "Invalid Index: " << markerIndex;
        return;
    }

    Mlt::Properties *markersListProperties = m_producer->get_props(kShotcutMarkersProperty);
    if (!markersListProperties || !markersListProperties->is_valid()) {
        delete markersListProperties;
        markersListProperties = new Mlt::Properties;
        m_producer->set(kShotcutMarkersProperty, *markersListProperties);
    }

    Mlt::Properties markerProperties;
    markerToProperties(marker, &markerProperties, m_producer);

    beginInsertRows(QModelIndex(), modelIndex.row(), modelIndex.row());
    int key = uniqueKey();
    markersListProperties->set(qUtf8Printable(QString::number(key)), markerProperties);
    m_keys.insert(modelIndex.row(), key);
    endInsertRows();
    updateRecentColors(marker.color);
    if (marker.end > marker.start)
        emit rangesChanged();

    delete markersListProperties;
    emit modified();
}

void MarkersModel::append(const Markers::Marker &marker)
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return;
    }
    auto anchored = marker;
    anchored.clipBound = true;
    bind(anchored);
    Markers::AppendCommand *command = new Markers::AppendCommand(*this, anchored, markerCount());
    MAIN.undoStack()->push(command);
}

void MarkersModel::doAppend(const Markers::Marker &marker)
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return;
    }

    Mlt::Properties *markersListProperties = m_producer->get_props(kShotcutMarkersProperty);
    if (!markersListProperties || !markersListProperties->is_valid()) {
        delete markersListProperties;
        markersListProperties = new Mlt::Properties;
        m_producer->set(kShotcutMarkersProperty, *markersListProperties);
    }

    Mlt::Properties markerProperties;
    markerToProperties(marker, &markerProperties, m_producer);

    int count = markerCount();
    beginInsertRows(QModelIndex(), count, count);
    int key = uniqueKey();
    markersListProperties->set(qUtf8Printable(QString::number(key)), markerProperties);
    m_keys.append(key);
    updateRecentColors(marker.color);
    endInsertRows();
    if (marker.end > marker.start)
        emit rangesChanged();

    delete markersListProperties;
    emit modified();
}

void MarkersModel::update(int markerIndex, const Markers::Marker &marker)
{
    Mlt::Properties *markerProperties = getMarkerProperties(markerIndex);
    if (!markerProperties || !markerProperties->is_valid()) {
        LOG_ERROR() << "Marker does not exist" << markerIndex;
        delete markerProperties;
        return;
    }
    Markers::Marker oldMarker;
    propertiesToMarker(markerProperties, oldMarker, m_producer);

    auto edited = marker;
    if (edited.clipBound != oldMarker.clipBound
        || (edited.clipBound && (edited.start != oldMarker.start || edited.end != oldMarker.end))) {
        bind(edited);
        if (marker.clipBound && !edited.clipBound) {
            MAIN.showStatusMessage(tr("No suitable video clip covers this marker."));
            edited = oldMarker;
            edited.text = marker.text;
            edited.color = marker.color;
            edited.chapter = marker.chapter;
            if (edited.text == oldMarker.text && edited.color == oldMarker.color
                && edited.chapter == oldMarker.chapter) {
                delete markerProperties;
                emit dataChanged(index(markerIndex), index(markerIndex, COLUMN_COUNT - 1));
                return;
            }
        }
    }
    if (edited.start != oldMarker.start)
        edited.chapterStartOffsetNs = 0;
    if (edited.end != oldMarker.end)
        edited.chapterEndOffsetNs = 0;
    Markers::UpdateCommand *command
        = new Markers::UpdateCommand(*this, edited, oldMarker, markerIndex);
    MAIN.undoStack()->push(command);
    delete markerProperties;
}

void MarkersModel::doUpdate(int markerIndex, const Markers::Marker &marker)
{
    QModelIndex startIndex = index(markerIndex, 0);
    QModelIndex endIndex = index(markerIndex, COLUMN_COUNT - 1);
    if (!startIndex.isValid() || !endIndex.isValid()) {
        LOG_ERROR() << "Invalid Index: " << startIndex << endIndex;
        return;
    }
    Mlt::Properties *markerProperties = getMarkerProperties(markerIndex);
    if (!markerProperties || !markerProperties->is_valid()) {
        LOG_ERROR() << "Marker does not exist" << markerIndex;
        delete markerProperties;
        return;
    }
    Markers::Marker markerBefore;
    propertiesToMarker(markerProperties, markerBefore, m_producer);

    markerToProperties(marker, markerProperties, m_producer);
    delete markerProperties;
    updateRecentColors(marker.color);

    emit dataChanged(startIndex,
                     endIndex,
                     QVector<int>()
                         << Qt::DisplayRole << TextRole << StartRole << EndRole << ColorRole
                         << ChapterRole << ClipBoundRole << ActiveRole);
    if ((markerBefore.end > markerBefore.start || marker.end > marker.start)
        && (markerBefore.start != marker.start || markerBefore.end != marker.end
            || markerBefore.active != marker.active || markerBefore.text != marker.text))
        emit rangesChanged();
    emit modified();
}

void MarkersModel::doClear()
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return;
    }

    beginResetModel();
    m_keys.clear();
    static_cast<Mlt::Properties *>(m_producer)->clear(kShotcutMarkersProperty);
    endResetModel();
    emit modified();
    emit rangesChanged();
}

void MarkersModel::doReplace(QList<Markers::Marker> &markers)
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return;
    }

    beginResetModel();
    m_keys.clear();
    Mlt::Properties *markersListProperties = new Mlt::Properties;
    m_producer->set(kShotcutMarkersProperty, *markersListProperties);
    for (int i = 0; i < markers.size(); i++) {
        Mlt::Properties markerProperties;
        markerToProperties(markers[i], &markerProperties, m_producer);
        markersListProperties->set(qUtf8Printable(QString::number(i)), markerProperties);
        m_keys << i;
        m_recentColors.insert(markers[i].color.rgb(), markers[i].color.name());
    }
    endResetModel();
    delete markersListProperties;
    emit modified();
    emit rangesChanged();
    emit recentColorsChanged();
}

void MarkersModel::doShift(int shiftPosition, int shiftAmount)
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return;
    }
    int minIndex = -1;
    int maxIndex = -1;
    QScopedPointer<Mlt::Properties> markerList(m_producer->get_props(kShotcutMarkersProperty));
    if (markerList && markerList->is_valid()) {
        for (const auto i : std::as_const(m_keys)) {
            QScopedPointer<Mlt::Properties> markerProperties(
                markerList->get_props(qUtf8Printable(QString::number(i))));
            if (markerProperties && markerProperties->is_valid()) {
                Markers::Marker marker;
                propertiesToMarker(markerProperties.data(), marker, m_producer);
                if (!marker.clipBound && marker.start >= shiftPosition) {
                    marker.start += shiftAmount;
                    marker.end += shiftAmount;
                    markerToProperties(marker, markerProperties.data(), m_producer);
                    int markerIndex = keyIndex(i);
                    if (minIndex == -1 || markerIndex < minIndex)
                        minIndex = markerIndex;
                    if (maxIndex == -1 || markerIndex > maxIndex)
                        maxIndex = markerIndex;
                }
            }
        }
    }

    if (minIndex != -1) {
        QModelIndex startIndex = index(minIndex, COLUMN_START);
        QModelIndex endIndex = index(maxIndex, COLUMN_END);
        emit dataChanged(startIndex,
                         endIndex,
                         QVector<int>() << Qt::DisplayRole << StartRole << EndRole);
        emit modified();
        emit rangesChanged();
    }
}

/*!
    \qmlmethod void MarkersModel::move(int markerIndex, int start, int end)
    \brief Moves the marker at \a markerIndex so it spans \a start to \a end (in frames).
    For a point marker set \a end equal to \a start.
*/

void MarkersModel::move(int markerIndex, int start, int end)
{
    Mlt::Properties *markerProperties = getMarkerProperties(markerIndex);
    if (!markerProperties || !markerProperties->is_valid()) {
        LOG_ERROR() << "Marker does not exist" << markerIndex;
        delete markerProperties;
        return;
    }
    Markers::Marker oldMarker;
    propertiesToMarker(markerProperties, oldMarker, m_producer);
    Markers::Marker newMarker = oldMarker;
    newMarker.start = start;
    newMarker.end = end;

    delete markerProperties;
    update(markerIndex, newMarker);
}

/*!
    \qmlmethod void MarkersModel::setColor(int markerIndex, color color)
    \brief Sets the display \a color of the marker at \a markerIndex.
*/

void MarkersModel::setColor(int markerIndex, const QColor &color)
{
    Mlt::Properties *markerProperties = getMarkerProperties(markerIndex);
    if (!markerProperties || !markerProperties->is_valid()) {
        LOG_ERROR() << "Marker does not exist" << markerIndex;
        delete markerProperties;
        return;
    }
    Markers::Marker oldMarker;
    propertiesToMarker(markerProperties, oldMarker, m_producer);
    Markers::Marker newMarker = oldMarker;
    newMarker.color = color;

    delete markerProperties;
    update(markerIndex, newMarker);
}

/*!
    \qmlmethod void MarkersModel::clear()
    \brief Removes all markers from the timeline.
*/

void MarkersModel::clear()
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return;
    }

    Mlt::Properties *markersListProperties = m_producer->get_props(kShotcutMarkersProperty);
    if (!markersListProperties || !markersListProperties->is_valid()) {
        delete markersListProperties;
        return;
    } else {
        int count = markersListProperties->count();
        QList<Markers::Marker> markerList;
        for (int i = 0; i < count; i++) {
            Mlt::Properties *markerProperties = markersListProperties->get_props_at(i);
            if (markerProperties && markerProperties->is_valid()) {
                Markers::Marker marker;
                propertiesToMarker(markerProperties, marker, m_producer);
                markerList << marker;
            }
            delete markerProperties;
        }
        Markers::ClearCommand *command = new Markers::ClearCommand(*this, markerList);
        MAIN.undoStack()->push(command);
    }
    delete markersListProperties;
}

int MarkersModel::markerCount() const
{
    if (!m_producer || !m_producer->is_valid()) {
        return 0;
    }
    return m_keys.count();
}

int MarkersModel::keyIndex(int key) const
{
    int index = -1;
    for (int i = 0; i < m_keys.size(); i++) {
        if (m_keys[i] == key) {
            index = i;
            break;
        }
    }
    return index;
}

int MarkersModel::uniqueKey() const
{
    int key = 0;
    while (keyIndex(key) >= 0) {
        key++;
    }
    return key;
}

int MarkersModel::markerIndexForPosition(int position)
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return -1;
    }

    QScopedPointer<Mlt::Properties> markerList(m_producer->get_props(kShotcutMarkersProperty));
    if (markerList && markerList->is_valid()) {
        for (const auto i : std::as_const(m_keys)) {
            QScopedPointer<Mlt::Properties> marker(
                markerList->get_props(qUtf8Printable(QString::number(i))));
            if (marker && marker->is_valid()) {
                if (position == m_producer->time_to_frames(marker->get("start"))
                    || position == m_producer->time_to_frames(marker->get("end")))
                    return keyIndex(i);
            }
        }
    }
    return -1;
}

int MarkersModel::markerIndexForRange(int start, int end)
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return -1;
    }

    QScopedPointer<Mlt::Properties> markerList(m_producer->get_props(kShotcutMarkersProperty));
    if (markerList && markerList->is_valid()) {
        for (const auto i : std::as_const(m_keys)) {
            QScopedPointer<Mlt::Properties> marker(
                markerList->get_props(qUtf8Printable(QString::number(i))));
            if (marker && marker->is_valid()) {
                if (start == m_producer->time_to_frames(marker->get("start"))
                    && end == m_producer->time_to_frames(marker->get("end")))
                    return keyIndex(i);
            }
        }
    }
    return -1;
}

int MarkersModel::rangeMarkerIndexForPosition(int position)
{
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return -1;
    }

    QScopedPointer<Mlt::Properties> markerList(m_producer->get_props(kShotcutMarkersProperty));
    if (markerList && markerList->is_valid()) {
        for (const auto i : std::as_const(m_keys)) {
            QScopedPointer<Mlt::Properties> marker(
                markerList->get_props(qUtf8Printable(QString::number(i))));
            if (marker && marker->is_valid()) {
                int start = m_producer->time_to_frames(marker->get("start"));
                int end = m_producer->time_to_frames(marker->get("end"));
                if (position >= start && position <= end && start != end)
                    return keyIndex(i);
            }
        }
    }
    return -1;
}

/*!
    \qmlmethod int MarkersModel::nextMarkerPosition(int position)
    \brief Returns the start frame of the nearest marker after \a position,
    or \c -1 if no marker exists after that position.
*/

int MarkersModel::nextMarkerPosition(int position)
{
    int nextPosition = -1;
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return nextPosition;
    }
    QScopedPointer<Mlt::Properties> markerList(m_producer->get_props(kShotcutMarkersProperty));
    if (markerList && markerList->is_valid()) {
        for (const auto i : std::as_const(m_keys)) {
            QScopedPointer<Mlt::Properties> marker(
                markerList->get_props(qUtf8Printable(QString::number(i))));
            if (marker && marker->is_valid()) {
                int markerPosition = m_producer->time_to_frames(marker->get("start"));
                if (markerPosition > position
                    && (nextPosition == -1 || markerPosition < nextPosition)) {
                    nextPosition = markerPosition;
                }
                markerPosition = m_producer->time_to_frames(marker->get("end"));
                if (markerPosition > position
                    && (nextPosition == -1 || markerPosition < nextPosition)) {
                    nextPosition = markerPosition;
                }
            }
        }
    }
    return nextPosition;
}

/*!
    \qmlmethod int MarkersModel::prevMarkerPosition(int position)
    \brief Returns the start frame of the nearest marker before time \a position,
    or \c -1 if no marker exists before that position.
*/

int MarkersModel::prevMarkerPosition(int position)
{
    int prevPosition = -1;
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return prevPosition;
    }
    QScopedPointer<Mlt::Properties> markerList(m_producer->get_props(kShotcutMarkersProperty));
    if (markerList && markerList->is_valid()) {
        for (const auto i : std::as_const(m_keys)) {
            QScopedPointer<Mlt::Properties> marker(
                markerList->get_props(qUtf8Printable(QString::number(i))));
            if (marker && marker->is_valid()) {
                int markerPosition = m_producer->time_to_frames(marker->get("start"));
                if (markerPosition < position
                    && (prevPosition == -1 || markerPosition > prevPosition)) {
                    prevPosition = markerPosition;
                }
                markerPosition = m_producer->time_to_frames(marker->get("end"));
                if (markerPosition < position
                    && (prevPosition == -1 || markerPosition > prevPosition)) {
                    prevPosition = markerPosition;
                }
            }
        }
    }
    return prevPosition;
}

QModelIndex MarkersModel::modelIndexForRow(int row)
{
    return index(row, 0);
}

QMap<int, QString> MarkersModel::ranges()
{
    QMap<int, QString> result;
    if (!m_producer || !m_producer->is_valid())
        return result;
    QScopedPointer<Mlt::Properties> markerList(m_producer->get_props(kShotcutMarkersProperty));
    if (markerList && markerList->is_valid()) {
        for (const auto i : std::as_const(m_keys)) {
            QScopedPointer<Mlt::Properties> marker(
                markerList->get_props(qUtf8Printable(QString::number(i))));
            if (marker && marker->is_valid()) {
                Markers::Marker m;
                propertiesToMarker(marker.get(), m, m_producer);
                if (m.active && m.end > m.start) {
                    result[keyIndex(i)] = m.text;
                }
            }
        }
    }
    return result;
}

/*!
    \qmlproperty list<string> MarkersModel::recentColors
    \brief The list of recently used marker color strings, most-recent first.
*/

QStringList MarkersModel::recentColors()
{
    return m_recentColors.values();
}

QList<Markers::Marker> MarkersModel::getMarkers() const
{
    QList<Markers::Marker> markers;
    if (!m_producer || !m_producer->is_valid())
        return markers;
    QScopedPointer<Mlt::Properties> markerList(m_producer->get_props(kShotcutMarkersProperty));
    if (markerList && markerList->is_valid()) {
        for (const auto i : std::as_const(m_keys)) {
            QScopedPointer<Mlt::Properties> marker(
                markerList->get_props(qUtf8Printable(QString::number(i))));
            if (marker && marker->is_valid()) {
                Markers::Marker m;
                propertiesToMarker(marker.get(), m, m_producer);
                markers << m;
            }
        }
    }
    return markers;
}

QList<QColor> MarkersModel::allColors() const
{
    QList<QColor> result;
    for (auto &m : getMarkers()) {
        if (!result.contains(m.color)) {
            result << m.color;
        }
    }
    return result;
}

Mlt::Properties *MarkersModel::getMarkerProperties(int markerIndex)
{
    Mlt::Properties *markerProperties = nullptr;
    if (!m_producer || !m_producer->is_valid()) {
        LOG_ERROR() << "No producer";
        return markerProperties;
    }
    QModelIndex modelIndex = index(markerIndex, 0);
    if (!modelIndex.isValid()) {
        LOG_ERROR() << "Invalid Index: " << markerIndex;
        return markerProperties;
    }
    Mlt::Properties *markersListProperties = m_producer->get_props(kShotcutMarkersProperty);
    if (!markersListProperties || !markersListProperties->is_valid()) {
        LOG_ERROR() << "No Markers";
    } else {
        markerProperties = markersListProperties->get_props(
            qUtf8Printable(QString::number(m_keys[modelIndex.row()])));
        if (!markerProperties || !markerProperties->is_valid()) {
            LOG_ERROR() << "Marker does not exist" << modelIndex.row();
            delete markerProperties;
            markerProperties = nullptr;
        }
    }
    delete markersListProperties;
    return markerProperties;
}

void MarkersModel::updateRecentColors(const QColor &color)
{
    m_recentColors.insert(color.rgb(), color.name());
    Settings.setMarkerColor(color);
    emit recentColorsChanged();
}

int MarkersModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return markerCount();
}

int MarkersModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return COLUMN_COUNT;
}

QVariant MarkersModel::data(const QModelIndex &index, int role) const
{
    QVariant result;

    switch (role) {
    case Qt::ToolTipRole:
    case Qt::StatusTipRole:
    case Qt::DecorationRole:
    case Qt::FontRole:
    case Qt::TextAlignmentRole:
    case Qt::CheckStateRole:
    case Qt::SizeHintRole:
        return result;
    }

    if (!m_producer || !m_producer->is_valid()) {
        LOG_DEBUG() << "No Producer: " << index.row() << index.column() << role;
        return result;
    }
    if (!index.isValid() || index.column() < 0 || index.column() >= COLUMN_COUNT || index.row() < 0
        || index.row() >= markerCount()) {
        LOG_ERROR() << "Invalid Index: " << index.row() << index.column() << role;
        return result;
    }
    Mlt::Properties *markersListProperties = m_producer->get_props(kShotcutMarkersProperty);
    if (!markersListProperties || !markersListProperties->is_valid()) {
        LOG_DEBUG() << "No Markers: " << index.row() << index.column() << role;
        delete markersListProperties;
        return result;
    }
    Mlt::Properties *markerProperties = markersListProperties->get_props(
        qUtf8Printable(QString::number(m_keys[index.row()])));
    if (!markerProperties || !markerProperties->is_valid()) {
        LOG_DEBUG() << "Marker does not exist: " << index.row() << index.column() << role
                    << m_keys[index.row()];
        delete markerProperties;
        delete markersListProperties;
        return result;
    }

    Markers::Marker marker;
    propertiesToMarker(markerProperties, marker, m_producer);
    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case COLUMN_COLOR:
            result = marker.color;
            break;
        case COLUMN_NAME:
            result = marker.text;
            break;
        case COLUMN_START:
            result = QString(m_producer->frames_to_time(marker.start, Settings.timeFormat()));
            break;
        case COLUMN_END:
            result = QString(m_producer->frames_to_time(marker.end, Settings.timeFormat()));
            break;
        case COLUMN_DURATION:
            result = QString(
                m_producer->frames_to_time(marker.end - marker.start, Settings.timeFormat()));
            break;
        default:
            LOG_ERROR() << "Invalid Column" << index.column() << role;
            break;
        }
        break;
    case Qt::BackgroundRole:
        if (index.column() == COLUMN_COLOR) {
            result = marker.color;
        }
        break;
    case Qt::ForegroundRole:
        if (index.column() == COLUMN_COLOR) {
            // Pick a contrasting color
            if (marker.color.value() < 127) {
                result = QColor(Qt::white);
            } else {
                result = QColor(Qt::black);
            }
        }
        break;
    case TextRole:
        result = marker.text;
        break;
    case StartRole:
        result = marker.start;
        break;
    case EndRole:
        result = marker.end;
        break;
    case ChapterRole:
        result = marker.chapter;
        break;
    case ClipBoundRole:
        result = marker.clipBound;
        break;
    case ActiveRole:
        result = marker.active;
        break;
    case ColorRole:
        result = marker.color;
        break;
    default:
        LOG_ERROR() << "Invalid Role" << index.row() << index.column() << roleNames()[role] << role;
        break;
    }
    delete markersListProperties;
    delete markerProperties;
    return result;
}

QVariant MarkersModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == Qt::DisplayRole && orientation == Qt::Horizontal) {
        switch (section) {
        case COLUMN_COLOR:
            return tr("Color");
        case COLUMN_NAME:
            return tr("Name");
        case COLUMN_START:
            return tr("Start");
        case COLUMN_END:
            return tr("End");
        case COLUMN_DURATION:
            return tr("Duration");
        default:
            break;
        }
    }
    return QVariant();
}

QModelIndex MarkersModel::index(int row, int column, const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    if (column < 0 || column >= COLUMN_COUNT || row < 0 || row >= markerCount())
        return QModelIndex();
    return createIndex(row, column, (int) 0);
}

QModelIndex MarkersModel::parent(const QModelIndex &index) const
{
    Q_UNUSED(index)
    return QModelIndex();
}

QHash<int, QByteArray> MarkersModel::roleNames() const
{
    QHash<int, QByteArray> roles = QAbstractItemModel::roleNames();
    roles[TextRole] = "text";
    roles[StartRole] = "start";
    roles[EndRole] = "end";
    roles[ColorRole] = "color";
    roles[ChapterRole] = "chapter";
    roles[ClipBoundRole] = "clipBound";
    roles[ActiveRole] = "active";
    return roles;
}
