// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 TheSn0wst0rm <etavenier@gmail.com>

#include "pairingwidget.h"

#include "util.h"

#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPair>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpacerItem>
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

}

PairingWidget::PairingWidget(libopenrazer::Device *device)
    : QWidget()
{
    this->device = device;

    auto *verticalLayout = new QVBoxLayout(this);

    QFont headerFont("Arial", 15, QFont::Bold);

    QLabel *pairingHeader = new QLabel(tr("Wireless Pairing"), this);
    pairingHeader->setFont(headerFont);
    verticalLayout->addWidget(pairingHeader);

    QLabel *instructionsLabel = new QLabel(
            tr("Select a compatible wireless device or enter its 4-digit hex USB Product ID (for example, 0x00CD).\n\n"
               "Before clicking Pair Device, put your wireless device into 2.4 GHz pairing mode (on supported mice, hold Left Click, Right Click, and Middle Click for 3-5 seconds until the indicator LED flashes rapidly)."),
            this);
    instructionsLabel->setWordWrap(true);
    instructionsLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    verticalLayout->addWidget(instructionsLabel);

    auto *selectorHBox = new QHBoxLayout();
    QLabel *selectorLabel = new QLabel(tr("Target device (PID):"), this);

    deviceComboBox = new QComboBox(this);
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
    verticalLayout->addLayout(selectorHBox);

    auto *buttonHBox = new QHBoxLayout();
    auto *pairButton = new QPushButton(tr("Pair Device"), this);
    auto *unpairButton = new QPushButton(tr("Unpair Device"), this);

    connect(pairButton, &QPushButton::clicked, this, &PairingWidget::pairDevice);
    connect(unpairButton, &QPushButton::clicked, this, &PairingWidget::unpairDevice);

    buttonHBox->addWidget(pairButton);
    buttonHBox->addWidget(unpairButton);
    buttonHBox->addStretch();
    verticalLayout->addLayout(buttonHBox);

    statusLabel = new QLabel(this);
    statusLabel->setWordWrap(true);
    statusLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    statusLabel->setVisible(false);
    verticalLayout->addWidget(statusLabel);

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
    } catch (const libopenrazer::DBusException &e) {
        statusLabel->clear();
        statusLabel->setVisible(false);
        qWarning("Failed to initiate wireless pairing");
        util::showError(tr("Failed to initiate wireless pairing."));
    }
}

void PairingWidget::unpairDevice()
{
    const QString pid = selectedPid();
    if (pid.isEmpty()) {
        return;
    }

    try {
        device->setHyperPollingUnpair(pid);
        statusLabel->setText(tr("Unpair request sent for %1.").arg(pid));
        statusLabel->setVisible(true);
    } catch (const libopenrazer::DBusException &e) {
        statusLabel->clear();
        statusLabel->setVisible(false);
        qWarning("Failed to unpair wireless device");
        util::showError(tr("Failed to unpair wireless device."));
    }
}
