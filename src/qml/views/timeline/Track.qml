/*
 * Copyright (c) 2013-2026 Meltytech, LLC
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
import QtQml.Models
import QtQuick
import "Track.js" as Logic

Rectangle {
    id: trackRoot

    property alias model: trackModel.model
    property alias rootIndex: trackModel.rootIndex
    property bool isAudio
    property real timeScale: 1
    property bool placeHolderAdded: false
    property bool isCurrentTrack: false
    property bool isLocked: false
    property alias clipCount: repeater.count
    property bool isMute: false
    property int contentFrames: 0
    property int relayoutFrom: -1
    property int relayoutThrough: -1
    property bool layoutReady: false
    property var selectedClipsByTrack

    signal clipClicked(var clip, var track, var mouse)
    signal clipRightClicked(var clip, var track, var mouse)
    signal clipDragged(var clip, int x, int y)
    signal clipDropped(var clip)
    signal clipDraggedToTrack(var clip, int direction)
    signal checkSnap(var clip)

    function redrawWaveforms(force) {
        for (var i = 0; i < repeater.count; i++) {
            var clip = repeater.itemAt(i);
            if (clip && (force || !clip.elided))
                clip.generateWaveform(force);
        }
    }

    function remakeWaveforms(force) {
        for (var i = 0; i < repeater.count; i++)
            timeline.remakeAudioLevels(trackRoot.DelegateModel.itemsIndex, i, force);
    }

    function updateThumbnails(clipIndex) {
        if (clipIndex >= 0 && clipIndex < repeater.count)
            repeater.itemAt(clipIndex).updateThumbnails();
    }

    function snapClip(clip) {
        Logic.snapClip(clip, repeater, layoutReady && relayoutFrom < 0 && !placeHolderAdded);
    }

    function snapDrop(clip) {
        Logic.snapDrop(clip, repeater);
    }

    function clipAt(index) {
        return repeater.itemAt(index);
    }

    function scheduleClipLayout(index, through = index) {
        const first = placeHolderAdded ? 0 : Math.max(0, index);
        relayoutThrough = Math.max(relayoutThrough, placeHolderAdded ? repeater.count : through);
        if (relayoutFrom < 0) {
            relayoutFrom = first;
            Qt.callLater(trackRoot.applyClipLayout);
        } else {
            relayoutFrom = Math.min(relayoutFrom, first);
        }
    }

    function applyClipLayout() {
        const n = repeater.count;
        const dirtyEnd = relayoutThrough;
        let preserveSuffix = layoutReady && !placeHolderAdded;
        let first = preserveSuffix ? Math.min(relayoutFrom, n) : 0;
        relayoutFrom = -1;
        relayoutThrough = -1;
        let frame = 0;
        if (first > 0) {
            const previous = repeater.itemAt(first - 1);
            if (previous && previous.hasLaidOutStart)
                frame = previous.laidOutStart + previous.clipDuration;
            else {
                first = 0;
                preserveSuffix = false;
            }
        }
        for (let i = first; i < n; i++) {
            const clip = repeater.itemAt(i);
            // A missing delegate would drop its duration and pull later clips left.
            // onItemAdded schedules the next pass.
            if (!clip) {
                layoutReady = false;
                return;
            }
            // Skip the placeholder before a clip dragged to another track; its duration role may be unset.
            if (placeHolderAdded && clip.isBlank && i + 1 < n) {
                const next = repeater.itemAt(i + 1);
                if (!next) {
                    layoutReady = false;
                    return;
                }
                if (next.parent !== clipRow)
                    continue;
            }
            const start = frame;
            // After the last edited row, the first matching prefix fixes the
            // positions and the total duration of the entire unchanged suffix.
            if (preserveSuffix && i > dirtyEnd && clip.hasLaidOutStart
                    && clip.laidOutStart === start)
                return;
            // Playlist start is the sum of entry lengths, including a transition
            // and the clips shortened on either side of it.
            frame += clip.clipDuration;
            // Do not assign clipStart. That removes its binding.
            if (!clip.hasLaidOutStart || clip.laidOutStart !== start) {
                clip.laidOutStart = start;
                clip.hasLaidOutStart = true;
            }
        }
        contentFrames = frame;
        layoutReady = true;
    }

    color: 'transparent'
    width: clipRow.width
    onPlaceHolderAddedChanged: scheduleClipLayout(0, repeater.count)
    onRootIndexChanged: scheduleClipLayout(0, repeater.count)
    onIsMuteChanged: {
        if (!isMute)
            redrawWaveforms(true);
    }

    DelegateModel {
        id: trackModel

        Clip {
            clipName: model.name ?? ""
            clipComment: model.comment ?? ""
            clipResource: model.resource ?? ""
            clipDuration: model.duration ?? 0
            mltService: model.mlt_service ?? ""
            inPoint: model.in ?? 0
            outPoint: model.out ?? 0
            // model.start until the prefix sum is stored. Assigning clipStart
            // would drop this binding. hasLaidOutStart stops later row moves
            // from reading StartRole again.
            clipStart: hasLaidOutStart ? laidOutStart : (model.start ?? 0)
            // originalClipIndex is assigned on press, so it no longer follows the row.
            onClipDurationChanged: trackRoot.scheduleClipLayout(readonlyClipIndex)
            isBlank: model.blank ?? false
            isAudio: model.audio ?? false
            isTransition: model.isTransition ?? false
            isAdjustment: model.isAdjustment ?? false
            isFiltered: model.filtered ?? false
            height: trackRoot.height
            trackIndex: trackRoot.DelegateModel.itemsIndex
            fadeIn: model.fadeIn ?? 0
            fadeOut: model.fadeOut ?? 0
            gain: model.gain ?? 0
            adjustGainEnabled: model.gainEnabled ?? 0
            hash: model.hash ?? 0
            speed: model.speed ?? 1
            audioIndex: model.audioIndex ?? ""
            group: model.group ?? -1
            selected: trackRoot.selectedClipsByTrack?.get(trackIndex)?.has(index) ?? false
            isTrackMute: trackRoot.isMute
            onClicked: (clip, mouse) => {
                trackRoot.clipClicked(clip, trackRoot, mouse);
            }
            onClipRightClicked: (clip, mouse) => trackRoot.clipRightClicked(clip, trackRoot, mouse)
            onMoved: clip => {
                var fromTrack = clip.originalTrackIndex;
                var toTrack = clip.trackIndex;
                var clipIndex = clip.originalClipIndex;
                var selection = timeline.selection;
                var frame = Math.round(clip.x / timeScale);
                // Workaround moving multiple clips on the same track with ripple on
                if (fromTrack === toTrack && settings.timelineRipple && selection.length > 1) {
                    // Use the left-most clip
                    var clipIndexChanged = false;
                    for (var i = 0; i < selection.length; i++) {
                        if (selection[i].y === fromTrack && selection[i].x < clipIndex) {
                            clipIndex = selection[i].x;
                            clipIndexChanged = true;
                        }
                    }
                    if (clipIndexChanged)
                        frame = Math.round((clipAt(clipIndex).x + clip.x - clip.originalX) / timeScale);
                }
                if (placeHolderAdded) {
                    placeHolderAdded = false;
                    root.resetDrag();
                    // Remove the visual-only placeholder to resync DelegateModel before model mutation
                    trackModel.items.remove(clip.originalClipIndex);
                }
                if (!timeline.moveClip(fromTrack, toTrack, clipIndex, frame, settings.timelineRipple)) {
                    clip.x = clip.originalX;
                    clip.trackIndex = clip.originalTrackIndex;
                    multitrack.reload(true);
                }
            }
            onDragged: (clip, mouse) => {
                if (settings.timelineDragScrub) {
                    root.stopScrolling = false;
                    timeline.position = Math.round(clip.x / timeScale);
                }
                // Snap if Alt key is not down.
                if (!(mouse.modifiers & Qt.AltModifier) && settings.timelineSnap)
                    trackRoot.checkSnap(clip);

                // Prevent dragging left of multitracks origin.
                clip.x = Math.max(0, clip.x);
                var mapped = trackRoot.mapFromItem(clip, mouse.x, mouse.y);
                trackRoot.clipDragged(clip, mapped.x, mapped.y);
                // Show distance moved as time in a "bubble" help.
                var delta = Math.round(clip.x / timeScale) - model.start;
                var s = application.timeFromFrames(Math.abs(delta));
                // remove leading zeroes
                if (s.substring(0, 3) === '00:')
                    s = s.substring(3);
                s = ((delta < 0) ? '-' : (delta > 0) ? '+' : '') + s;
                bubbleHelp.show(s);
            }
            onTrimmingIn: (clip, delta, mouse) => {
                if (clip.isTransition) {
                    // Require 2 accumulated drag-frames per 1 frame applied to each side.
                    const halfDelta = clip.originalX >= 2 ? 1 : clip.originalX <= -2 ? -1 : 0;
                    if (halfDelta !== 0) {
                        if (timeline.resizeTransition(trackRoot.DelegateModel.itemsIndex, clip.DelegateModel.itemsIndex, halfDelta)) {
                            clip.originalX -= halfDelta * 2;
                            const s = application.timeFromFrames(clip.clipDuration);
                            bubbleHelp.show(s.substring(3));
                        } else {
                            clip.originalX -= delta;
                        }
                    }
                    return;
                }
                const originalDelta = delta;
                const roll = mouse.modifiers & Qt.ControlModifier;
                const ripple = !roll && (settings.timelineRipple || (mouse.modifiers & Qt.ShiftModifier));
                if (settings.timelineDragScrub) {
                    root.stopScrolling = false;
                    timeline.position = Math.round(clip.x / timeScale) + (delta > 0 ? 1 : 0);
                } else if (!(mouse.modifiers & Qt.AltModifier) && settings.timelineSnap && !ripple) {
                    delta = Logic.snapTrimIn(clip, delta, root, trackRoot.DelegateModel.itemsIndex);
                }
                if (delta !== 0) {
                    if (timeline.trimClipIn(trackRoot.DelegateModel.itemsIndex, clip.DelegateModel.itemsIndex, clip.originalClipIndex, delta, ripple, roll)) {
                        // Show amount trimmed as a time in a "bubble" help.
                        var s = application.timeFromFrames(Math.abs(clip.originalX));
                        s = '%1%2 = %3'.arg((clip.originalX < 0) ? '-' : (clip.originalX > 0) ? '+' : '').arg(s.substring(3)).arg(application.timeFromFrames(clipDuration));
                        bubbleHelp.show(s);
                    } else {
                        clip.originalX -= originalDelta;
                    }
                } else {
                    clip.originalX -= originalDelta;
                }
            }
            onTrimmedIn: clip => {
                if (clip.isTransition) {
                    bubbleHelp.hide();
                    timeline.commitTrimCommand();
                    return;
                }
                multitrack.notifyClipIn(trackRoot.DelegateModel.itemsIndex, clip.DelegateModel.itemsIndex);
                // Notify out point of clip A changed when trimming to add a transition.
                if (clip.DelegateModel.itemsIndex > 1 && repeater.itemAt(clip.DelegateModel.itemsIndex - 1).isTransition)
                    multitrack.notifyClipOut(trackRoot.DelegateModel.itemsIndex, clip.DelegateModel.itemsIndex - 2);
                bubbleHelp.hide();
                timeline.commitTrimCommand();
            }
            onTrimmingOut: (clip, delta, mouse) => {
                if (clip.isTransition) {
                    // Require 2 accumulated drag-frames per 1 frame applied to each side.
                    const halfDelta = clip.originalX >= 2 ? 1 : clip.originalX <= -2 ? -1 : 0;
                    if (halfDelta !== 0) {
                        if (timeline.resizeTransition(trackRoot.DelegateModel.itemsIndex, clip.DelegateModel.itemsIndex, halfDelta)) {
                            clip.originalX -= halfDelta * 2;
                            const s = application.timeFromFrames(clip.clipDuration);
                            bubbleHelp.show(s.substring(3));
                        } else {
                            clip.originalX -= delta;
                        }
                    }
                    return;
                }
                const originalDelta = delta;
                const roll = mouse.modifiers & Qt.ControlModifier;
                const ripple = !roll && (settings.timelineRipple || (mouse.modifiers & Qt.ShiftModifier));
                if (settings.timelineDragScrub) {
                    root.stopScrolling = false;
                    timeline.position = Math.round((clip.x + clip.width) / timeScale) - (delta > 0 ? 2 : 0);
                } else if (!(mouse.modifiers & Qt.AltModifier) && settings.timelineSnap && !ripple) {
                    delta = Logic.snapTrimOut(clip, delta, root, trackRoot.DelegateModel.itemsIndex);
                }
                if (delta !== 0) {
                    if (timeline.trimClipOut(trackRoot.DelegateModel.itemsIndex, clip.DelegateModel.itemsIndex, delta, ripple, roll)) {
                        // Show amount trimmed as a time in a "bubble" help.
                        var s = application.timeFromFrames(Math.abs(clip.originalX));
                        s = '%1%2 = %3'.arg((clip.originalX < 0) ? '+' : (clip.originalX > 0) ? '-' : '').arg(s.substring(3)).arg(application.timeFromFrames(clipDuration));
                        bubbleHelp.show(s);
                    } else {
                        clip.originalX -= originalDelta;
                    }
                } else {
                    clip.originalX -= originalDelta;
                }
            }
            onTrimmedOut: clip => {
                if (clip.isTransition) {
                    bubbleHelp.hide();
                    timeline.commitTrimCommand();
                    return;
                }
                multitrack.notifyClipOut(trackRoot.DelegateModel.itemsIndex, clip.DelegateModel.itemsIndex);
                // Notify in point of clip B changed when trimming to add a transition.
                if (clip.DelegateModel.itemsIndex + 2 < repeater.count && repeater.itemAt(clip.DelegateModel.itemsIndex + 1).isTransition)
                    multitrack.notifyClipIn(trackRoot.DelegateModel.itemsIndex, clip.DelegateModel.itemsIndex + 2);
                bubbleHelp.hide();
                timeline.commitTrimCommand();
            }
            onDraggedToTrack: (clip, direction) => {
                if (!placeHolderAdded) {
                    placeHolderAdded = true;
                    trackModel.items.insert(clip.DelegateModel.itemsIndex, {
                        "name": '',
                        "resource": '',
                        "duration": clip.clipDuration,
                        "start": clip.clipStart,
                        "mlt_service": '<producer',
                        "in": 0,
                        "out": clip.clipDuration - 1,
                        "blank": true,
                        "audio": false,
                        "isTransition": false,
                        "fadeIn": 0,
                        "fadeOut": 0,
                        "gain": 0,
                        "hash": '',
                        "speed": 1
                    });
                }
            }
            onDropped: clip => {
                timeline.selection = [];
                if (placeHolderAdded) {
                    placeHolderAdded = false;
                    trackModel.items.remove(clip.originalClipIndex);
                }
            }
            Component.onCompleted: {
                moved.connect(trackRoot.clipDropped);
                dropped.connect(trackRoot.clipDropped);
                draggedToTrack.connect(trackRoot.clipDraggedToTrack);
            }
        }
    }

    Connections {
        target: multitrack

        function onRowsMoved(source, first, last, destination, row) {
            const track = trackModel.rootIndex.row;
            const fromTrack = source.valid && source.row === track;
            const toTrack = destination.valid && destination.row === track;
            if (fromTrack && toTrack)
                trackRoot.scheduleClipLayout(Math.min(first, row), Math.max(last, row));
            else if (fromTrack)
                trackRoot.scheduleClipLayout(first, last);
            else if (toTrack)
                trackRoot.scheduleClipLayout(row, row + last - first);
        }
    }

    Item {
        id: clipRow

        height: parent.height
        width: Math.max(1, trackRoot.contentFrames * trackRoot.timeScale)

        Repeater {
            id: repeater

            model: trackModel
            onItemAdded: (index, item) => {
                // Inserting before an already dirty row shifts that row's index.
                if (index <= trackRoot.relayoutThrough)
                    ++trackRoot.relayoutThrough;
                trackRoot.scheduleClipLayout(index);
            }
            onItemRemoved: (index, item) => trackRoot.scheduleClipLayout(index)
        }
    }
}
