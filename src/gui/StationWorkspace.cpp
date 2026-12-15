#include "gui/StationWorkspace.h"
#include "gui/TabletUi.h"
#include "core/AppSettings.h"
#include "gui/StationReceiverPanel.h"
#include "gui/ConnectionPanel.h"
#include "models/SliceModel.h"
#include "models/PanadapterModel.h"
#include <QMenu>
#include <QTabWidget>
#include <QTabBar>
#include <QAction>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QComboBox>
#include <QCheckBox>
#include <QSignalBlocker>
#include <utility>

namespace AetherSDR {
StationWorkspace::StationWorkspace(RadioModel* primary, QWidget* parent)
    : CanonCanvas(parent), m_primary(primary)
{
    setObjectName(QStringLiteral("stationWorkspace"));
    setCloseButtonVisible(false);
    auto* layout = new QVBoxLayout(bodyWidget());
    auto* headerWidget = new QWidget(bodyWidget());
    auto* header = new QHBoxLayout(headerWidget);
    header->setContentsMargins(0, 0, 0, 0);
    auto* add = new QPushButton(tr("Add receiver…"), bodyWidget());
    add->setAccessibleName(tr("Add independent receiver"));
    add->setAccessibleDescription(tr("Connect another receiver without disconnecting the primary radio."));
    header->addWidget(add);
    auto* monitorLabel = new QLabel(tr("Listen to:"), bodyWidget());
    m_monitor = new QComboBox(bodyWidget());
    m_monitor->setObjectName(QStringLiteral("stationMonitorSource"));
    m_monitor->setAccessibleName(tr("Radio for PC audio"));
    m_monitor->setAccessibleDescription(tr("Select one radio or Off. PC Audio must also be enabled; selection does not enable it."));
    m_monitor->addItem(tr("Primary radio"), 0);
    m_monitor->addItem(tr("Off"), -1);
    monitorLabel->setBuddy(m_monitor);
    header->addWidget(monitorLabel); header->addWidget(m_monitor);
    connect(m_monitor, &QComboBox::activated, this, [this] {
        selectMonitor(m_monitor->currentData().toInt());
    });
    m_hint = new QLabel(tr("Use your transmit radio as primary and add receivers here. Additional receivers cannot transmit. Listen to changes audio only."), bodyWidget());
    m_hint->setWordWrap(true);
    if (tabletUiEnabled()) {
        header->setStretch(header->indexOf(m_monitor), 1);
        layout->addWidget(headerWidget);
        layout->addWidget(m_hint);
    } else {
        header->addWidget(m_hint, 1);
        layout->addWidget(headerWidget);
    }
    m_monitorStatus = new QLabel(bodyWidget());
    m_monitorStatus->setObjectName(QStringLiteral("stationMonitorStatus"));
    m_monitorStatus->setWordWrap(true);
    m_monitorStatus->setTextFormat(Qt::PlainText);
    layout->addWidget(m_monitorStatus);
    connect(&m_station, &RadioStation::receiveInterruptionChanged,
            this, &StationWorkspace::refreshMonitorStatus);
    connect(this, &StationWorkspace::receiversChanged, this, &StationWorkspace::refreshMonitorStatus);
    m_station.watchTransmitter(primary);
    m_transmitPrimary = new QCheckBox(tr("Allow transmit on primary radio"), bodyWidget());
    m_transmitPrimary->setObjectName(QStringLiteral("stationTransmitPrimary"));
    layout->addWidget(m_transmitPrimary);
    if (m_primary) {
        m_primary->setStationTransmitAllowed(false);
        connect(m_primary, &RadioModel::connectionStateChanged, this, [this](bool connected) {
            if (!connected && m_primary) { m_primary->setStationTransmitAllowed(false); }
            refreshMonitorStatus();
            refreshTransmitPermission();
        });
        connect(m_primary, &RadioModel::capabilitiesChanged, this, [this] { refreshTransmitPermission(); });
    }
    connect(m_transmitPrimary, &QCheckBox::toggled, this, [this](bool allowed) {
        if (m_primary) { m_primary->setStationTransmitAllowed(allowed && m_primary->isConnected()
            && m_primary->backendCapabilities().canTransmit); }
        refreshTransmitPermission();
        emit primaryTransmitPermissionChanged(m_primary && m_primary->stationTransmitAllowed());
    });
    refreshTransmitPermission();
    if (tabletUiEnabled()) {
        // Give each receiver a usable display area in both iPad orientations.
        m_receiverTabs = new QTabWidget(bodyWidget());
        m_receiverTabs->setObjectName(QStringLiteral("stationReceiverTabs"));
        m_receiverTabs->setAccessibleName(tr("Additional receivers"));
        m_receiverTabs->tabBar()->setStyleSheet(QStringLiteral(
            "QTabBar::tab { min-height: 48px; min-width: 100px; padding: 0 12px; }"));
        m_receiverTabs->tabBar()->setExpanding(true);
        layout->addWidget(m_receiverTabs, 1);
        // Keep the empty state compact and give added receivers the spare space.
        headerWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        m_hint->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        m_monitorStatus->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        styleTabletSurface(m_hint);
        styleTabletSurface(m_monitorStatus);
        prepareTabletCombo(m_monitor);
        styleTabletSurface(headerWidget);
        styleTabletSurface(m_transmitPrimary);
        prepareTabletControls(headerWidget);
        m_transmitPrimary->setMinimumHeight(48);
    } else {
        auto* scroll = new QScrollArea(bodyWidget());
        scroll->setWidgetResizable(true);
        auto* content = new QWidget(scroll);
        m_receivers = new QVBoxLayout(content);
        m_receivers->addStretch();
        scroll->setWidget(content);
        layout->addWidget(scroll, 1);
    }
    refreshMonitorStatus();
    connect(add, &QPushButton::clicked, this, [this] { showConnect(); });
    connect(&m_station, &RadioStation::sessionRemoved, this, [this](int id) {
        emit monitorAvailabilityChanged(id + 1, false);
        if (m_monitor->currentData().toInt() == id + 1) { selectMonitor(-1); }
        const QSignalBlocker blocker(m_monitor);
        m_monitor->removeItem(m_monitor->findData(id + 1));
        auto* panel = m_panels.take(id);
        if (panel) {
            panel->detach();
            if (m_receiverTabs) { m_receiverTabs->removeTab(m_receiverTabs->indexOf(panel)); }
            else { m_receivers->removeWidget(panel); }
            panel->hide(); panel->deleteLater();
        }
        emit receiversChanged();
    });
    connect(&m_station, &RadioStation::audioFrameReady, this,
        [this](int id, quint64 revision, const PcmFrame& frame) {
            if (m_station.acceptsAudio(id, revision, frame)) { emit monitorFrameReady(id + 1, frame); }
        });
}
QString StationWorkspace::monitorStatus() const
{
    const int source = m_monitor->currentData().toInt();
    if (source < 0) { return tr("Monitoring off"); }
    if (m_station.receiveInterrupted()) {
        return tr("Receive audio paused. Waiting for the primary radio to return to receive.");
    }
    const auto* session = source > 0 ? m_station.session(source - 1) : nullptr;
    const bool connected = source == 0 ? m_primary && m_primary->isConnected()
                                       : session && session->radioModel().isConnected();
    if (!connected) { return tr("%1 disconnected").arg(m_monitor->currentText()); }
    if (AppSettings::instance().value("PcAudioEnabled", "True").toString() != "True") {
        return tabletUiEnabled() ? tr("iPad audio off") : tr("PC Audio off");
    }
    return tr("Monitor source · %1").arg(m_monitor->currentText());
}

void StationWorkspace::refreshMonitorStatus()
{
    m_monitorStatus->setText(monitorStatus());
    if (m_receiverTabs) {
        m_receiverTabs->setVisible(!m_panels.isEmpty());
        bodyWidget()->layout()->setAlignment(m_panels.isEmpty() ? Qt::AlignTop : Qt::Alignment{});
        m_hint->setText(m_panels.isEmpty()
            ? tr("No additional receivers. Tap Add receiver to listen to another radio.")
            : tr("Choose the speaker source with Listen to. Additional radios are receive-only."));
    }
}

void StationWorkspace::refreshTransmitPermission()
{
    const bool available = m_primary && m_primary->isConnected()
        && m_primary->backendCapabilities().canTransmit;
    if (!available && m_primary) { m_primary->setStationTransmitAllowed(false); }
    const QSignalBlocker blocker(m_transmitPrimary);
    m_transmitPrimary->setChecked(available && m_primary->stationTransmitAllowed());
    m_transmitPrimary->setEnabled(available);
    m_transmitPrimary->setToolTip(available
        ? tr("Only the primary radio may transmit. Selecting a receiver for listening does not change this designation.")
        : tr("Connect a transmit-capable primary radio before enabling transmit. Additional radios remain receive-only."));
    m_transmitPrimary->setAccessibleDescription(available
        ? tr("Explicitly designate the primary radio for transmit. This does not key it. Permission clears on disconnect.")
        : m_transmitPrimary->toolTip());
}
StationWorkspace::~StationWorkspace()
{
    if (m_primary) { m_primary->setStationTransmitAllowed(false); }
    if (m_connection) { delete m_connection.data(); }
    for (auto* panel : std::as_const(m_panels)) { panel->detach(); }
    for (int id : m_station.sessionIds()) { m_station.removeSession(id); }
}
void StationWorkspace::selectMonitor(int source)
{
    if (!m_station.selectAudioSession(source > 0 ? source - 1 : -1)) { return; }
    const QSignalBlocker blocker(m_monitor);
    m_monitor->setCurrentIndex(m_monitor->findData(source));
    refreshMonitorStatus();
    emit monitorSelectionChanged(source);
}
void StationWorkspace::showConnect(int receiverId)
{
    auto* receiver = receiverId >= 0 ? m_station.session(receiverId) : nullptr;
    if (receiverId >= 0 && (!receiver || receiver->radioModel().isConnected()
        || receiver->radioModel().isConnectAttemptInFlight())) { return; }
    if (m_connection && (!m_connection->isVisible() || m_connectionSession != receiverId)) {
        m_connection->hide();
        m_connection->deleteLater();
        m_connection.clear();
    }
    if (!m_connection) {
        m_connection = new ConnectionPanel(this);
        if (AppSettings::instance().value("ShowDemoRadio", "True").toString() == "True") {
            m_connection->addDemoRadio();
        }
        m_connectionSession = receiverId;
        m_connection->setAttribute(Qt::WA_DeleteOnClose);
        m_connection->setWindowTitle(receiver
            ? tr("Reconnect %1").arg(receiver->label()) : tr("Add independent receiver"));
        if (receiver) { m_connection->selectManualConnection(receiver->radioModel().lastRadioInfo()); }
        else { m_connection->selectManualConnection(); }
        const QPointer<ConnectionPanel> form(m_connection);
        const auto submit = [this, form, receiverId](const RadioInfo& info, const QVariantMap& options) {
            if (!form || m_connection != form || !form->isVisible()) { return; }
            if (receiverId >= 0) { reconnectReceiver(receiverId, info, options); }
            else { addReceiver(info, options); }
        };
        connect(m_connection, &ConnectionPanel::connectRequested, this,
            [submit](const RadioInfo& info) { submit(info, {}); });
        connect(m_connection, &ConnectionPanel::connectWithOptionsRequested, this,
            submit);
    }
    m_connection->fitAndClampToScreen(screen());
    m_connection->show(); m_connection->raise(); m_connection->activateWindow();
}
void StationWorkspace::addReceiver(const RadioInfo& info, const QVariantMap& options)
{
    if (m_panels.size() >= 2) {
        if (m_connection) { m_connection->setStatusText(tr("Two additional receivers are already open. Remove one before adding another.")); }
        return;
    }
    const int id = m_station.addSession(tr("%1 · %2:%3").arg(info.model, info.address.toString()).arg(info.port));
    auto* session = m_station.session(id);
    if (!session) { return; }
    connect(&session->radioModel(), &RadioModel::connectionStateChanged, this, [this, id](bool connected) {
        if (m_station.session(id)) { emit monitorAvailabilityChanged(id + 1, connected); }
        emit receiversChanged();
    });
    connect(&session->radioModel(), &RadioModel::infoChanged, this, &StationWorkspace::receiversChanged);
    m_monitor->addItem(session->label(), id + 1);
    auto* panel = new StationReceiverPanel(session, this);
    m_panels.insert(id, panel);
    if (m_receiverTabs) {
        m_receiverTabs->addTab(panel, tr("Receiver %1").arg(id + 1));
        m_receiverTabs->setCurrentWidget(panel);
    } else {
        m_receivers->insertWidget(m_receivers->count() - 1, panel, 1);
    }
    panel->setMinimumHeight(340);
    connect(panel, &StationReceiverPanel::removeRequested, this, [this](int removeId) { m_station.removeSession(removeId); });
    connect(panel, &StationReceiverPanel::reconnectRequested, this, &StationWorkspace::showConnect);
    connectReceiver(id, info, options);
    emit receiversChanged();
}
void StationWorkspace::reconnectReceiver(int id, const RadioInfo& info, const QVariantMap& options)
{
    auto* session = m_station.session(id);
    if (!session || session->radioModel().isConnected() || session->radioModel().isConnectAttemptInFlight()) { return; }
    const RadioInfo previous = session->radioModel().lastRadioInfo();
    if (info.family != previous.family || info.address != previous.address || info.port != previous.port) {
        if (m_connection) { m_connection->setStatusText(tr("Reconnect uses this receiver's original type, address and port. To change receivers, remove this panel and use Add receiver.")); }
        return;
    }
    connectReceiver(id, info, options);
}
void StationWorkspace::connectReceiver(int id, const RadioInfo& info, const QVariantMap& options)
{
    auto* session = m_station.session(id);
    if (!session) { return; }
    const QPointer<ConnectionPanel> form(m_connection);
    if (form) {
        // The form owns staged credentials for exactly this attempt. A late
        // response cannot acknowledge a different receiver's newer form.
        connect(&session->radioModel(), &RadioModel::connectionStateChanged, form,
            [this, form, id](bool connected) {
                if (form && form == m_connection && m_station.session(id)) { form->setConnected(connected); }
            });
        connect(&session->radioModel(), &RadioModel::connectionError, form,
            [this, form, id](const QString& error) {
                if (form && form == m_connection && m_station.session(id)) {
                    form->setConnected(false); form->setStatusText(error);
                }
            });
    }
    if (m_connection) { m_connection->hide(); }
    session->radioModel().connectToRadioWithOptions(info, options);
}
QList<RadioTabEntry> StationWorkspace::receiverTabs() const
{
    QList<RadioTabEntry> result;
    for (const int id : m_station.sessionIds()) {
        const auto* session = m_station.session(id);
        if (!session) { continue; }
        const auto& model = session->radioModel();
        RadioTabEntry entry;
        entry.id = QStringLiteral("station:%1").arg(id);
        entry.name = session->label();
        entry.model = model.model();
        entry.transport = model.lastRadioInfo().address.toString();
        entry.detail = model.isConnected() ? tr("RX only") : tr("Disconnected · RX only");
        entry.status = model.isConnected() ? RadioTabStatus::Connected : RadioTabStatus::Available;
        result.append(entry);
    }
    return result;
}
RadioModel* StationWorkspace::receiverModel(const QString& tabId) const
{
    for (const int id : m_station.sessionIds()) {
        if (tabId == QStringLiteral("station:%1").arg(id)) {
            auto* session = m_station.session(id);
            return session ? &session->radioModel() : nullptr;
        }
    }
    return nullptr;
}
bool StationWorkspace::activateReceiver(const QString& tabId)
{
    for (const int id : m_station.sessionIds()) {
        if (tabId != QStringLiteral("station:%1").arg(id)) { continue; }
        if (auto* panel = m_panels.value(id)) {
            if (m_receiverTabs) { m_receiverTabs->setCurrentWidget(panel); }
            else if (auto* scroll = findChild<QScrollArea*>()) { scroll->ensureWidgetVisible(panel); }
            panel->setFocus(Qt::OtherFocusReason);
            return true;
        }
    }
    return false;
}
QMenu* StationWorkspace::createRadioMenu(const QString& tabId, QWidget* parent)
{
    const bool primary = m_primary && !tabId.isEmpty() && tabId == m_primary->serial();
    QPointer<RadioModel> model = primary ? m_primary.data() : receiverModel(tabId);
    auto* menu = new QMenu(parent);
    menu->setObjectName(QStringLiteral("stationRadioMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    if (model) {
        const auto session = model->controlSession();
        const auto current = [this, model, session, primary, tabId] {
            return model && model->isConnected() && model->controlSessionCurrent(session)
                && (primary ? model == m_primary : model == receiverModel(tabId));
        };
        auto* add = menu->addAction(tr("Add slice"));
        add->setObjectName(QStringLiteral("stationMenuAddSlice"));
        add->setEnabled(current() && model->backendCapabilities().canCreateSlices
            && model->slices().size() < model->maxSlices()
            && !model->panadapters().isEmpty());
        add->setStatusTip(add->isEnabled() ? tr("Add a receive slice to this radio.")
            : tr("Connect this radio with a waterfall and a free receive slot."));
        connect(add, &QAction::triggered, menu, [this, model, current] {
            if (!current() || model->slices().size() >= model->maxSlices()) { return; }
            QString panId;
            for (auto* slice : model->slices()) {
                if (slice->isActive()) { panId = slice->panId(); break; }
            }
            if (panId.isEmpty() && !model->panadapters().isEmpty()) { panId = model->panadapters().first()->panId(); }
            if (panId.isEmpty() || !model->addSliceOnPan(panId)) {
                m_hint->setText(tr("This radio cannot add another slice. Its available receive capacity may have changed."));
            }
        });
        auto* waterfall = menu->addAction(tr("Add waterfall"));
        waterfall->setEnabled(current() && model->panadapters().size() < model->maxPanadapters());
        waterfall->setStatusTip(waterfall->isEnabled() ? tr("Add a waterfall to this radio.")
            : tr("No additional waterfall is available on this radio."));
        connect(waterfall, &QAction::triggered, menu, [model, current] {
            if (current()) { model->createPanadapter(); }
        });
        auto* listen = menu->addAction(tr("Listen to this radio"));
        listen->setEnabled(current());
        listen->setStatusTip(tr("Select PC audio from this radio only. PC Audio must also be enabled."));
        connect(listen, &QAction::triggered, menu, [this, current, primary, tabId] {
            if (!current()) { return; }
            if (primary) { selectMonitor(0); return; }
            for (const int id : m_station.sessionIds()) {
                if (tabId == QStringLiteral("station:%1").arg(id)) { selectMonitor(id + 1); return; }
            }
        });
        auto* setup = menu->addAction(tr("Radio setup…"));
        setup->setObjectName(QStringLiteral("stationMenuSetup"));
        setup->setEnabled(current());
        setup->setStatusTip(tr("Configure this radio connection. Other receivers keep their own settings."));
        connect(setup, &QAction::triggered, menu, [this, current, tabId] {
            if (current()) { emit setupRequested(tabId); }
        });
        if (!primary) {
            auto* reconnect = menu->addAction(tr("Reconnect…"));
            reconnect->setEnabled(!model->isConnected() && !model->isConnectAttemptInFlight());
            reconnect->setStatusTip(tr("Reconnect this receiver at its original endpoint."));
            connect(reconnect, &QAction::triggered, menu, [this, tabId] {
                for (const int id : m_station.sessionIds()) {
                    if (tabId == QStringLiteral("station:%1").arg(id)) { showConnect(id); return; }
                }
            });
            auto* remove = menu->addAction(tr("Remove receiver"));
            connect(remove, &QAction::triggered, menu, [this, tabId] {
                for (const int id : m_station.sessionIds()) {
                    if (tabId == QStringLiteral("station:%1").arg(id)) { m_station.removeSession(id); return; }
                }
            });
        }
        menu->addSeparator();
    }
    auto* addReceiver = menu->addAction(tr("Add independent receiver…"));
    addReceiver->setEnabled(m_panels.size() < 2);
    addReceiver->setStatusTip(tr("Connect up to two additional radios, including another of the same type."));
    connect(addReceiver, &QAction::triggered, menu, [this] { showConnect(); });
    return menu;
}

}
