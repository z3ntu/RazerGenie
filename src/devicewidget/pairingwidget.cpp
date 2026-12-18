// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 TheSn0wst0rm <etavenier@gmail.com>

#include "pairingwidget.h"

#include "util.h"

#include <QComboBox>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QPair>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpacerItem>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>
#include <QVector>

namespace {

// Known wireless mouse PIDs compatible with Razer HyperPolling Wireless Dongle,
// Mouse Dock Pro, and Mouse Dock V2 Pro. Users may also enter any custom 16-bit hex PID.
const QVector<QPair<QString, QString>> &compatibleWirelessDevices()
{
    static const QVector<QPair<QString, QString>> devices = {
        { QStringLiteral("Razer Basilisk V3 Pro"), QStringLiteral("0x00AB") },
        { QStringLiteral("Razer Basilisk V3 Pro 35K"), QStringLiteral("0x00CD") },
        { QStringLiteral("Razer Basilisk V3 Pro 35K Phantom Green Edition"), QStringLiteral("0x00D7") },
        { QStringLiteral("Razer Cobra HyperSpeed"), QStringLiteral("0x00DB") },
        { QStringLiteral("Razer Cobra Pro"), QStringLiteral("0x00B0") },
        { QStringLiteral("Razer DeathAdder V3 HyperSpeed"), QStringLiteral("0x00C5") },
        { QStringLiteral("Razer DeathAdder V3 Pro"), QStringLiteral("0x00B7") },
        { QStringLiteral("Razer DeathAdder V3 Pro (Alt)"), QStringLiteral("0x00C3") },
        { QStringLiteral("Razer DeathAdder V4 Pro"), QStringLiteral("0x00BF") },
        { QStringLiteral("Razer Naga V2 Pro"), QStringLiteral("0x00A8") },
        { QStringLiteral("Razer Pro Click V2"), QStringLiteral("0x00D1") },
        { QStringLiteral("Razer Pro Click V2 Vertical Edition"), QStringLiteral("0x00C8") },
        { QStringLiteral("Razer Viper Mini Signature Edition"), QStringLiteral("0x009F") },
        { QStringLiteral("Razer Viper V2 Pro"), QStringLiteral("0x00A6") },
        { QStringLiteral("Razer Viper V3 Pro"), QStringLiteral("0x00C1") },
        { QStringLiteral("Razer Viper V3 Pro SE"), QStringLiteral("0x00DF") },
        { QStringLiteral("Razer Viper V4 Pro"), QStringLiteral("0x00E6") },
    };
    return devices;
}

QString formatDeviceLabel(const QString &pid)
{
    for (const auto &entry : compatibleWirelessDevices()) {
        if (entry.second.compare(pid, Qt::CaseInsensitive) == 0) {
            return QStringLiteral("%1 (%2)").arg(entry.first, entry.second);
        }
    }
    return pid;
}

}

