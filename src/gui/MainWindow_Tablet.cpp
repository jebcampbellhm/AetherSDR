#include "MainWindow.h"
#include "TabletUi.h"
#include "AppletPanel.h"
#include "CanonWindow.h"
#include "ConnectionPanel.h"
#include "GuardedSlider.h"
#include "TitleBar.h"
#include "StationWorkspace.h"
#include "SpectrumWidget.h"
#include "SpectrumOverlayMenu.h"
#include "VfoWidget.h"
#ifdef AETHER_ASR_ENABLED
#include "CopyAssistPanel.h"
#endif
#include "core/DigitalVoiceFeature.h"
#include "models/MonitorAudioRouter.h"
#include "models/SliceModel.h"

#include <QAudioDevice>
#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMediaDevices>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScroller>
#include <QSignalBlocker>
#include <QSizeGrip>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

#include <array>
#include <cmath>
#include <utility>

namespace AetherSDR {
namespace {

constexpr int kTouchTarget = 48;

class TabletHeader final : public QWidget {
public:
    explicit TabletHeader(QWidget* parent) : QWidget(parent) {}
    QBoxLayout* tuning = new QBoxLayout(QBoxLayout::TopToBottom);

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        tuning->setDirection(width() >= 740 ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    }
};

QPushButton* touchButton(const QString& text, QWidget* parent)
{
    auto* button = new QPushButton(text, parent);
    button->setMinimumSize(kTouchTarget, kTouchTarget);
    button->setAutoDefault(false);
    button->setAccessibleName(text);
    button->setFocusPolicy(Qt::StrongFocus);
    return button;
}


CanonWindow* touchSheet(const QString& title, QWidget* parent, QVBoxLayout** content)
{
    auto* sheet = new CanonWindow(title, parent);
    sheet->setAttribute(Qt::WA_DeleteOnClose);
    sheet->setWindowModality(Qt::WindowModal);
    sheet->setReturnClicksDefault(false);
    sheet->setObjectName(QStringLiteral("tabletSheet"));
    auto* layout = new QVBoxLayout(sheet->bodyWidget());
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(12);
    auto* scroll = new QScrollArea(sheet);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* body = new QWidget(scroll);
    *content = new QVBoxLayout(body);
    (*content)->setContentsMargins(0, 0, 0, 0);
    (*content)->setSpacing(12);
    scroll->setWidget(body);
    QScroller::grabGesture(scroll->viewport(), QScroller::TouchGesture);
    layout->addWidget(scroll, 1);
    styleTabletSurface(sheet->bodyWidget());
    const QSize available = parent->size();
    sheet->setLaunchSize(QSize(qMin(520, available.width() - 24),
                              qMin(640, available.height() - 24)));
    return sheet;
}

void explainUnavailable(QWidget* widget, const QString& reason)
{
    widget->setEnabled(false);
    widget->setToolTip(reason);
    widget->setAccessibleDescription(reason);
}

QWidget* bandPanelFor(SpectrumWidget* display)
{
    auto* menu = display ? display->overlayMenu() : nullptr;
    return menu ? menu->bandPanel() : nullptr;
}

} // namespace

// The splitter and tool stay in the same widget hierarchy through rotation.
// Only the layout direction changes, preserving the renderer and slider state.
class TabletToolPane final : public QWidget {
public:
    TabletToolPane(QWidget* host, QVBoxLayout* shell, QWidget* splitter)
        : QWidget(host), m_area(new QBoxLayout(QBoxLayout::LeftToRight))
    {
        setObjectName(QStringLiteral("tabletToolPane"));
        const int position = shell->indexOf(splitter);
        shell->removeWidget(splitter);
        shell->insertLayout(position, m_area, 1);
        m_area->setSpacing(4);
        m_area->addWidget(splitter, 1);
        m_area->addWidget(this);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        QPushButton* close = nullptr;
        auto* header = makeTabletPanelHeader({}, this, &close);
        m_title = header->findChild<QLabel*>(QStringLiteral("tabletPanelTitle"));
        m_close = close;
        connect(close, &QPushButton::clicked, this, [this] { dismiss(); });
        layout->addWidget(header);
        m_pages = new QStackedWidget(this);
        layout->addWidget(m_pages, 1);
        host->installEventFilter(this);
        hide();
    }

    QTimer* const refreshTimer = new QTimer(this);

    bool showing(const QString& id) const { return !isHidden() && m_id == id; }

    void dismiss()
    {
        if (!m_id.isEmpty() && !m_keep) {
            auto* page = m_pages->currentWidget();
            m_pages->removeWidget(page);
            page->deleteLater();
        }
        m_id.clear();
        hide();
    }

