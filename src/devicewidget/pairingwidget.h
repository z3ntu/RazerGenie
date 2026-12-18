// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 TheSn0wst0rm <etavenier@gmail.com>

#ifndef PAIRINGWIDGET_H
#define PAIRINGWIDGET_H

#include <QString>
#include <QWidget>
#include <libopenrazer.h>

class QComboBox;
class QLabel;
class QTimer;
class QVBoxLayout;

class PairingWidget : public QWidget
{
    Q_OBJECT
public:
    PairingWidget(libopenrazer::Device *device);
    ~PairingWidget() override;

    static bool isAvailable(libopenrazer::Device *device);
    static QString parsePidInput(const QString &text, const QString &selectedData = QString(), const QString &selectedText = QString());

private:
    QString selectedPid();
    void refreshPairedDevices();
    void pairDevice();
    void unpairDevice();
    void unpairPid(const QString &pid);

    libopenrazer::Device *device = nullptr;
    QComboBox *deviceComboBox = nullptr;
    QLabel *statusLabel = nullptr;
    QLabel *pairedHintLabel = nullptr;
    QWidget *pairSection = nullptr;
    QWidget *pairedContainer = nullptr;
    QVBoxLayout *pairedListLayout = nullptr;
    QTimer *refreshTimer = nullptr;
};

#endif // PAIRINGWIDGET_H