PairingWidget::PairingWidget(libopenrazer::Device *device)
    : QWidget()
{
    this->device = device;

    const bool canListPaired = device->hasFeature("hyperpolling_paired_devices");
    auto *verticalLayout = new QVBoxLayout(this);

    QFont headerFont("Arial", 15, QFont::Bold);

    QLabel *pairingHeader = new QLabel(tr("Wireless Pairing"), this);
    pairingHeader->setFont(headerFont);
    verticalLayout->addWidget(pairingHeader);

    if (canListPaired) {
        QFont subHeaderFont("Arial", 11, QFont::Bold);
        auto *pairedHeaderHBox = new QHBoxLayout();
        QLabel *pairedHeader = new QLabel(tr("Currently Paired Devices"), this);
        pairedHeader->setFont(subHeaderFont);

        auto *refreshButton = new QPushButton(tr("Refresh"), this);
        refreshButton->setIcon(QIcon::fromTheme(QStringLiteral("view-refresh-symbolic")));
        refreshButton->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        connect(refreshButton, &QPushButton::clicked, this, &PairingWidget::refreshPairedDevices);

        pairedHeaderHBox->addWidget(pairedHeader);
        pairedHeaderHBox->addStretch();
        pairedHeaderHBox->addWidget(refreshButton);
        verticalLayout->addLayout(pairedHeaderHBox);

        pairedContainer = new QWidget(this);
        pairedListLayout = new QVBoxLayout(pairedContainer);
        pairedListLayout->setContentsMargins(0, 0, 0, 0);
        verticalLayout->addWidget(pairedContainer);

        pairedHintLabel = new QLabel(tr("Unpair the current device before pairing a different wireless peripheral."), this);
        pairedHintLabel->setWordWrap(true);
        pairedHintLabel->setEnabled(false);
        pairedHintLabel->setVisible(false);
        verticalLayout->addWidget(pairedHintLabel);

        refreshTimer = new QTimer(this);
        refreshTimer->setSingleShot(true);
        connect(refreshTimer, &QTimer::timeout, this, &PairingWidget::refreshPairedDevices);
    }

    pairSection = new QWidget(this);
    auto *pairSectionLayout = new QVBoxLayout(pairSection);
    pairSectionLayout->setContentsMargins(0, 0, 0, 0);

    if (canListPaired) {
        auto *separator = new QFrame(pairSection);
        separator->setFrameShape(QFrame::HLine);
        separator->setFrameShadow(QFrame::Sunken);
        pairSectionLayout->addWidget(separator);
    }

    QLabel *instructionsLabel = new QLabel(
            tr("Select a compatible wireless device or enter its 4-digit hex USB Product ID (for example, 0x00CD).\n\n"
               "Before clicking Pair Device, put your wireless device into 2.4 GHz pairing mode (on supported mice, hold Left Click, Right Click, and Middle Click for 3-5 seconds until the indicator LED flashes rapidly)."),
            pairSection);
    instructionsLabel->setWordWrap(true);
    instructionsLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    pairSectionLayout->addWidget(instructionsLabel);

    auto *selectorHBox = new QHBoxLayout();
    QLabel *selectorLabel = new QLabel(tr("Target device (PID):"), pairSection);

    deviceComboBox = new QComboBox(pairSection);
    deviceComboBox->setEditable(true);
    deviceComboBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    for (const auto &entry : compatibleWirelessDevices()) {
        deviceComboBox->addItem(QStringLiteral("%1 (%2)").arg(entry.first, entry.second), entry.second);
    }
    if (deviceComboBox->lineEdit() != nullptr) {
        deviceComboBox->lineEdit()->setPlaceholderText(QStringLiteral("0x00CD"));
    }

    selectorHBox->addWidget(selectorLabel);
    selectorHBox->addWidget(deviceComboBox);
    pairSectionLayout->addLayout(selectorHBox);

    auto *buttonHBox = new QHBoxLayout();
    auto *pairButton = new QPushButton(tr("Pair Device"), pairSection);
    connect(pairButton, &QPushButton::clicked, this, &PairingWidget::pairDevice);
    buttonHBox->addWidget(pairButton);

    // Only show the standalone Unpair button as a fallback for older daemons
    // that do not expose getHyperPollingPairedDevices().
    if (!canListPaired) {
        auto *unpairButton = new QPushButton(tr("Unpair Device"), pairSection);
        connect(unpairButton, &QPushButton::clicked, this, &PairingWidget::unpairDevice);
        buttonHBox->addWidget(unpairButton);
    }

    buttonHBox->addStretch();
    pairSectionLayout->addLayout(buttonHBox);
    verticalLayout->addWidget(pairSection);

    statusLabel = new QLabel(this);
    statusLabel->setWordWrap(true);
    statusLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    statusLabel->setVisible(false);
    verticalLayout->addWidget(statusLabel);

    if (canListPaired) {
        refreshPairedDevices();
    }

    /* Spacer to bottom */
    auto *spacer = new QSpacerItem(20, 40, QSizePolicy::Minimum, QSizePolicy::Expanding);
    verticalLayout->addItem(spacer);
}

PairingWidget::~PairingWidget() = default;

bool PairingWidget::isAvailable(libopenrazer::Device *device)
{
    return device->hasFeature("hyperpolling_pair");
}

QString PairingWidget::parsePidInput(const QString &text, const QString &selectedData, const QString &selectedText)
{
    QString candidate;
    const QString trimmed = text.trimmed();

    if (!selectedData.isEmpty() && !selectedText.isEmpty() && trimmed == selectedText.trimmed()) {
        candidate = selectedData.trimmed();
    } else {
        static const QRegularExpression parenPidRe(QStringLiteral("\\((0[xX][0-9a-fA-F]{1,4})\\)\\s*$"));
        const QRegularExpressionMatch match = parenPidRe.match(trimmed);
        if (match.hasMatch()) {
            candidate = match.captured(1);
        } else {
            candidate = trimmed;
        }
    }

    if (candidate.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive)) {
        candidate = candidate.mid(2);
    }

    static const QRegularExpression hexRe(QStringLiteral("^[0-9a-fA-F]{1,4}$"));
    if (!hexRe.match(candidate).hasMatch()) {
        return QString();
    }

    bool ok = false;
    const uint value = candidate.toUInt(&ok, 16);
    if (!ok || value == 0 || value >= 0xFFFF) {
        return QString();
    }

    return QStringLiteral("0x%1").arg(QString::number(value, 16).rightJustified(4, QLatin1Char('0')).toUpper());
}

