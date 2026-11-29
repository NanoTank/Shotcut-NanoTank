// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#include "src/docks/timelinedock.h"
#include "src/commands/timelinecommands.h"
#include "src/controllers/filtercontroller.h"
#include "src/qmltypes/qmlfilter.h"
#include <MltChain.h>
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include "src/shotcut_mlt_properties.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QClipboard>
#include <QMimeData>
#include <QDialog>
#include <QFile>
#include <QFileDialog>
#include <QLineEdit>
#include <QEventLoop>
#include <QListWidget>
#include <QJsonArray>
#include <QJsonDocument>
#include <QInputDialog>
#include <QMessageBox>
#include <QMenu>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWidget>
#include <QSlider>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QUndoStack>
#include <functional>
#include <memory>
#include <stdexcept>

namespace {
void require(bool value, const char *message)
{
    if (!value)
        throw std::runtime_error(message);
}

template<typename T>
T *control(QObject *parent, const char *name = "")
{
    auto child = parent->findChild<T *>(QString::fromLatin1(name));
    require(child, name);
    return child;
}

void modal(std::function<void(QDialog *)> interact, std::exception_ptr &failure)
{
    QTimer::singleShot(0, qApp, [interact = std::move(interact), &failure] {
        auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        try {
            require(dialog, "active modal dialog");
            interact(dialog);
        } catch (...) {
            failure = std::current_exception();
            if (dialog)
                dialog->reject();
        }
    });
}

QList<QList<int>> state(MultitrackModel &model)
{
    QList<QList<int>> result;
    auto tractor = model.tractor();
    for (int i = 0; i < tractor->filter_count(); ++i) {
        const std::unique_ptr<Mlt::Filter> filter(tractor->filter(i));
        if (!qstrcmp(filter->get("mlt_service"), "nanotank_camera_flash"))
            result.append({filter->get_int("peak"), filter->get_int("duration"),
                           filter->get_int("intensity"), filter->get_int("gain")});
    }
    std::sort(result.begin(), result.end(), [](const auto &a, const auto &b) { return a.first() < b.first(); });
    return result;
}
void mouse(QQuickWidget *view, QEvent::Type type, const QPointF &position,
           Qt::MouseButton button, Qt::MouseButtons buttons)
{
    QMouseEvent event(type, position, position, view->mapToGlobal(position.toPoint()),
                      button, buttons, Qt::NoModifier);
    QCoreApplication::sendEvent(view, &event);
}

} // namespace

