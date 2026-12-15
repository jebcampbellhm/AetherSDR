#pragma once

#include <QtGlobal>

class QWidget;
class QString;
class QPushButton;
class QComboBox;

namespace AetherSDR {

inline bool tabletUiEnabled()
{
#ifdef Q_OS_IOS
    return true;
#else
    return qEnvironmentVariableIntValue("AETHER_TABLET_UI") == 1;
#endif
}

QWidget* makeTabletPanelHeader(const QString& title, QWidget* panel, QPushButton** closeAction = nullptr);
void styleTabletSurface(QWidget* surface);
void prepareTabletCombo(QComboBox* combo);
void prepareTabletControls(QWidget* surface);
void keepTabletWindowOnScreen(QWidget* window, bool fillParent = false);

} // namespace AetherSDR
