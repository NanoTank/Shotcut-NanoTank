/*
 * Copyright (c) 2014-2026 Meltytech, LLC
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

#include "lumamixtransition.h"
#include "ui_lumamixtransition.h"

#include "Logger.h"
#include "mltcontroller.h"
#include "qmltypes/qmlapplication.h"
#include "settings.h"
#include "util.h"
#include "widgets/producerpreviewwidget.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#ifdef SHOTCUT_OWN_EXTENSIONS
#include "extensions/mlt/speedzoom/speedzoom_blend.h"
#include "extensions/mlt/speedzoom/warp_v2.h"
#include <QColorDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#endif
#include <QFileDialog>
#include <QFileInfo>
#include <QSignalBlocker>

static const int kLumaComboDissolveIndex = 0;
static const int kLumaComboCutIndex = 1;
static const int kLumaComboCustomIndex = 2;

LumaMixTransition::LumaMixTransition(Mlt::Producer &producer, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::LumaMixTransition)
    , m_producer(producer)
{
    ui->setupUi(this);
#ifdef SHOTCUT_OWN_EXTENSIONS
    // Keep the list viewport stable when parameters appear after a type change.
    auto speedZoomPolicy = ui->speedZoomPanel->sizePolicy();
    speedZoomPolicy.setRetainSizeWhenHidden(true);
    ui->speedZoomPanel->setSizePolicy(speedZoomPolicy);
#else
    ui->speedZoomPanel->hide();
#endif
    Util::setColorsToHighlight(ui->label_2);
    m_maxStockIndex = ui->lumaCombo->count() - 1;

    // Load the wipes in AppDataDir/wipes
    for (auto &s : QmlApplication::wipes()) {
        auto i = new QListWidgetItem(QFileInfo(s).fileName());
        i->setData(Qt::UserRole, s);
        ui->lumaCombo->addItem(i);
    }
    for (int i = 0; i < ui->lumaCombo->count(); ++i) {
        auto item = ui->lumaCombo->item(i);
        item->setToolTip(item->text());
    }

#ifdef SHOTCUT_OWN_EXTENSIONS
    // Append native types after the stock and user wipes.
    m_fadeThroughColorIndex = ui->lumaCombo->count();
    ui->lumaCombo->addItem(tr("Fade Through Color"));
    Mlt::Transition colorProbe(MLT.profile(), "fade_through_white");
    if (Settings.playerGPU() || !colorProbe.is_valid()) {
        auto item = ui->lumaCombo->item(m_fadeThroughColorIndex);
        item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
        item->setToolTip(tr("Requires CPU processing and the native Fade Through Color module."));
    }
    m_fadeColorPanel = new QWidget(this);
    auto colorLayout = new QHBoxLayout(m_fadeColorPanel);
    colorLayout->setContentsMargins(0, 0, 0, 0);
    m_fadeColorHex = new QLineEdit(m_fadeColorPanel);
    m_fadeColorHex->setObjectName("fadeColorHex");
    m_fadeColorHex->setPlaceholderText("#RRGGBB");
    auto colorLabel = new QLabel(tr("Fade color"), m_fadeColorPanel);
    colorLabel->setBuddy(m_fadeColorHex);
    m_fadeColorButton = new QPushButton(tr("Choose Color…"), m_fadeColorPanel);
    m_fadeColorButton->setObjectName("fadeColorPicker");
    colorLayout->addWidget(colorLabel);
    colorLayout->addWidget(m_fadeColorHex);
    colorLayout->addWidget(m_fadeColorButton);
    ui->gridLayout->addWidget(m_fadeColorPanel, 3, 1, 1, 2);
    connect(m_fadeColorHex, &QLineEdit::editingFinished, this, [this] {
        setFadeColor(m_fadeColorHex->text());
    });
    connect(m_fadeColorButton, &QPushButton::clicked, this, [this] {
        const auto current = QColor(m_fadeColorHex->text());
        auto dialog = new QColorDialog(current, this);
        dialog->setWindowTitle(tr("Fade color"));
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &QColorDialog::colorSelected, this, [this](const QColor &color) {
            setFadeColor(color.name(QColor::HexRgb));
        });
        dialog->QDialog::open();
    });
    m_speedZoomIndex = ui->lumaCombo->count();
    ui->lumaCombo->addItem(tr("SpeedZoom"));
    Mlt::Transition probe(MLT.profile(), "speedzoom_transition");
    if (Settings.playerGPU() || !probe.is_valid()) {
        auto item = ui->lumaCombo->item(m_speedZoomIndex);
        item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
        item->setToolTip(tr("Requires CPU processing and the native SpeedZoom module."));
    }
    m_warpPanel = new QWidget(this);
    auto warpForm = new QFormLayout(m_warpPanel);
    warpForm->setContentsMargins(0, 0, 0, 0);
    m_warpPreset = new QComboBox(this);
    m_warpPreset->setObjectName("warpPreset");
    m_warpPreset->addItems({"gentle", "reference", "extreme", tr("Custom")});
    warpForm->addRow(tr("Preset"), m_warpPreset);
    m_warpBlend = new QSpinBox(this);
    m_warpBlend->setObjectName("warp_blend_frames");
    m_warpBlend->setRange(0, 20);
    m_warpBlend->setSuffix(tr(" Frames"));
    m_warpBlend->setKeyboardTracking(false);
    m_warpBlend->setToolTip(tr("0 erhält den harten Wechsel. Die Überblendung liegt um den "
                               "Wechselpunkt und wird bei kurzen Übergängen oder randnahem "
                               "Wechselpunkt automatisch verkürzt."));
    warpForm->addRow(tr("Überblendung"), m_warpBlend);
    connect(m_warpBlend, &QSpinBox::valueChanged, this, [this](int value) {
        auto state = Extensions::readState(m_producer);
        if (state.service != "speedzoom_transition")
            return;
        state.properties[SPEEDZOOM_BLEND_PROPERTY] = QString::number(value);
        state.properties["warp_preset"] = "custom";
        emit videoTransitionRequested(state);
    });
    m_warpMigration = new QLabel(tr("Converted from older SpeedZoom settings; appearance differs."),
                                 this);
    m_warpMigration->setWordWrap(true);
    warpForm->addRow(m_warpMigration);
    // Primary geometry and strength controls; remaining details are collapsible.
    auto advanced = new QGroupBox(tr("Advanced"), this);
    advanced->setCheckable(true);
    advanced->setChecked(false);
    auto advancedContent = new QWidget(advanced);
    auto advancedForm = new QFormLayout(advancedContent);
    advancedForm->setContentsMargins(0, 0, 0, 0);
    auto advancedLayout = new QVBoxLayout(advanced);
    advancedLayout->addWidget(advancedContent);
    advancedContent->hide();
    connect(advanced, &QGroupBox::toggled, advancedContent, &QWidget::setVisible);
    for (int i = 0; i < WARP_PARAMETER_COUNT; ++i) {
        const auto &parameter = warp_parameters[i];
        auto spin = new QDoubleSpinBox(this);
        spin->setObjectName(QStringLiteral("warp_%1").arg(parameter.key));
        spin->setDecimals(i == 14 ? 10 : 3);
        spin->setRange(parameter.minimum, parameter.maximum);
        spin->setSingleStep(i == 6 || i == 9 || i == 10 ? 1 : .05);
        spin->setKeyboardTracking(false);
        m_warpControls.append(spin);
        (i < 6 ? warpForm : advancedForm)->addRow(tr(parameter.label), spin);
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this, i](double value) {
            auto state = Extensions::readState(m_producer);
            if (state.service != "speedzoom_transition"
                || state.properties.value("warp_style") != "ae-warp-v2")
                return;
            state.properties[QStringLiteral("warp_%1").arg(warp_parameters[i].key)]
                = QString::number(value, 'g', 15);
            state.properties["warp_preset"] = "custom";
            emit videoTransitionRequested(state);
        });
    }
    m_warpEdge = new QComboBox(this);
    m_warpEdge->setObjectName("warp_edge");
    m_warpEdge->addItems({"mirror", "clamp"});
    advancedForm->addRow(tr("Edges"), m_warpEdge);
    connect(m_warpEdge, &QComboBox::activated, this, [this](int index) {
        auto state = Extensions::readState(m_producer);
        state.properties["warp_edge"] = index ? "clamp" : "mirror";
        state.properties["warp_preset"] = "custom";
        emit videoTransitionRequested(state);
    });
    warpForm->addRow(advanced);
    ui->speedZoomForm->addRow(m_warpPanel);
    auto applyPreset = [this](Extensions::State state, int preset) {
        state.properties["warp_style"] = "ae-warp-v2";
        state.properties["warp_preset"] = QStringList{"gentle", "reference", "extreme"}[preset];
        state.properties["warp_edge"] = "mirror";
        state.properties[SPEEDZOOM_BLEND_PROPERTY] = "0";
        for (int i = 0; i < WARP_PARAMETER_COUNT; ++i) {
            double value = warp_parameters[i].value;
            if (preset == 0) {
                if (i == 1)
                    value = 1.8;
                if (i == 2 || i == 7 || i == 8)
                    value = .65;
                if (i == 4 || i == 5)
                    value = .5;
                if (i == 6)
                    value = 140;
            } else if (preset == 2) {
                if (i == 1)
                    value = 8;
                if (i == 2)
                    value = .125;
                if (i == 6)
                    value = 174;
                if (i == 9)
                    value = 720;
                if (i == 10)
                    value = -360;
            }
            state.properties[QStringLiteral("warp_%1").arg(warp_parameters[i].key)]
                = QString::number(value, 'g', 15);
        }
        emit videoTransitionRequested(state);
    };
    connect(m_warpPreset, &QComboBox::activated, this, [this, applyPreset](int preset) {
        if (preset < 3)
            applyPreset(Extensions::readState(m_producer), preset);
    });
    connect(ui->speedZoomPoint, &QDoubleSpinBox::editingFinished, this, [this]() {
        auto state = Extensions::readState(m_producer);
        if (state.service != "speedzoom_transition")
            return;
        const double point = ui->speedZoomPoint->value() / 100.0;
        if (qAbs(state.properties.value("switch_point", "0.5").toDouble() - point) < 0.000001)
            return;
        state.properties["switch_point"] = QString::number(point, 'g', 12);
        emit videoTransitionRequested(state);
    });
#endif
    QScopedPointer<Mlt::Transition> transition(getTransition("luma"));
    if (transition && transition->is_valid()) {
        QString resource = transition->get("resource");
        ui->lumaCombo->blockSignals(true);
        if (!resource.isEmpty() && resource.indexOf("%luma") != -1) {
            ui->lumaCombo->setCurrentRow(resource.mid(resource.indexOf("%luma") + 5).left(2).toInt()
                                         + 2);
        } else if (!resource.isEmpty() && resource.startsWith("color:")) {
            ui->lumaCombo->setCurrentRow(kLumaComboCutIndex);
            ui->softnessLabel->setText(tr("Position"));
            ui->softnessSlider->setValue(qRound(QColor(resource.mid(6)).redF() * 100.0));
            ui->invertCheckBox->setDisabled(true);
        } else if (!resource.isEmpty()) {
            for (int i = m_maxStockIndex + 1; i < ui->lumaCombo->count(); ++i) {
                if (ui->lumaCombo->item(i)->data(Qt::UserRole).toString() == resource) {
                    ui->lumaCombo->setCurrentRow(i);
                    break;
                }
            }
            if (ui->lumaCombo->currentRow() < 0) {
                ui->lumaCombo->blockSignals(true);
                ui->lumaCombo->setCurrentRow(kLumaComboCustomIndex);
                ui->lumaCombo->blockSignals(false);
            }
        } else {
            ui->lumaCombo->setCurrentRow(kLumaComboDissolveIndex);
            ui->invertCheckBox->setDisabled(true);
            ui->softnessSlider->setDisabled(true);
            ui->softnessSpinner->setDisabled(true);
        }
        ui->lumaCombo->blockSignals(false);
        ui->invertCheckBox->setChecked(transition->get_int("invert"));
        if (transition->get("softness") && !resource.startsWith("color:"))
            ui->softnessSlider->setValue(qRound(transition->get_double("softness") * 100.0));
        updateCustomLumaLabel(*transition);
    }
    transition.reset(getTransition("mix"));
    if (transition && transition->is_valid()) {
        if (transition->get_int("start") == -1) {
            ui->crossfadeRadioButton->setChecked(true);
            ui->mixSlider->setDisabled(true);
            ui->mixSpinner->setDisabled(true);
        } else {
            ui->mixRadioButton->setChecked(true);
        }
        ui->mixSlider->setValue(qRound(transition->get_double("start") * 100.0));
    }
    ui->previewCheckBox->setChecked(Settings.timelinePreviewTransition());
    m_preview = new ProducerPreviewWidget(MLT.profile().dar(), 180);
    m_preview->setLooping(false);
    if (Settings.playerGPU())
        m_preview->showText(tr("Preview Not Available"));
    ui->horizontalLayout->addWidget(m_preview, 0, Qt::AlignCenter);
    connect(this, SIGNAL(modified()), this, SLOT(startPreview()), Qt::QueuedConnection);
    ui->getCustomLabel->setText(
        QString::fromLatin1("<a href=\"https://shotcut.org/resources/#transitions\">%1</a>")
            .arg(ui->getCustomLabel->text()));
    updateDuration();
#ifdef SHOTCUT_OWN_EXTENSIONS
    refreshVideoTransition();
#endif
}

LumaMixTransition::~LumaMixTransition()
{
    m_preview->stop();
    delete ui;
}

void LumaMixTransition::updateDuration()
{
    ui->durationSpinBox->setValue(m_producer.get_playtime());
}

void LumaMixTransition::on_durationSpinBox_editingFinished()
{
    int newDuration = ui->durationSpinBox->value();
    int currentDuration = m_producer.get_playtime();
    int delta = newDuration - currentDuration;
    if (delta != 0)
        emit resizeTransitionRequested(delta);
    updateDuration();
}

void LumaMixTransition::onPlaying()
{
    if (m_preview) {
        m_preview->stop(false);
    }
}

void LumaMixTransition::on_invertCheckBox_clicked(bool checked)
{
    QScopedPointer<Mlt::Transition> transition(getTransition("luma"));
    if (transition && transition->is_valid()) {
        transition->set("invert", checked);
        MLT.refreshConsumer();
        emit modified();
    }
}

static void setColor(Mlt::Transition *transition, int value)
{
    qreal r = qreal(value) / 100.0;
    QColor color = QColor::fromRgbF(r, r, r);
    QString resource = QStringLiteral("color:%1").arg(color.name());
    transition->set("resource", resource.toLatin1().constData());
}

void LumaMixTransition::on_softnessSlider_valueChanged(int value)
{
    QScopedPointer<Mlt::Transition> transition(getTransition("luma"));
    if (transition && transition->is_valid()) {
        if (kLumaComboCutIndex == ui->lumaCombo->currentRow()) {
            setColor(transition.data(), value);
        } else {
            transition->set("softness", value / 100.0);
        }
        MLT.refreshConsumer();
        emit modified();
    }
}

void LumaMixTransition::on_crossfadeRadioButton_clicked()
{
    QScopedPointer<Mlt::Transition> transition(getTransition("mix"));
    if (transition && transition->is_valid()) {
        transition->set("start", -1);
    }
    ui->mixSlider->setDisabled(true);
    ui->mixSpinner->setDisabled(true);
}

void LumaMixTransition::on_mixRadioButton_clicked()
{
    QScopedPointer<Mlt::Transition> transition(getTransition("mix"));
    if (transition && transition->is_valid()) {
        transition->set("start", ui->mixSlider->value() / 100.0);
    }
    ui->mixSlider->setEnabled(true);
    ui->mixSpinner->setEnabled(true);
}

void LumaMixTransition::on_mixSlider_valueChanged(int value)
{
    QScopedPointer<Mlt::Transition> transition(getTransition("mix"));
    if (transition && transition->is_valid()) {
        transition->set("start", value / 100.0);
    }
}

Mlt::Transition *LumaMixTransition::getTransition(const QString &name)
{
    QScopedPointer<Mlt::Service> service(m_producer.producer());
    while (service && service->is_valid()) {
        if (service->type() == mlt_service_transition_type) {
            Mlt::Transition transition(*service);
            if (name == transition.get("mlt_service"))
                return new Mlt::Transition(transition);
            else if (name == "luma"
                     && QStringLiteral("movit.luma_mix") == transition.get("mlt_service"))
                return new Mlt::Transition(transition);
        }
        service.reset(service->producer());
    }
    return nullptr;
}

void LumaMixTransition::updateCustomLumaLabel(Mlt::Transition &transition)
{
    ui->customLumaLabel->hide();
    ui->favoriteButton->hide();
    ui->customLumaLabel->setToolTip(QString());
    QString resource = transition.get("resource");
    if (resource.isEmpty() || resource.indexOf("%luma") != -1 || resource.startsWith("color:")
        || ui->lumaCombo->currentRow() > m_maxStockIndex) {
    } else if (!resource.isEmpty() && !resource.startsWith("color:")) {
        ui->customLumaLabel->setText(QFileInfo(transition.get("resource")).fileName());
        ui->customLumaLabel->setToolTip(transition.get("resource"));
        ui->customLumaLabel->show();
        ui->favoriteButton->show();
    }
}

void LumaMixTransition::on_lumaCombo_currentRowChanged(int index)
{
#ifdef SHOTCUT_OWN_EXTENSIONS
    if (index < 0)
        return;
    const auto current = Extensions::readState(m_producer);
    if (index == m_speedZoomIndex || index == m_fadeThroughColorIndex
        || Extensions::isCustomVideoTransition(current.service)) {
        Extensions::State next;
        if (index == m_speedZoomIndex) {
            next.service = "speedzoom_transition";
            next.properties["switch_point"] = "0.5";
            next.properties["warp_style"] = "ae-warp-v2";
            next.properties["warp_preset"] = "reference";
            next.properties["speedzoom_version"] = "2";
        } else if (index == m_fadeThroughColorIndex) {
            next.service = "fade_through_white";
            next.properties["fade_color"] = "#FEFEFE";
        } else {
            next.service = "luma";
            next.properties["alpha_over"] = "1";
            next.properties["fix_background_alpha"] = "1";
            next.properties["softness"] = QString::number(ui->softnessSlider->value() / 100.0);
            next.properties["invert"] = ui->invertCheckBox->isChecked() ? "1" : "0";
            if (index == kLumaComboCutIndex) {
                next.properties["resource"] = "color:#808080";
                next.properties["softness"] = "0";
                next.properties["invert"] = "0";
            } else if (index == kLumaComboCustomIndex) {
                const auto file = QFileDialog::getOpenFileName(this,
                                                               tr("Open File"),
                                                               Settings.openPath());
                if (file.isEmpty()) {
                    refreshVideoTransition();
                    return;
                }
                next.properties["resource"] = file;
            } else if (index > m_maxStockIndex) {
                next.properties["resource"]
                    = ui->lumaCombo->item(index)->data(Qt::UserRole).toString();
            } else if (index > kLumaComboCustomIndex) {
                next.properties["resource"]
                    = QStringLiteral("%luma%1.pgm").arg(index - 2, 2, 10, QChar('0'));
            }
            if (!next.properties.value("resource").isEmpty())
                next.properties["progressive"] = "1";
        }
        emit videoTransitionRequested(next);
        refreshVideoTransition();
        return;
    }
#endif
    if (index == kLumaComboDissolveIndex || index == kLumaComboCutIndex) {
        on_invertCheckBox_clicked(false);
        ui->invertCheckBox->setChecked(false);
    }
    ui->invertCheckBox->setEnabled(index != kLumaComboDissolveIndex && index != kLumaComboCutIndex);
    ui->softnessSlider->setEnabled(index != kLumaComboDissolveIndex);
    ui->softnessSpinner->setEnabled(index != kLumaComboDissolveIndex);

    QScopedPointer<Mlt::Transition> transition(getTransition("luma"));
    if (transition && transition->is_valid()) {
        if (index == kLumaComboDissolveIndex) {
            transition->set("resource", "");
            ui->softnessLabel->setText(tr("Softness"));
            transition->set("softness", ui->softnessSlider->value() / 100.0);
        } else if (index == kLumaComboCutIndex) { // Cut
            ui->softnessLabel->setText(tr("Position"));
            setColor(transition.data(), ui->softnessSlider->value());
        } else if (index == kLumaComboCustomIndex) {
            ui->softnessLabel->setText(tr("Softness"));
            // Custom file
            QString path = Settings.openPath();
#ifdef Q_OS_MAC
            path.append("/*");
#endif
            QString filename = QFileDialog::getOpenFileName(this,
                                                            tr("Open File"),
                                                            path,
                                                            QString(),
                                                            nullptr,
                                                            Util::getFileDialogOptions());
            activateWindow();
            if (!filename.isEmpty()) {
                transition->set("resource", filename.toUtf8().constData());
                Util::getHash(*transition);
                Settings.setOpenPath(QFileInfo(filename).path());
            }
        } else if (index > m_maxStockIndex) {
            // Custom file in app data dir
            auto filename = ui->lumaCombo->item(index)->data(Qt::UserRole).toString();
            ui->softnessLabel->setText(tr("Softness"));
            transition->set("resource", filename.toUtf8().constData());
            Util::getHash(*transition);
        } else {
            ui->softnessLabel->setText(tr("Softness"));
            transition->set("resource",
                            QStringLiteral("%luma%1.pgm")
                                .arg(index - 2, 2, 10, QChar('0'))
                                .toLatin1()
                                .constData());
        }
        if (qstrcmp(transition->get("resource"), "")) {
            transition->set("progressive", 1);
            if (index == kLumaComboCutIndex) {
                transition->set("invert", 0);
                transition->set("softness", 0);
            } else {
                transition->set("invert", ui->invertCheckBox->isChecked());
                transition->set("softness", ui->softnessSlider->value() / 100.0);
            }
        }
        updateCustomLumaLabel(*transition);
        MLT.refreshConsumer();
        emit modified();
    }
}

void LumaMixTransition::startPreview()
{
    if (Settings.timelinePreviewTransition() && m_producer.is_valid() && MLT.isPaused()) {
        m_preview->stop();
        m_previewProducer = new Mlt::Producer(MLT.profile(),
                                              "xml-string",
                                              MLT.XML(&m_producer).toUtf8().constData());
        m_preview->start(m_previewProducer);
    }
}

void LumaMixTransition::on_previewCheckBox_clicked(bool checked)
{
    Settings.setTimelinePreviewTransition(checked);
    if (checked) {
        startPreview();
    }
}

void LumaMixTransition::on_favoriteButton_clicked()
{
    QmlApplication::addWipe(ui->customLumaLabel->toolTip());
    const auto transitions = QString::fromLatin1("transitions");
    QDir dir(Settings.appDataLocation());
    if (!dir.exists(transitions)) {
        dir.mkdir(transitions);
    }
}

#ifdef SHOTCUT_OWN_EXTENSIONS
void LumaMixTransition::stopPreview()
{
    if (m_preview)
        m_preview->stop();
}

static bool isRgbHex(const QString &hex)
{
    static const QRegularExpression rgbHex(QStringLiteral(R"(\A#[0-9a-fA-F]{6}\z)"));
    return rgbHex.match(hex).hasMatch();
}

void LumaMixTransition::setFadeColor(const QString &hex)
{
    auto state = Extensions::readState(m_producer);
    if (state.service == "fade_through_white" && isRgbHex(hex)) {
        const auto color = hex.toUpper();
        if (color != state.properties.value("fade_color", "#FFFFFF").toUpper()) {
            state.properties["fade_color"] = color;
            emit videoTransitionRequested(state);
        }
    }
    refreshVideoTransition();
}

void LumaMixTransition::refreshVideoTransition()
{
    const auto state = Extensions::readState(m_producer);
    const bool speed = state.service == "speedzoom_transition";
    const bool fadeColor = state.service == "fade_through_white";
    const QSignalBlocker listBlock(ui->lumaCombo), pointBlock(ui->speedZoomPoint),
        sliderBlock(ui->softnessSlider), spinnerBlock(ui->softnessSpinner),
        invertBlock(ui->invertCheckBox);
    ui->speedZoomPanel->setVisible(speed);
    m_fadeColorPanel->setVisible(fadeColor);
    if (speed) {
        ui->lumaCombo->setCurrentRow(m_speedZoomIndex);
        const QSignalBlocker presetBlock(m_warpPreset), edgeBlock(m_warpEdge),
            blendBlock(m_warpBlend);
        m_warpBlend->setValue(state.properties.value(SPEEDZOOM_BLEND_PROPERTY, "0").toInt());
        m_warpMigration->setVisible(state.properties.contains("warp_migration"));
        const int preset = QStringList{"gentle", "reference", "extreme"}.indexOf(
            state.properties.value("warp_preset"));
        m_warpPreset->setCurrentIndex(preset < 0 ? 3 : preset);
        m_warpEdge->setCurrentIndex(state.properties.value("warp_edge") == "clamp" ? 1 : 0);
        for (int i = 0; i < WARP_PARAMETER_COUNT; ++i) {
            const QSignalBlocker block(m_warpControls[i]);
            m_warpControls[i]->setValue(
                state.properties
                    .value(QStringLiteral("warp_%1").arg(warp_parameters[i].key),
                           QString::number(warp_parameters[i].value, 'g', 15))
                    .toDouble());
        }

        ui->speedZoomPoint->setValue(state.properties.value("switch_point", "0.5").toDouble()
                                     * 100.0);
    } else if (fadeColor) {
        ui->lumaCombo->setCurrentRow(m_fadeThroughColorIndex);
        auto hex = state.properties.value("fade_color", "#FFFFFF");
        if (!isRgbHex(hex))
            hex = "#FFFFFF";
        m_fadeColorHex->setText(hex.toUpper());
        QPixmap swatch(16, 16);
        swatch.fill(QColor(hex));
        m_fadeColorButton->setIcon(QIcon(swatch));
    }
    if (speed || fadeColor) {
        ui->invertCheckBox->setDisabled(true);
        ui->softnessSlider->setDisabled(true);
        ui->softnessSpinner->setDisabled(true);
        ui->customLumaLabel->hide();
        ui->favoriteButton->hide();
    } else {
        const QString resource = state.properties.value("resource");
        int row = kLumaComboDissolveIndex;
        const bool cut = resource.startsWith("color:");
        if (cut)
            row = kLumaComboCutIndex;
        else if (resource.contains("%luma"))
            row = resource.mid(resource.indexOf("%luma") + 5, 2).toInt() + 2;
        else if (!resource.isEmpty()) {
            row = kLumaComboCustomIndex;
            for (int i = m_maxStockIndex + 1; i < m_fadeThroughColorIndex; ++i)
                if (ui->lumaCombo->item(i)->data(Qt::UserRole).toString() == resource)
                    row = i;
        }
        ui->lumaCombo->setCurrentRow(row);
        const int value = cut ? qRound(QColor(resource.mid(6)).redF() * 100.0)
                              : qRound(state.properties.value("softness", "0.2").toDouble() * 100.0);
        ui->softnessSlider->setValue(value);
        ui->softnessSpinner->setValue(value);
        ui->softnessLabel->setText(cut ? tr("Position") : tr("Softness"));
        ui->softnessSlider->setEnabled(row != kLumaComboDissolveIndex);
        ui->softnessSpinner->setEnabled(row != kLumaComboDissolveIndex);
        ui->invertCheckBox->setEnabled(row != kLumaComboDissolveIndex && !cut);
        ui->invertCheckBox->setChecked(state.properties.value("invert").toInt());
        QScopedPointer<Mlt::Transition> transition(getTransition("luma"));
        if (transition)
            updateCustomLumaLabel(*transition);
    }
}

void LumaMixTransition::setTransitionProducer(Mlt::Producer producer)
{
    stopPreview();
    m_producer = producer;
    refreshVideoTransition();
}

#endif