void cameraFlashSelfTest(MainWindow *window)
{
    QTimer::singleShot(500, window, [window] {
        try {
            auto dock = window->timelineDock();
            auto model = dock->model();
            auto stack = window->undoStack();
            dock->show();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "load Timeline");
            model->createIfNeeded();
            const int track = model->bottomVideoTrackIndex();
            const auto work = qEnvironmentVariable("NANOTANK_INTEGRATION_WORK");
            const auto source = work + "/anchor-source.mkv";
            Mlt::Producer a(MLT.profile(), "color", "#803020");
            Mlt::Chain b(MLT.profile(), "avformat", qUtf8Printable(source));
            a.set("length", 25);
            a.set_in_and_out(0, 24);
            b.set_in_and_out(10, 34);
            require(model->appendClip(track, a, false) == 0, "append A");
            require(model->appendClip(track, b, false) == 1, "append B");
            model->setTrackLock(track, true);
            require(window->saveXML(work + "/base.mlt"), "save initial timeline");
            window->setWindowModified(false);
            require(window->open(work + "/base.mlt", nullptr, false, true), "open initial timeline");
            const auto geometry = [&] {
                auto first = model->getClipInfo(track, 0);
                auto second = model->getClipInfo(track, 1);
                const auto mltIndex = model->trackList().at(track).mlt_index;
                const std::unique_ptr<Mlt::Producer> trackProducer(model->tractor()->track(mltIndex));
                require(trackProducer && trackProducer->get_int(kTrackLockProperty), "track remains locked");
                require(first && second && first->start == 0 && second->start == 25
                            && first->frame_count == 25 && second->frame_count == 25
                            && model->tractor()->get_length() == 50,
                        "clip geometry");
            };
            const auto runModal = [&](auto activate, auto interact) {
                std::exception_ptr failure;
                modal(interact, failure);
                activate();
                if (failure)
                    std::rethrow_exception(failure);
            };
            const auto soundPath = work + "/custom shutter.wav";
            const auto chooseSound = [&](QDialog *editor) {
                runModal([&] { control<QPushButton>(editor, "cameraFlashBrowseSound")->click(); },
                         [&](QDialog *prompt) {
                             auto picker = qobject_cast<QFileDialog *>(prompt);
                             require(picker, "shutter sound picker");
                             picker->selectFile(soundPath);
                             require(QMetaObject::invokeMethod(picker, "accept"), "select WAV file");
                         });
                require(control<QLineEdit>(editor, "cameraFlashSoundPath")->text() == soundPath,
                        "custom shutter path selected");
            };
            const auto insert = control<QAction>(dock, "timelineInsertCameraFlash");
            const auto manage = control<QAction>(dock, "timelineManageCameraFlashes");
            require(insert->text() == QStringLiteral("Foto-Blitz einfügen…"), "German menu");
            window->seekTimeline(25);
            QEventLoop seek;
            QTimer::singleShot(300, &seek, &QEventLoop::quit);
            seek.exec();
            require(dock->position() == 25, "seek timeline playhead");
            runModal([&] { insert->trigger(); }, [&](QDialog *dialog) {
                require(control<QSpinBox>(dialog, "cameraFlashPeak")->value() == 25,
                        "playhead default");
                require(control<QComboBox>(dialog, "cameraFlashBinding")->currentIndex() == 0,
                        "new flash is clip-bound by default");
                require(control<QLineEdit>(dialog, "cameraFlashSoundPath")->text().isEmpty()
                            && !control<QSpinBox>(dialog, "cameraFlashGain")->isEnabled(),
                        "new flash has no shutter sound");
                const auto preset = control<QComboBox>(dialog, "cameraFlashPreset");
                preset->setCurrentIndex(2);
                require(QMetaObject::invokeMethod(preset, "activated", Q_ARG(int, 2)),
                        "choose Transition preset");
                const auto namePreset = [](QDialog *prompt) {
                    auto input = qobject_cast<QInputDialog *>(prompt);
                    require(input, "preset name prompt");
                    input->setTextValue("Camera flash test");
                    input->accept();
                };
                std::exception_ptr presetFailure;
                auto savePreset = control<QPushButton>(dialog, "cameraFlashSavePreset");
                runModal([&] { savePreset->click(); }, namePreset);
                require(preset->count() == 5, "save user preset");
                const auto duration = control<QSpinBox>(dialog, "cameraFlashDuration");
                duration->setValue(7);
                runModal([&] { savePreset->click(); }, [&](QDialog *prompt) {
                    modal([](QDialog *question) {
                        auto confirmation = qobject_cast<QMessageBox *>(question);
                        require(confirmation, "overwrite confirmation");
                        confirmation->button(QMessageBox::Yes)->click();
                    }, presetFailure);
                    namePreset(prompt);
                });
                if (presetFailure)
                    std::rethrow_exception(presetFailure);
                duration->setValue(3);
                require(QMetaObject::invokeMethod(preset, "activated", Q_ARG(int, 4))
                            && duration->value() == 7, "load overwritten user preset");
                auto removePreset = control<QPushButton>(dialog, "cameraFlashDeletePreset");
                runModal([&] { removePreset->click(); }, [](QDialog *prompt) {
                    auto confirmation = qobject_cast<QMessageBox *>(prompt);
                    require(confirmation, "delete preset confirmation");
                    confirmation->button(QMessageBox::Yes)->click();
                });
                require(preset->count() == 4, "delete user preset");
                require(QMetaObject::invokeMethod(preset, "activated", Q_ARG(int, 2)),
                        "reload Transition preset");
                chooseSound(dialog);
                dialog->accept();
            });
            const QList<int> initial{25, 5, 100, -3};
            const QList<int> edited{20, 7, 82, -6};
            require(state(*model) == QList<QList<int>>{initial}, "insert Transition preset");
            geometry();
            stack->undo();
            require(state(*model).isEmpty(), "undo insertion");
            stack->redo();
            require(state(*model) == QList<QList<int>>{initial}, "redo insertion");
            runModal([&] { manage->trigger(); }, [&](QDialog *dialog) {
                runModal([&] { control<QPushButton>(dialog, "cameraFlashEdit")->click(); },
                         [&](QDialog *editor) {
                    control<QSpinBox>(editor, "cameraFlashPeak")->setValue(20);
                    control<QSpinBox>(editor, "cameraFlashDuration")->setValue(7);
                    control<QSpinBox>(editor, "cameraFlashIntensity")->setValue(82);
                    control<QSpinBox>(editor, "cameraFlashGain")->setValue(-6);
                    editor->accept();
                });
                runModal([&] { control<QPushButton>(dialog, "cameraFlashDuplicate")->click(); },
                         [&](QDialog *editor) {
                    require(control<QLineEdit>(editor, "cameraFlashSoundPath")->text() == soundPath,
                            "duplicated event sound");
                    control<QSpinBox>(editor, "cameraFlashPeak")->setValue(25);
                    control<QSpinBox>(editor, "cameraFlashIntensity")->setValue(100);
                    editor->accept();
                });
                auto list = dialog->findChild<QListWidget *>();
                require(list && list->count() == 2, "independent duplicate");
                list->setCurrentRow(0);
                control<QPushButton>(dialog, "cameraFlashCopy")->click();
                runModal([&] { control<QPushButton>(dialog, "cameraFlashPaste")->click(); },
                         [&](QDialog *editor) {
                    require(control<QSpinBox>(editor, "cameraFlashIntensity")->value() == 82,
                            "copied event parameters");
                    require(control<QLineEdit>(editor, "cameraFlashSoundPath")->text() == soundPath,
                            "copied event sound");
                    editor->reject();
                });
                control<QPushButton>(dialog, "cameraFlashDelete")->click();
                require(list->count() == 1, "delete selected event");
                dialog->reject();
            });
            const QList<int> duplicate{25, 7, 100, -6};
            require(state(*model) == QList<QList<int>>{duplicate}, "deleted event absent");
            stack->undo();
            require(state(*model) == QList<QList<int>>{edited, duplicate}, "undo deletion");
            stack->undo();
            require(state(*model) == QList<QList<int>>{edited}, "undo duplication");
            stack->undo();
            require(state(*model) == QList<QList<int>>{initial}, "undo edit and move");
            stack->redo();
            stack->redo();
            stack->redo();
            require(state(*model) == QList<QList<int>>{duplicate}, "redo all operations");
            geometry();

            const auto view = dock->findChild<QQuickWidget *>();
            require(view && view->rootObject(), "timeline QML loaded");
            const auto bar = control<QQuickItem>(view->rootObject(), "cameraFlashBar");
            const auto flick = control<QQuickItem>(view->rootObject(), "timelineTracksFlickable");
            require(bar->isVisible() && bar->height() == 24, "camera flash row visible");
            auto markers = [&] {
                QList<QQuickItem *> items;
                for (auto item : bar->childItems())
                    if (item->objectName() == "cameraFlashMarker")
                        items.append(item);
                return items;
            };
            const auto zoom = dock->findChild<QSlider *>();
            require(zoom, "timeline zoom slider");
            zoom->setValue(zoom->minimum());
            require(markers().size() == 1 && markers()[0]->width() >= 20, "minimum zoom marker");
            stack->undo();
            require(markers().size() == 2 && bar->height() == 48, "close flashes in separate rows");
            stack->redo();

            zoom->setValue(zoom->maximum());
            QCoreApplication::processEvents();
            flick->setProperty("contentX", 300.0);
            QCoreApplication::processEvents();
            require(qAbs(bar->property("scrollX").toDouble() - 300.0) < .01, "scroll tracks and flashes");
            const auto marker = markers().value(0);
            require(marker && qAbs(marker->x() + marker->width() / 2
                                   - (25 * model->scaleFactor() - 300)) < .01,
                    "marker aligned to peak at maximum zoom");
            const auto point = marker->mapToScene(QPointF(marker->width() / 2, marker->height() / 2));
            mouse(view, QEvent::MouseButtonPress, point, Qt::LeftButton, Qt::LeftButton);
            mouse(view, QEvent::MouseButtonRelease, point, Qt::LeftButton, Qt::NoButton);
            require(!bar->property("selectedId").toString().isEmpty(), "mouse selects flash");
            runModal([&] {
                mouse(view, QEvent::MouseButtonDblClick, point, Qt::LeftButton, Qt::LeftButton);
                mouse(view, QEvent::MouseButtonRelease, point, Qt::LeftButton, Qt::NoButton);
            }, [&](QDialog *editor) {
                require(control<QSpinBox>(editor, "cameraFlashPeak")->value() == 25, "marker editor peak");
                editor->reject();
            });

            const auto end = point + QPointF(3 * model->scaleFactor(), 0);
            mouse(view, QEvent::MouseButtonPress, point, Qt::LeftButton, Qt::LeftButton);
            mouse(view, QEvent::MouseMove, end, Qt::NoButton, Qt::LeftButton);
            mouse(view, QEvent::MouseButtonRelease, end, Qt::LeftButton, Qt::NoButton);
            require(state(*model).first().first() == 28, "frame-exact drag from marker");
            require(window->saveXML(work + "/camera-flash-moved.mlt"), "save moved flash");
            stack->undo();
            require(state(*model) == QList<QList<int>>{duplicate} && markers().size() == 1,
                    "undo marker move");
            stack->redo();
            require(state(*model).first().first() == 28, "redo marker move");
            stack->undo();

            const auto contextAction = [&](QQuickItem *item, const QString &label,
                                           std::function<void(QDialog *)> interact = {}) {
                require(item, "context menu marker");
                const auto position = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
                std::exception_ptr failure;
                bool triggered = false;
                QTimer timer;
                timer.setSingleShot(true);
                QObject::connect(&timer, &QTimer::timeout, &timer, [&] {
                    const auto popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                    if (!popup)
                        return;
                    const auto actions = popup->actions();
                    popup->close();
                    for (auto action : actions) {
                        if (action->text() == label) {
                            triggered = true;
                            if (interact)
                                modal(interact, failure);
                            action->trigger();
                            break;
                        }
                    }
                });
                timer.start(0);
                mouse(view, QEvent::MouseButtonPress, position, Qt::RightButton, Qt::RightButton);
                mouse(view, QEvent::MouseButtonRelease, position, Qt::RightButton, Qt::NoButton);
                require(triggered, "flash context menu action");
                if (failure)
                    std::rethrow_exception(failure);
            };
            contextAction(markers().value(0), QStringLiteral("Kopieren"));
            require(QApplication::clipboard()->mimeData()
                        ->hasFormat("application/x-shotcut-camera-flash"),
                    "context menu copies flash");
            for (int frame : {26, 27}) {
                contextAction(markers().value(0), QStringLiteral("Duplizieren…"), [=](QDialog *editor) {
                    control<QSpinBox>(editor, "cameraFlashPeak")->setValue(frame);
                    editor->accept();
                });
            }
            require(markers().size() == 3, "nearby markers separate at maximum zoom");
            zoom->setValue(zoom->minimum());
            require(markers().size() == 2 && markers().last()->property("grouped").toBool(),
                    "tight group occupies only two rows");
            zoom->setValue(zoom->maximum());
            QCoreApplication::processEvents();
            flick->setProperty("contentX", 300.0);
            QCoreApplication::processEvents();
            contextAction(markers().last(), QStringLiteral("Löschen"));
            require(state(*model).size() == 2, "context deletes only the target flash");
            stack->undo();
            require(state(*model).size() == 3, "undo context delete");
            stack->undo();
            stack->undo();
            require(state(*model) == QList<QList<int>>{duplicate}, "undo both context duplicates");

            const auto path = work + "/camera-flash.mlt";
            require(window->saveXML(path), "save Camera Flash project");
            window->setWindowModified(false);
            require(window->open(path, nullptr, false, true), "reopen Camera Flash project");
            require(state(*model) == QList<QList<int>>{duplicate}, "reloaded Camera Flash state");
            require(window->saveXML(work + "/camera-flash-roundtrip.mlt"), "save reopened flash");
            geometry();
            require(bar->isVisible() && markers().size() == 1, "marker after reopening");
            model->setTrackLock(track, false);
            auto &markerModel = *dock->markersModel();
            const auto wait = [] {
                QEventLoop loop;
                QTimer::singleShot(160, &loop, &QEventLoop::quit);
                loop.exec();
            };
            const auto insertFlash = [&](int peak, bool absolute = false) {
                window->seekTimeline(peak);
                dock->onSeeked(peak);
                runModal([&] { insert->trigger(); }, [&](QDialog *dialog) {
                    require(control<QSpinBox>(dialog, "cameraFlashPeak")->value() == peak,
                            "anchored test playhead");
                    if (absolute)
                        control<QComboBox>(dialog, "cameraFlashBinding")->setCurrentIndex(1);
                    if (!absolute)
                        chooseSound(dialog);
                    dialog->accept();
                });
            };
            const auto at = [&] {
                QList<int> peaks;
                for (const auto &flash : state(*model))
                    peaks.append(flash.first());
                return peaks;
            };
            const auto expected = [&](std::initializer_list<int> frames, const char *message) {
                require(at() == QList<int>(frames), message);
            };
            const auto operation = [&](QUndoCommand *command,
                                       std::initializer_list<int> peaks, const char *message) {
                const auto before = at();
                stack->push(command);
                expected(peaks, message);
                stack->undo();
                require(at() == before, "anchor undo");
                stack->redo();
                expected(peaks, "anchor redo");
                stack->undo();
            };
            const auto lumaAt = [&](int row, int index, int relative) {
                const auto info = model->getClipInfo(row, index);
                require(info && info->producer, "source clip for pixel check");
                Mlt::Producer probe(MLT.profile(), "xml-string",
                                    qUtf8Printable(MLT.XML(info->producer)));
                auto cut = std::unique_ptr<Mlt::Producer>(probe.cut(info->frame_in, info->frame_out));
                cut->seek(relative);
                const std::unique_ptr<Mlt::Frame> frame(cut->get_frame());
                int w = 64, h = 36;
                auto format = mlt_image_yuv422;
                const auto data = frame->get_image(format, w, h);
                require(data && format == mlt_image_yuv422, "decode reference frame");
                return int(data[0]);
            };
            const auto luma10 = lumaAt(track, 1, 0);
            const auto luma14 = lumaAt(track, 1, 4);
            require(luma10 != luma14, "distinct source images in fixture");
            require(dock->cameraFlashes().first().toMap().value("tooltip").toString().contains("Quellframe 10"),
                    "flash at the cut belongs to the following clip");
            insertFlash(29);
            insertFlash(12, true);
            expected({12, 25, 29}, "two bound flashes and one absolute");

            require(window->saveXML(work + "/anchor-before-move.mlt"), "save before clip move");
            auto move = new Timeline::MoveClipCommand(*dock, 0, 27, false);
            move->addClip(track, 1);
            stack->push(move);
            expected({12, 52, 56}, "moving clip with two anchors");
            const auto displacedId = dock->cameraFlashes().at(1).toMap().value("id").toString();
            require(dock->cameraFlashAction(displacedId, "move", 40).isEmpty(),
                    "drag onto a gap keeps clip binding");
            expected({12, 52, 56}, "gap drag leaves the bound peak unchanged");
            require(lumaAt(track, 2, 0) == luma10 && lumaAt(track, 2, 4) == luma14,
                    "moving clip retains both original images");
            require(window->saveXML(work + "/anchor-after-move.mlt"), "save after clip move");
            stack->undo();
            expected({12, 25, 29}, "undo clip move");
            stack->redo();
            expected({12, 52, 56}, "redo clip move");
            stack->undo();
            operation(new Timeline::TrimClipOutCommand(*model, markerModel, track, 0, 5, true),
                      {12, 20, 24}, "ripple trim before anchored clip");
            operation(new Timeline::RemoveCommand(*model, markerModel, track, 0),
                      {0, 4, 12}, "ripple delete preceding clip");
            a.set_in_and_out(0, 4);
            operation(new Timeline::InsertCommand(*model, markerModel, track, 0, MLT.XML(&a), false),
                      {12, 30, 34}, "ripple insert before anchored clip");
            stack->push(new Timeline::TrimClipInCommand(*model, markerModel, track, 1, 3, false));
            expected({12, 29}, "trim disables the first anchor only");
            const auto inactive = dock->cameraFlashes();
            require(std::any_of(inactive.begin(), inactive.end(), [](const QVariant &value) {
                return value.toMap().value("inactive").toBool();
            }), "inactive marker remains visible");
            require(lumaAt(track, 2, 1) == luma14, "trim preserves actual source content");
            stack->undo();
            expected({12, 25, 29}, "undo trim restores first anchor");
            stack->redo();
            stack->beginMacro("Extend trimmed clip");
            stack->push(new Timeline::TrimClipInCommand(*model, markerModel, track, 2, -3, false));
            stack->endMacro();
            expected({12, 25, 29}, "explicit extension reactivates source frame");
            require(lumaAt(track, 1, 0) == luma10, "extended clip hits original head frame");
            stack->undo();
            expected({12, 29}, "undo extension disables trimmed anchor again");
            stack->undo();
            operation(new Timeline::TrimClipOutCommand(*model, markerModel, track, 1, 4, false),
                      {12, 25, 29}, "trim tail leaves both earlier source frames");

            for (int split : {27, 29, 32}) {
                stack->push(new Timeline::SplitCommand(*model, {track}, {1}, split));
                expected({12, 25, 29}, "split transfers only the correct anchors");
                const int part = split > 29 ? 1 : 2;
                require(lumaAt(track, part, split > 29 ? 4 : 29 - split) == luma14,
                        "split still targets the original image");
                stack->undo();
                expected({12, 25, 29}, "undo split restores both anchors");
                stack->redo();
                expected({12, 25, 29}, "redo split preserves both anchors");
                stack->undo();
            }

            dock->setSelection({QPoint(1, track)});
            dock->copy(track, 1);
            const auto copiedXml = QApplication::clipboard()->text();
            operation(new Timeline::AppendCommand(*model, track, copiedXml), {12, 25, 29, 50, 54},
                      "clipboard copy has independent anchors");
            operation(new Timeline::RemoveCommand(*model, markerModel, track, 1), {12},
                      "deleted clip removes render events and audio");
            require(model->addVideoTrack() >= 0, "add video track for move");
            const int from = model->bottomVideoTrackIndex();
            auto cross = new Timeline::MoveClipCommand(*dock, -1, 0, false);
            cross->addClip(from, 1);
            operation(cross, {12, 25, 29}, "move to different video track");
            const auto toReanchor = dock->cameraFlashes().at(1).toMap().value("id").toString();
            const auto reassigned = dock->cameraFlashAction(toReanchor, "move", 21);
            require(!reassigned.isEmpty() && reassigned != toReanchor,
                    "drag into another clip changes anchor identity");
            expected({12, 21, 29}, "drag into another clip");
            stack->undo();
            expected({12, 25, 29}, "undo drag restores the previous clip");

            const auto boundEvents = dock->cameraFlashes();
            const auto bound = boundEvents.at(1).toMap();
            runModal([&] { dock->cameraFlashAction(bound.value("id").toString(), "edit", 25); },
                     [&](QDialog *dialog) {
                control<QComboBox>(dialog, "cameraFlashBinding")->setCurrentIndex(1);
                dialog->accept();
            });
            require(!dock->cameraFlashes().at(1).toMap().value("bound").toBool(),
                    "explicit switch to absolute");
            stack->undo();
            require(dock->cameraFlashes().at(1).toMap().value("bound").toBool(),
                    "undo restores clip binding");

            const auto warpResource = QStringLiteral("2:") + source;
            Mlt::Producer warp(MLT.profile(), "timewarp", qUtf8Printable(warpResource));
            require(warp.is_valid(), "forward constant speed producer");
            warp.set_in_and_out(5, 17);
            require(dock->applyClipDurationReplacement(from, 1, warp, "Test forward speed"),
                    "replace clip with forward constant speed");
            expected({12, 25, 27}, "constant speed follows source image");
            require(lumaAt(from, 1, 0) == luma10 && lumaAt(from, 1, 2) == luma14,
                    "constant speed hits decoded original images");
            stack->undo();
            expected({12, 25, 29}, "undo speed preserves anchor identity");
            stack->redo();
            expected({12, 25, 27}, "redo speed preserves anchor identity");
            stack->undo();

            auto controller = window->filterController();
            dock->setSelection({QPoint(1, from)});
            wait();
            auto meta = controller->metadata("speedForward");
            require(meta && controller->attachedModel()->add(meta) == 0, "add numeric speed link");
            wait();
            controller->setCurrentFilter(0);
            auto numeric = controller->currentFilter();
            require(numeric, "select numeric speed filter");
            const auto rampError = numeric->applySourceSpeedRamp(1, 2, 2, 2, 1);
            if (!rampError.isEmpty())
                qCritical("Camera Flash numeric ramp: %s", qPrintable(rampError));
            require(rampError.isEmpty(), "apply actual numeric source-time ramp");
            require(at().contains(25) && lumaAt(from, 1, 0) == luma10,
                    "numeric ramp retains clip head and original decoded image");
            for (int frame : at())
                if (frame > 25)
                    require(lumaAt(from, 1, frame - 25) == luma14, "numeric ramp decoded source image");
            stack->undo();
            expected({12, 25, 29}, "undo numeric speed ramp");
            stack->redo();
            require(at().contains(25), "redo numeric speed ramp");
            stack->undo();
            QFile anchorsPassed(work + "/anchor-tests.txt");
            require(anchorsPassed.open(QIODevice::WriteOnly)
                        && anchorsPassed.write("Clip move, track move, ripple trim/delete/insert, trim and re-extension, split, clipboard, deletion, binding switch, forward speed, numeric source-time ramp and decoded source pixels checked.\n") > 0,
                    "write anchor tests");
            anchorsPassed.close();

            // Compare the native RGB frame request used by preview with the
            // corresponding peak frame after encoding and decoding the export.
            QJsonArray previewSamples;
            for (int amount : {0, 25, 50, 75, 100}) {
                const auto fixture = work + QString("/bloom-%1.mlt").arg(amount, 3, 10, QChar('0'));
                Mlt::Producer preview(MLT.profile(), "xml", qUtf8Printable(fixture));
                require(preview.is_valid(), "preview bloom fixture");
                preview.seek(1);
                const std::unique_ptr<Mlt::Frame> frame(preview.get_frame());
                require(frame && frame->is_valid(), "preview bloom frame");
                frame->set("rescale.interp", "bilinear");
                int width = 1920, height = 1080;
                auto format = mlt_image_rgba;
                const auto pixels = frame->get_image(format, width, height);
                require(pixels && format == mlt_image_rgba && width == 1920 && height == 1080,
                        "full-resolution RGB preview");
                const auto index = 4 * (qRound(.45 * height) * width + qRound(.56 * width));
                previewSamples.append(QJsonArray{pixels[index], pixels[index + 1], pixels[index + 2]});
            }
            QFile previewFile(work + "/preview-bloom.json");
            require(previewFile.open(QIODevice::WriteOnly)
                        && previewFile.write(QJsonDocument(previewSamples).toJson()) > 0,
                    "record native preview samples");
            previewFile.close();
            QFile passed(path + ".passed");
            require(passed.open(QIODevice::WriteOnly) && passed.write("passed\n") == 7,
                    "write pass marker");
            passed.close();
            stack->setClean();
            window->setWindowModified(false);
            window->close();
        } catch (const std::exception &error) {
            qCritical("Camera Flash selftest: %s", error.what());
            QCoreApplication::exit(1);
        }
    });
}