void PairingWidget::refreshPairedDevices()
{
    if (pairedListLayout == nullptr) {
        return;
    }

    while (QLayoutItem *item = pairedListLayout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->hide();
            w->setParent(nullptr);
            w->deleteLater();
        }
        delete item;
    }

    QStringList pairedPids;
    try {
        pairedPids = device->getHyperPollingPairedDevices();
    } catch (const libopenrazer::DBusException &e) {
        qWarning("Failed to get paired wireless devices");
        auto *errLabel = new QLabel(tr("Failed to query paired devices."), pairedContainer);
        errLabel->setEnabled(false);
        pairedListLayout->addWidget(errLabel);
        if (pairSection != nullptr) {
            pairSection->setVisible(true);
        }
        if (pairedHintLabel != nullptr) {
            pairedHintLabel->setVisible(false);
        }
        return;
    }

    const bool hasPaired = !pairedPids.isEmpty();
    if (pairSection != nullptr) {
        pairSection->setVisible(!hasPaired);
    }
    if (pairedHintLabel != nullptr) {
        pairedHintLabel->setVisible(hasPaired);
    }
    if (hasPaired && statusLabel != nullptr) {
        statusLabel->clear();
        statusLabel->setVisible(false);
    }

    if (!hasPaired) {
        auto *emptyLabel = new QLabel(tr("No wireless devices currently paired."), pairedContainer);
        emptyLabel->setEnabled(false);
        pairedListLayout->addWidget(emptyLabel);
        return;
    }

    for (const QString &rawPid : pairedPids) {
        const QString normalized = parsePidInput(rawPid);
        const QString pid = normalized.isEmpty() ? rawPid.trimmed() : normalized;

        auto *rowWidget = new QWidget(pairedContainer);
        auto *rowLayout = new QHBoxLayout(rowWidget);
        rowLayout->setContentsMargins(0, 2, 0, 2);

        auto *nameLabel = new QLabel(formatDeviceLabel(pid), rowWidget);
        auto *unpairBtn = new QPushButton(tr("Unpair"), rowWidget);
        unpairBtn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        connect(unpairBtn, &QPushButton::clicked, this, [this, pid]() {
            unpairPid(pid);
        });

        rowLayout->addWidget(nameLabel);
        rowLayout->addStretch();
        rowLayout->addWidget(unpairBtn);
        pairedListLayout->addWidget(rowWidget);
    }
}

QString PairingWidget::selectedPid()
{
    const int idx = deviceComboBox->currentIndex();
    const QString selectedData = idx >= 0 ? deviceComboBox->itemData(idx).toString() : QString();
    const QString selectedText = idx >= 0 ? deviceComboBox->itemText(idx) : QString();
    const QString pid = parsePidInput(deviceComboBox->currentText(), selectedData, selectedText);

    if (pid.isEmpty()) {
        util::showError(tr("Please select a device or enter a valid 4-digit hexadecimal USB Product ID (for example, 0x00CD)."));
    }

    return pid;
}

void PairingWidget::pairDevice()
{
    const QString pid = selectedPid();
    if (pid.isEmpty()) {
        return;
    }

    try {
        device->setHyperPollingPair(pid);
        statusLabel->setText(tr("Pairing initiated for %1. Keep your wireless device in pairing mode until it connects.").arg(pid));
        statusLabel->setVisible(true);
        if (refreshTimer != nullptr) {
            refreshTimer->start(5000);
        }
    } catch (const libopenrazer::DBusException &e) {
        if (refreshTimer != nullptr) {
            refreshTimer->stop();
        }
        statusLabel->clear();
        statusLabel->setVisible(false);
        qWarning("Failed to initiate wireless pairing");
        util::showError(tr("Failed to initiate wireless pairing."));
    }
}

void PairingWidget::unpairPid(const QString &pid)
{
    if (refreshTimer != nullptr) {
        refreshTimer->stop();
    }

    try {
        device->setHyperPollingUnpair(pid);
        if (device->hasFeature("hyperpolling_paired_devices")) {
            statusLabel->clear();
            statusLabel->setVisible(false);
            refreshPairedDevices();
        } else {
            statusLabel->setText(tr("Unpair request sent for %1.").arg(pid));
            statusLabel->setVisible(true);
        }
    } catch (const libopenrazer::DBusException &e) {
        statusLabel->clear();
        statusLabel->setVisible(false);
        qWarning("Failed to unpair wireless device");
        util::showError(tr("Failed to unpair wireless device."));
    }
}

void PairingWidget::unpairDevice()
{
    const QString pid = selectedPid();
    if (pid.isEmpty()) {
        return;
    }
    unpairPid(pid);
}