    void present(const QString& id, const QString& title, QWidget* page, bool keep)
    {
        dismiss();
        m_id = id;
        m_keep = keep;
        m_title->setText(title);
        const bool transcript = id == QStringLiteral("copy");
        m_close->setText(transcript ? tr("Hide") : tr("Close"));
        m_close->setAccessibleName(transcript ? tr("Hide transcript") : tr("Close panel"));
        arrange();
        // Retain tabs and the transcript in their original scroll areas.
        // Reparenting a live receiver display would recreate its GPU surface.
        QScrollArea* scroll = nullptr;
        for (int i = 0; i < m_pages->count(); ++i) {
            auto* existing = static_cast<QScrollArea*>(m_pages->widget(i));
            if (existing->widget() == page) { scroll = existing; break; }
        }
        if (!scroll) {
            scroll = new QScrollArea(m_pages);
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setWidgetResizable(true);
            QScroller::grabGesture(scroll->viewport(), QScroller::TouchGesture);
            scroll->setWidget(page);
            m_pages->addWidget(scroll);
        }
        m_pages->setCurrentWidget(scroll);
        page->show();
        show();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == parentWidget() && event->type() == QEvent::Resize && !isHidden()) {
            arrange();
        }
        return false;
    }

private:
    void arrange()
    {
        const QSize room = parentWidget()->size();
        const bool side = room.width() >= 900 && room.width() > room.height();
        const bool station = m_id == QStringLiteral("station");
        m_area->setDirection(side ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
        // Clear the *other* constraint first, including on repeated rotations.
        if (side) {
            setMinimumHeight(0);
            setMaximumHeight(QWIDGETSIZE_MAX);
            setFixedWidth(station ? qMin(580, room.width() / 2) : qBound(360, room.width() / 3, 440));
        } else {
            setMinimumWidth(0);
            setMaximumWidth(QWIDGETSIZE_MAX);
            setFixedHeight(qBound(180, room.height() * (station ? 48 : 35) / 100, station ? 560 : 420));
        }
    }
    QBoxLayout* m_area;
    QStackedWidget* m_pages;
    QLabel* m_title;
    QPushButton* m_close;
    QString m_id;
    bool m_keep = false;
};

void MainWindow::showTabletTool(const QString& id, const QString& title, QWidget* content, bool keep)
{
    m_appletPanel->hide();
    m_tabletPane->present(id, title, content, keep);
}

void MainWindow::closeTabletTool()
{
    if (m_tabletPane) { m_tabletPane->dismiss(); }
}

bool MainWindow::tabletToolOpen(const QString& id) const
{
    return m_tabletPane && m_tabletPane->showing(id);
}

void MainWindow::setupTabletUi()
{
    if (!tabletUiEnabled()) {
        return;
    }
    setMinimumSize(320, 400);
    m_titleBar->hide();
    statusBar()->hide();
    m_appletPanel->hide();
    if (m_sizeGrip) {
        m_sizeGrip->hide();
    }
    auto* shell = qobject_cast<QVBoxLayout*>(centralWidget()->layout());
    if (!shell) {
        return;
    }

    m_tabletPane = new TabletToolPane(centralWidget(), shell, m_splitter);
    auto* header = new TabletHeader(centralWidget());
    header->setObjectName(QStringLiteral("tabletHeader"));
    auto* rows = new QVBoxLayout(header);
    rows->setContentsMargins(12, 8, 12, 8);
    rows->setSpacing(8);
    auto* identity = new QHBoxLayout;
    auto* brand = new QLabel(QStringLiteral("AetherSDR"), header);
    QFont brandFont = brand->font();
    brandFont.setBold(true);
    brand->setFont(brandFont);
    auto* connection = new QLabel(tr("Not connected"), header);
    connection->setTextFormat(Qt::PlainText);
    connection->setAccessibleName(tr("Radio connection"));
    connection->setWordWrap(true);
    auto* drag = new QLabel(tr("Drag · 1 kHz"), header);
    drag->setObjectName(QStringLiteral("tabletDragStep"));
    auto* radio = touchButton(tr("Connect"), header);
    radio->setObjectName(QStringLiteral("tabletRadio"));
    connect(radio, &QPushButton::clicked, this, &MainWindow::showConnectionDialog);
    identity->addWidget(brand);
    identity->addWidget(connection, 1);
    identity->addWidget(drag);
    identity->addWidget(radio);
    auto* more = touchButton(tr("More"), header);
    more->setObjectName(QStringLiteral("tabletMore"));
    identity->addWidget(more);
    connect(more, &QPushButton::clicked, this, &MainWindow::showTabletMore);
    rows->addLayout(identity);

    auto* tuning = header->tuning;
    auto* frequency = touchButton(tr("Choose a radio"), header);
    frequency->setObjectName(QStringLiteral("tabletFrequency"));
    frequency->setAccessibleName(tr("Receive frequency"));
    frequency->setAccessibleDescription(tr("Tap to enter a frequency in megahertz."));
    frequency->setMinimumHeight(60);
    connect(frequency, &QPushButton::clicked, this, &MainWindow::showTabletFrequencyEntry);
    auto* receiver = new GuardedComboBox(header);
    receiver->setMinimumHeight(kTouchTarget);
    receiver->setAccessibleName(tr("Active receiver"));
    connect(receiver, &QComboBox::currentIndexChanged, this, [this, receiver](int index) {
        setActiveSlice(receiver->itemData(index).toInt());
    });
    tuning->addWidget(frequency, 1);
    identity->insertWidget(2, receiver);
    rows->addLayout(tuning);

    auto* controls = new QHBoxLayout;
    auto* mode = new GuardedComboBox(header);
    mode->setAccessibleName(tr("Receive mode"));
    mode->setMinimumHeight(kTouchTarget);
    connect(mode, &QComboBox::currentTextChanged, this, [this](const QString& value) {
        if (auto* slice = activeSlice()) {
            slice->setMode(value);
        }
    });
    auto* down = touchButton(QStringLiteral("−"), header);
    auto* up = touchButton(QStringLiteral("+"), header);
    down->setAccessibleName(tr("Tune down one step"));
    up->setAccessibleName(tr("Tune up one step"));
    auto step = [this](int direction) {
        if (auto* slice = activeSlice(); slice && !slice->isLocked()) {
            const double target = slice->frequency()
                + direction * qMax(1, slice->stepHz()) / 1.0e6;
            applyTuneRequest(slice, target, TuneIntent::IncrementalTune, "tablet-step");
        }
    };
    connect(down, &QPushButton::clicked, this, [step] { step(-1); });
    connect(up, &QPushButton::clicked, this, [step] { step(1); });
    auto* mute = touchButton(tr("Mute"), header);
    mute->setCheckable(true);
    mute->setAccessibleName(tr("Mute active receiver"));
    connect(mute, &QPushButton::clicked, this, [this](bool checked) {
        if (auto* slice = activeSlice()) {
            slice->setAudioMute(checked);
        }
    });
    auto* lock = touchButton(tr("Lock"), header);
    lock->setCheckable(true);
    lock->setAccessibleName(tr("Lock receive frequency"));
    connect(lock, &QPushButton::clicked, this, [this](bool checked) {
        if (auto* slice = activeSlice()) {
            slice->setLocked(checked);
        }
    });
    mode->setMinimumWidth(96);
    controls->addWidget(mode, 1);
    controls->addWidget(down);
    auto* fine = new GuardedComboBox(header);
    fine->setObjectName(QStringLiteral("tabletFineStep"));
    fine->setAccessibleName(tr("Tuning step"));
    fine->setAccessibleDescription(tr("Step for the minus and plus buttons. Dragging tunes in 1 kHz steps."));
    for (int hz : {1, 10, 50, 100, 500, 1000, 5000, 10000}) {
        fine->addItem(hz < 1000 ? tr("%1 Hz").arg(hz) : tr("%1 kHz").arg(hz / 1000), hz);
    }
    connect(fine, &QComboBox::activated, this, [this, fine](int index) {
        if (activeSlice()) { applyOperatorTuningStep(fine->itemData(index).toInt()); }
    });
    controls->addWidget(fine);
    controls->addWidget(up);
    controls->addWidget(mute);
    controls->addWidget(lock);
    tuning->addLayout(controls);
    for (auto* combo : {receiver, mode, fine}) { prepareTabletCombo(combo); }
    styleTabletSurface(header);
    shell->insertWidget(0, header);

    auto* dock = new QWidget(centralWidget());
    dock->setObjectName(QStringLiteral("tabletDock"));
    auto* dockRow = new QHBoxLayout(dock);
    dockRow->setContentsMargins(12, 0, 0, 0);
    dockRow->setSpacing(0);
    styleTabletSurface(dock);

    auto* navigation = new QScrollArea(dock);
    navigation->setWidgetResizable(true);
    navigation->setFrameShape(QFrame::NoFrame);
    navigation->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    navigation->setFixedHeight(68);
    auto* actions = new QWidget(navigation);
    actions->setObjectName(QStringLiteral("tabletControls"));
    auto* nav = new QHBoxLayout(actions);
    nav->setContentsMargins(0, 8, 12, 8);
    nav->setSpacing(8);
    auto addAction = [this, actions, nav](const QString& name, const QString& id,
                                          void (MainWindow::*handler)()) {
        auto* button = touchButton(name, actions);
        button->setCheckable(true);
        button->setProperty("tabletTool", id);
        connect(button, &QPushButton::clicked, this, [this, id, handler] {
            if (tabletToolOpen(id)) { closeTabletTool(); }
            else if (handler) { (this->*handler)(); }
        });
        nav->addWidget(button, 1);
        return button;
    };
    auto* band = addAction(tr("Band"), QStringLiteral("band"), &MainWindow::showTabletBands);
    auto* filter = addAction(tr("Filter"), QStringLiteral("filter"), &MainWindow::showTabletFilters);
    filter->setObjectName(QStringLiteral("tabletFilter"));
    addAction(tr("Audio"), QStringLiteral("audio"), &MainWindow::showTabletReceiver);
    auto* dsp = addAction(tr("Aether DSP"), QStringLiteral("dsp"), &MainWindow::showTabletNoiseReduction);
    dsp->setObjectName(QStringLiteral("tabletAetherDsp"));
#ifdef AETHER_ASR_ENABLED
    auto* speech = addAction(tr("Copy Assist"), QStringLiteral("copy"), &MainWindow::showCopyAssist);
#else
    auto* speech = addAction(tr("Copy Assist"), QStringLiteral("copy"), nullptr);
    explainUnavailable(speech, tr("Speech recognition is not included in this build."));
#endif
    addAction(tr("Receivers"), QStringLiteral("station"), &MainWindow::showStationWorkspace);
    navigation->setWidget(actions);
    QScroller::grabGesture(navigation->viewport(), QScroller::TouchGesture);
    styleTabletSurface(actions);
    // Keep complete labels at narrow widths; the bar should scroll instead
    // of squeezing every button down to the generic touch-target minimum.
    for (auto* button : actions->findChildren<QPushButton*>()) {
        button->ensurePolished();
        button->setMinimumWidth(qMax(kTouchTarget, button->sizeHint().width()));
    }
    dockRow->addWidget(navigation, 1);
    shell->addWidget(dock);

    // Re-read the current slice instead of retaining one across band changes,
    // receiver deletion or session switches. This timer only paints live state.
    const auto tools = actions->findChildren<QPushButton*>();
    auto* refresh = m_tabletPane->refreshTimer;
    refresh->setInterval(150);
    connect(refresh, &QTimer::timeout, this,
            [this, connection, frequency, receiver, mode, down, up, mute, lock, fine, band,
             tools, drag, speech, filter] {
        auto* slice = activeSlice();
        for (auto* button : tools) {
            const QSignalBlocker block(button);
            button->setChecked(tabletToolOpen(button->property("tabletTool").toString()));
        }
        QString state = m_radioModel.isConnected()
            ? tr("Connected · %1").arg(m_radioModel.nickname()) : tr("Not connected");
        const QString method = activeAetherDspMethod();
        if (!method.isEmpty()) { state += QStringLiteral(" · ") + method; }
        if (m_monitorRouter && m_monitorRouter->selectedSource() < 0) {
            state += tr(" · Monitoring off");
        }
#ifdef AETHER_ASR_ENABLED
        const bool running = m_tabletTranscript && m_tabletTranscript->isAsrEnabled();
        speech->setText(running ? tr("● Copy Assist") : tr("Copy Assist"));
        speech->setAccessibleName(running ? tr("Copy Assist enabled") : tr("Copy Assist"));
#else
        Q_UNUSED(speech);
#endif
        connection->setText(state);
        drag->setText(slice && slice->isLocked() ? tr("Locked") : tr("Drag · 1 kHz"));
        fine->setEnabled(slice != nullptr);
        if (!slice) { fine->setCurrentIndex(-1); }
        const bool bandsReady = slice && bandPanelFor(spectrumForSlice(slice));
        filter->setEnabled(slice != nullptr);
        filter->setAccessibleDescription(slice
            ? tr("Change the receive passband. Dragging a slice only tunes the frequency.")
            : tr("Connect to a radio first."));
        band->setEnabled(bandsReady && !slice->isLocked());
        band->setAccessibleDescription(!slice ? tr("Connect to a radio first.")
            : slice->isLocked() ? tr("Unlock the receiver to change bands.")
            : !bandsReady ? tr("Waiting for the radio’s band list.") : tr("Choose a band."));
        const QSignalBlocker receiverBlock(receiver);
        const QSignalBlocker modeBlock(mode);
        const QSignalBlocker muteBlock(mute);
        const QSignalBlocker lockBlock(lock);
        QStringList ids;
        for (const auto* current : m_radioModel.slices()) {
            ids.append(QString::number(current->sliceId()));
        }
        if (receiver->property("sliceIds").toStringList() != ids) {
            receiver->clear();
            for (const auto* current : m_radioModel.slices()) {
                receiver->addItem(tr("RX %1").arg(current->letter()), current->sliceId());
            }
            receiver->setProperty("sliceIds", ids);
        }
        for (QWidget* control : std::array<QWidget*, 4>{receiver, mode, mute, lock}) {
            control->setEnabled(slice != nullptr);
            control->setAccessibleDescription(slice ? QString() : tr("Connect to a radio first."));
        }
        // Apply the final state once. Flipping enabled twice per refresh
        // clears focus and creates spurious accessibility notifications.
        const bool canTune = slice && !slice->isLocked();
        const QString tuningHelp = !slice ? tr("Connect to a radio first.")
            : !canTune ? tr("Unlock the receiver to tune.") : QString();
        frequency->setEnabled(canTune);
        frequency->setAccessibleDescription(canTune
            ? tr("Tap to enter a frequency in megahertz.") : tuningHelp);
        frequency->setToolTip(tuningHelp);
        const QString stepText = canTune ? tr("%1 Hz per step").arg(slice->stepHz()) : tuningHelp;
        for (auto* button : {down, up}) {
            button->setEnabled(canTune);
            button->setToolTip(stepText);
            button->setAccessibleDescription(stepText);
        }
        if (!slice) {
            frequency->setText(tr("Choose a radio"));
            mode->clear();
            mode->setProperty("modeList", QStringList());
            return;
        }
        receiver->setCurrentIndex(receiver->findData(slice->sliceId()));
        frequency->setText(tr("%1 MHz").arg(slice->frequency(), 0, 'f', 6));
        QStringList modes = slice->modeList();
        if (modes.isEmpty()) {
            const auto control = m_radioModel.backendCapabilities().receiveModeControl;
            modes = control ? control->modes : QStringList{slice->mode()};
        }
        modes = filterUnavailableDigitalVoiceModes(modes);
        if (mode->property("modeList").toStringList() != modes) {
            mode->clear();
            mode->addItems(modes);
            mode->setProperty("modeList", modes);
        }
        mode->setCurrentText(slice->mode());
        mute->setChecked(slice->audioMute());
        lock->setChecked(slice->isLocked());
        if (fine->findData(slice->stepHz()) < 0) {
            fine->addItem(tr("%1 Hz").arg(slice->stepHz()), slice->stepHz());
        }
        fine->setCurrentIndex(fine->findData(slice->stepHz()));
    });
    refresh->start();
}

void MainWindow::showTabletFrequencyEntry()
{
    QPointer<SliceModel> slice = activeSlice();
    if (!slice || tuneBlockedByGuards(slice)) {
        return;
    }
    QVBoxLayout* layout = nullptr;
    closeTabletTool();
    auto* sheet = touchSheet(tr("Tune receiver %1").arg(slice->letter()), this, &layout);
    auto* entry = new QLineEdit(QString::number(slice->frequency(), 'f', 6), sheet);
    entry->setObjectName(QStringLiteral("tabletFrequencyEntry"));
    entry->setAccessibleName(tr("Frequency in MHz"));
    entry->setAccessibleDescription(tr("Enter megahertz, for example 14.074."));
    entry->setReadOnly(true); // The large keypad avoids a keyboard covering the spectrum.
    entry->setAlignment(Qt::AlignRight);
    entry->setMaxLength(12);
    entry->selectAll();
    entry->setProperty("replaceOnNextKey", true);
    layout->addWidget(entry);
    auto* keypad = new QGridLayout;
    const QStringList keys{QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3"),
                           QStringLiteral("4"), QStringLiteral("5"), QStringLiteral("6"),
                           QStringLiteral("7"), QStringLiteral("8"), QStringLiteral("9"),
                           QStringLiteral("."), QStringLiteral("0"), tr("Delete")};
    for (int i = 0; i < keys.size(); ++i) {
        auto* key = touchButton(keys[i], sheet);
        key->setMinimumHeight(56);
        keypad->addWidget(key, i / 3, i % 3);
        connect(key, &QPushButton::clicked, sheet, [entry, text = keys[i], erase = i == keys.size() - 1] {
            // iOS clears a line edit's selection when a keypad button gains
            // focus. Track replacement explicitly so the first tap never
            // appends to the current frequency.
            QString value = entry->property("replaceOnNextKey").toBool()
                ? QString() : entry->text();
            entry->setProperty("replaceOnNextKey", false);
            if (erase) {
                value.chop(1);
            } else if (text != QStringLiteral(".") || !value.contains(QLatin1Char('.'))) {
                value += text;
            }
            entry->setText(value);
        });
    }
    layout->addLayout(keypad);
    auto* error = new QLabel(sheet);
    error->setWordWrap(true);
    error->setAccessibleName(tr("Frequency validation"));
    layout->addWidget(error);
    auto* tune = touchButton(tr("Tune"), sheet);
    layout->addWidget(tune);
    connect(tune, &QPushButton::clicked, sheet, [this, sheet, entry, error, slice] {
        bool valid = false;
        const double mhz = entry->text().toDouble(&valid);
        if (!valid || !std::isfinite(mhz) || mhz <= 0.0 || mhz > 100000.0) {
            error->setText(tr("Enter a valid frequency in MHz."));
            return;
        }
        if (!slice || m_radioModel.slice(slice->sliceId()) != slice || tuneBlockedByGuards(slice)) {
            error->setText(tr("The receiver is unavailable or locked."));
            return;
        }
        applyTuneRequest(slice, mhz, TuneIntent::CommandedTargetCenter, "tablet-keypad");
        sheet->accept();
    });
    sheet->show();
}

void MainWindow::showTabletBands()
{
    auto* slice = activeSlice();
    auto* panel = slice ? bandPanelFor(spectrumForSlice(slice)) : nullptr;
    if (!panel || slice->isLocked()) { return; }

    // Mirror the connected radio's grid, including declared bands, range
    // gates and transverters. The menu still owns all recall and mode logic.
    auto* page = new QWidget(m_tabletPane);
    auto* grid = new QGridLayout(page);
    grid->setSpacing(8);
    int n = 0;
    const QPointer<SliceModel> original(slice);
    const QPointer<QWidget> sourcePanel(panel);
    QList<std::pair<QPointer<QPushButton>, QPushButton*>> buttons;
    for (auto* source : panel->findChildren<QPushButton*>(QString(), Qt::FindDirectChildrenOnly)) {
        if (source->isHidden() || source->text().isEmpty()) { continue; }
        bool metres = false;
        source->text().toInt(&metres);
        auto* button = touchButton(metres ? tr("%1 m").arg(source->text()) : source->text(), page);
        button->setCheckable(source->isCheckable());
        buttons.emplaceBack(source, button);
        grid->addWidget(button, n / 3, n % 3);
        ++n;
        connect(button, &QPushButton::clicked, page,
                [this, original, sourcePanel, target = QPointer<QPushButton>(source)] {
            if (original && original == activeSlice() && !original->isLocked() && target && target->isEnabled()
                && sourcePanel && sourcePanel == bandPanelFor(spectrumForSlice(original))) {
                closeTabletTool();
                target->click();
            }
        });
    }
    // Discovery can replace the entire band grid after the first slice
    // appears. Follow the replacement and the selected receiver in place.
    const auto sync = [this, page, original, sourcePanel, buttons] {
        if (!page->isVisible()) { return; }
        auto* current = activeSlice();
        if (!current || current->isLocked()) { closeTabletTool(); return; }
        auto* livePanel = bandPanelFor(spectrumForSlice(current));
        if (current != original || !sourcePanel || sourcePanel != livePanel) {
            if (livePanel) { showTabletBands(); }
            else { closeTabletTool(); }
            return;
        }
        for (const auto& [source, button] : buttons) {
            if (!source) {
                explainUnavailable(button, tr("Waiting for the radio’s band list."));
                continue;
            }
            button->setChecked(source->isChecked());
            if (!source->isEnabled()) {
                explainUnavailable(button, source->toolTip().isEmpty()
                    ? tr("Outside the tuning range of this radio.") : source->toolTip());
            } else if (!button->isEnabled()) {
                button->setEnabled(true);
                button->setToolTip({});
                button->setAccessibleDescription({});
            }
        }
    };
    connect(m_tabletPane->refreshTimer, &QTimer::timeout, page, sync);
    grid->setRowStretch((n + 2) / 3, 1);
    styleTabletSurface(page);
    showTabletTool(QStringLiteral("band"), tr("Band"), page);
    sync();
}

void MainWindow::showTabletFilters()
{
    auto* slice = activeSlice();
    if (!slice) { closeTabletTool(); return; }
    const auto currentFlag = [this]() -> VfoWidget* {
        auto* receiver = activeSlice();
        auto* display = receiver ? spectrumForSlice(receiver) : nullptr;
        return display ? display->vfoWidget(receiver->sliceId()) : nullptr;
    };
    const QPointer<VfoWidget> flag = currentFlag();
    const QPointer<SliceModel> original = slice;
    const QString mode = slice->mode();
    const auto current = [this, original, mode, flag, currentFlag] {
        return original && activeSlice() == original && original->mode() == mode
            && flag == currentFlag();
    };
    auto* page = new QWidget(m_tabletPane);
    auto* layout = new QVBoxLayout(page);
    layout->setSpacing(10);
    auto* summary = new QLabel(page);
    summary->setTextFormat(Qt::PlainText);
    summary->setWordWrap(true);
    layout->addWidget(summary);

    // Use the VFO's actual choices and actions, including hardware preset IDs,
    // the operator's custom edges, and the mode-specific width convention.
    auto* grid = new QGridLayout;
    grid->setSpacing(8);
    layout->addLayout(grid);
    QList<std::pair<QPointer<QPushButton>, QPushButton*>> presets;
    if (flag) {
        for (auto* source : flag->filterPresetButtons()) {
            auto* button = touchButton(source->text(), page);
            const int index = presets.size();
            button->setObjectName(QStringLiteral("tabletFilterPreset%1").arg(index));
            button->setCheckable(true);
            button->setAccessibleName(tr("Receive filter %1").arg(source->text()));
            button->setAccessibleDescription(source->toolTip());
            grid->addWidget(button, index / 4, index % 4);
            presets.emplaceBack(source, button);
            connect(button, &QPushButton::clicked, page,
                    [current, target = QPointer<QPushButton>(source)] {
                if (current() && target && target->isEnabled()) { target->click(); }
            });
        }
    }
    auto* edgeGrid = new QGridLayout;
    edgeGrid->setHorizontalSpacing(10);
    edgeGrid->setVerticalSpacing(8);
    layout->addLayout(edgeGrid);
    auto* low = new QLabel(page);
    auto* high = new QLabel(page);
    edgeGrid->addWidget(low, 0, 0);
    edgeGrid->addWidget(high, 1, 0);
    edgeGrid->setColumnStretch(0, 1);
    QList<QPushButton*> steps;
    const auto adjust = [current, original, flag](int index, bool apply) {
        if (!current() || !flag) { return false; }
        const int delta = (index % 2) ? 50 : -50;
        const qint64 lo = qint64(original->filterLow()) + (index < 2 ? delta : 0);
        const qint64 hi = qint64(original->filterHigh()) + (index >= 2 ? delta : 0);
        // Match the VFO's custom edge editor limits, including the 50 Hz step.
        if (lo < -20000 || hi > 20000 || lo >= hi || !flag->canAdjustReceiveFilter(lo, hi)) { return false; }
        if (apply) { original->setFilterWidth(lo, hi); }
        return true;
    };
    for (int i = 0; i < 4; ++i) {
        auto* button = touchButton(i % 2 ? tr("+50 Hz") : tr("−50 Hz"), page);
        button->setAccessibleName(i < 2 ? tr("Low cut %1").arg(button->text())
                                        : tr("High cut %1").arg(button->text()));
        edgeGrid->addWidget(button, i / 2, 1 + i % 2);
        steps.append(button);
        connect(button, &QPushButton::clicked, page, [adjust, i] { adjust(i, true); });
    }
    auto* hint = new QLabel(page);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    layout->addStretch();
    const auto sync = [this, page, current, original, flag, presets, summary, low, high, steps, adjust, hint] {
        if (!page->isVisible()) { return; }
        // A mode change, slice switch or radio update can rebuild the VFO grid.
        if (!current() || (flag && flag->filterPresetButtons().size() != presets.size())) {
            showTabletFilters();
            return;
        }
        for (const auto& [source, button] : presets) {
            if (!source) { showTabletFilters(); return; }
            button->setChecked(source->isChecked());
            button->setEnabled(source->isEnabled());
            button->setAccessibleDescription(source->isEnabled() ? source->toolTip()
                : tr("This preset is unavailable for this receiver."));
        }
        const int lo = original->filterLow();
        const int hi = original->filterHigh();
        summary->setText(tr("RX %1  ·  %2  ·  %3 Hz wide").arg(original->letter(), original->mode()).arg(hi - lo));
        low->setText(tr("Low cut   %1 Hz").arg(lo));
        high->setText(tr("High cut   %1 Hz").arg(hi));
        bool adjustable = false;
        for (int i = 0; i < steps.size(); ++i) {
            const bool allowed = adjust(i, false);
            adjustable |= allowed;
            steps[i]->setEnabled(allowed);
            steps[i]->setAccessibleDescription(allowed ? QString()
                : tr("This receiver or mode does not allow that filter edge."));
        }
        hint->setText(presets.isEmpty() ? tr("No adjustable filter is available in this mode.")
            : !adjustable ? tr("This receiver uses preset widths.")
            : tr("Drag the slice to tune without changing these cuts."));
    };
    connect(m_tabletPane->refreshTimer, &QTimer::timeout, page, sync);
    styleTabletSurface(page);
    showTabletTool(QStringLiteral("filter"), tr("Filter"), page);
    sync();
}

void MainWindow::showTabletMore()
{
    if (tabletToolOpen(QStringLiteral("more"))) { closeTabletTool(); return; }
    if (m_appletPanel->isVisible()) { m_appletPanel->hide(); return; }
    auto* page = new QWidget(m_tabletPane);
    auto* layout = new QVBoxLayout(page);
    auto* settings = touchButton(tr("Radio Setup"), page);
    connect(settings, &QPushButton::clicked, this, [this] { openRadioSetupPage(); });
    layout->addWidget(settings);
    auto* all = touchButton(tr("All controls"), page);
    connect(all, &QPushButton::clicked, this, [this] {
        closeTabletTool();
        m_appletPanel->show();
    });
    layout->addWidget(all);
    layout->addStretch();
    styleTabletSurface(page);
    showTabletTool(QStringLiteral("more"), tr("More"), page);
}

void MainWindow::showTabletReceiver()
{
    auto* sheet = new QWidget(m_tabletPane);
    auto* layout = new QVBoxLayout(sheet);
    auto* instructions = new QLabel(sheet);
    instructions->setTextFormat(Qt::PlainText);
    instructions->setObjectName(QStringLiteral("tabletRoute"));
    instructions->setWordWrap(true);
    layout->addWidget(instructions);
    auto* gainLabel = new QLabel(tr("Audio level"), sheet);
    auto* gain = new GuardedSlider(Qt::Horizontal, sheet);
    gain->setAccessibleName(tr("Receiver audio level"));
    gain->setRange(0, 100);
    layout->addWidget(gainLabel);
    layout->addWidget(gain);
    auto* agcLabel = new QLabel(tr("AGC threshold"), sheet);
    auto* agc = new GuardedSlider(Qt::Horizontal, sheet);
    agc->setAccessibleName(tr("AGC threshold"));
    layout->addWidget(agcLabel);
    layout->addWidget(agc);
    connect(gain, &QSlider::valueChanged, this, [this](int value) {
        if (auto* slice = activeSlice()) {
            slice->setAudioGain(static_cast<float>(value));
        }
    });
    connect(agc, &QSlider::valueChanged, this, [this](int value) {
        if (auto* slice = activeSlice()) {
            slice->setAgcTKnobLevel(value);
        }
    });
    auto* record = touchButton(tr("Record audio"), sheet);
    auto* play = touchButton(tr("Play audio"), sheet);
    auto* remove = touchButton(tr("Close receiver"), sheet);
    auto* row = new QHBoxLayout;
    row->addWidget(record);
    row->addWidget(play);
    layout->addLayout(row);
    layout->addSpacing(16);
    layout->addWidget(remove);
    layout->addStretch();
    const std::array<QPushButton*, 3> actions{record, play, remove};
    const auto currentActions = [this]() -> QList<QPushButton*> {
        auto* slice = activeSlice();
        auto* display = slice ? spectrumForSlice(slice) : nullptr;
        auto* flag = display ? display->vfoWidget(slice->sliceId()) : nullptr;
        return flag ? flag->tabletReceiverActions() : QList<QPushButton*>{};
    };
    for (int i = 0; i < 3; ++i) {
        connect(actions[i], &QPushButton::clicked, sheet, [this, i, currentActions] {
            QPointer<QPushButton> source = currentActions().value(i);
            if (i == 2) { closeTabletTool(); }
            if (source && source->isEnabled()) { source->click(); }
        });
    }
    auto* timer = new QTimer(sheet);
    const auto sync = [this, actions, currentActions, instructions, gain, gainLabel, agc, agcLabel] {
        auto* slice = activeSlice();
        const auto sources = currentActions();
        for (int i = 0; i < 3; ++i) {
            auto* source = sources.value(i);
            auto* button = actions[i];
            button->setEnabled(source && source->isEnabled());
            button->setAccessibleDescription(button->isEnabled() ? QString()
                : i == 1 ? tr("Record audio before playing it.") : tr("Choose a receiver first."));
            if (i == 0) { button->setText(source && source->isChecked() ? tr("Stop recording") : tr("Record audio")); }
            if (i == 1) { button->setText(source && source->isChecked() ? tr("Stop playback") : tr("Play audio")); }
            if (i == 2) { button->setText(slice ? tr("Close receiver %1").arg(slice->letter()) : tr("Close receiver")); }
            button->setAccessibleName(button->text());
        }
        gain->setEnabled(slice != nullptr);
        agc->setEnabled(slice != nullptr);
        const auto* station = findChild<StationWorkspace*>();
        QString monitor = station ? station->monitorStatus() : tr("Monitor source · Primary radio");
        if (!station && !m_radioModel.isConnected()) { monitor = tr("Primary radio disconnected"); }
        else if (!station && AppSettings::instance().value("PcAudioEnabled", "True").toString() != "True") {
            monitor = tr("iPad audio off");
        }
        const auto output = m_audio ? m_audio->outputDevice() : QAudioDevice();
        const QString route = output.isNull() ? QMediaDevices::defaultAudioOutput().description() : output.description();
        instructions->setText(monitor + (route.isEmpty() || route == QStringLiteral("default")
            ? tr(" · System output") : tr(" · %1").arg(route)));
        if (!slice) {
            gainLabel->setText(tr("Choose a receiver to adjust the level."));
            agcLabel->setText(tr("AGC threshold"));
            gain->setAccessibleDescription(tr("Connect to a radio first."));
            agc->setAccessibleDescription(tr("Connect to a radio first."));
            return;
        }
        gain->setAccessibleDescription(tr("Receiver gain for RX %1").arg(slice->letter()));
        agc->setAccessibleDescription(tr("AGC threshold for RX %1").arg(slice->letter()));
        const QSignalBlocker gainBlock(gain);
        const QSignalBlocker agcBlock(agc);
        if (!gain->isSliderDown()) {
            gain->setValue(qRound(slice->audioGain()));
        }
        if (!agc->isSliderDown()) {
            agc->setRange(slice->agcTKnobMinimum(), slice->agcTKnobMaximum());
            agc->setValue(slice->agcTKnobLevel());
        }
        gainLabel->setText(tr("RX %1 · %2%").arg(slice->letter()).arg(gain->value())
                           + (slice->audioMute() ? tr(" · Muted") : QString()));
        agcLabel->setText(tr("AGC threshold · %1").arg(agc->value()));
    };
    connect(timer, &QTimer::timeout, sheet, sync);
    sync();
    timer->start(250);
    styleTabletSurface(sheet);
    showTabletTool(QStringLiteral("audio"), tr("Audio"), sheet);
}

void MainWindow::showTabletNoiseReduction()
{
    auto* sheet = new QWidget(m_tabletPane);
    auto* layout = new QVBoxLayout(sheet);
    auto* grid = new QGridLayout;
    layout->addLayout(grid);
    int position = 0;
    auto* note = new QLabel(tr("Process received audio on this iPad."), sheet);
    note->setWordWrap(true);
    layout->insertWidget(0, note);
    const QStringList methods{QStringLiteral("NR2"), QStringLiteral("RN2"),
                              QStringLiteral("NR4"), QStringLiteral("NNR"),
                              QStringLiteral("MNR")};
    QList<QPushButton*> choices;
    const QString selected = activeAetherDspMethod();
    for (const QString& method : methods) {
        auto* button = touchButton(method, sheet);
        choices.append(button);
        button->setCheckable(true);
        button->setChecked(selected == method);
        button->setAccessibleName(tr("%1 noise reduction").arg(method));
        connect(button, &QPushButton::clicked, this, [this, method](bool enabled) {
            setAetherDspMethodEnabled(method, enabled);
        });
#ifndef HAVE_SPECBLEACH
        if (method == QStringLiteral("NR4")) {
            explainUnavailable(button, tr("NR4 is not included in this build."));
        }
#endif
#ifndef __APPLE__
        if (method == QStringLiteral("MNR")) {
            explainUnavailable(button, tr("MNR requires Apple Accelerate."));
        }
#endif
        grid->addWidget(button, position / 3, position % 3);
        ++position;
    }
    connect(m_tabletPane->refreshTimer, &QTimer::timeout, sheet, [this, choices] {
        const QString method = activeAetherDspMethod();
        for (auto* button : choices) {
            const QSignalBlocker block(button);
            button->setChecked(button->text() == method);
        }
    });
    auto* dsp = touchButton(tr("Full settings"), sheet);
    connect(dsp, &QPushButton::clicked, this, [this] { ensureAetherRxDialog(); });
    auto* settings = touchButton(tr("NR4 settings"), sheet);
#ifdef HAVE_SPECBLEACH
    connect(settings, &QPushButton::clicked, this, [this] { showNr4ParamPopup({}); });
#else
    explainUnavailable(settings, tr("NR4 is not included in this build."));
#endif
    layout->addWidget(settings);
    layout->addWidget(dsp);
    layout->addStretch();
    styleTabletSurface(sheet);
    showTabletTool(QStringLiteral("dsp"), tr("Aether DSP"), sheet);
}

} // namespace AetherSDR
