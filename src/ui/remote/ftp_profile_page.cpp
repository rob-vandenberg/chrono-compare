// SPDX-License-Identifier: AGPL-3.0-only
//
// Chrono Compare, a program that compares and merges files and folders.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
//
// This program is free software: you can redistribute it and/or modify it
// under the terms of the GNU Affero General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero
// General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.

#include "files/text_encoding.h"
#include "remote/profile_page.h"
#include "settings/path_edit.h"
#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>

// --- Version ------------------------------------------------------------
// ftp_profile_page.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

using remote::Profile;

namespace {

constexpr int localTimeZone = 100'000; // no offset is that large

class FtpProfilePage : public ProfilePage
{
    Q_OBJECT

public:
    FtpProfilePage(bool isDefault, QWidget* parent);

    void load(const Profile& profile) override;
    void store(Profile& profile) const override;
    QString password() const override { return m_password->text(); }
    QString proxyPassword() const override { return m_proxyPassword->text(); }

private:
    QWidget* loginTab();
    QWidget* serverTab();
    QWidget* connectionTab();
    QWidget* proxyTab();
    QWidget* listingTab();
    QWidget* transferTab();
    // A tab that can be that of the <default> profile.
    QWidget* sharedTab(QLayout* content, QCheckBox* usesDefault);
    void showState();

    bool m_isDefault;
    // Login
    QComboBox* m_protocol = new QComboBox;
    QLineEdit* m_host = new QLineEdit;
    QSpinBox* m_port = new QSpinBox;
    QLineEdit* m_user = new QLineEdit;
    QLineEdit* m_password = newSecretEdit(QStringLiteral("password"));
    QCheckBox* m_save = newSaveBox();
    QPlainTextEdit* m_description = new QPlainTextEdit;
    // Server
    QCheckBox* m_defaultServer = nullptr;
    QComboBox* m_encoding = new QComboBox;
    QComboBox* m_timeZone = new QComboBox;
    QPlainTextEdit* m_commands = new QPlainTextEdit;
    // Connection
    QCheckBox* m_defaultConnection = nullptr;
    QSpinBox* m_connections = new QSpinBox;
    QSpinBox* m_timeout = new QSpinBox;
    QCheckBox* m_passive = new QCheckBox(tr("&Passive transfers (PASV)"));
    QCheckBox* m_limitPorts = new QCheckBox(tr("&Limit ports used for active transfers (PORT)"));
    QSpinBox* m_firstPort = new QSpinBox;
    QSpinBox* m_lastPort = new QSpinBox;
    QCheckBox* m_clearControl = new QCheckBox(tr("&Clear control channel (SSL only)"));
    QCheckBox* m_clearData = new QCheckBox(tr("Clear &data channel (SSL only)"));
    QComboBox* m_oldestTls = new QComboBox;
    QComboBox* m_newestTls = new QComboBox;
    // Proxy
    QCheckBox* m_defaultProxy = nullptr;
    QCheckBox* m_usesProxy = new QCheckBox(tr("&Use proxy"));
    QComboBox* m_proxyType = new QComboBox;
    QLineEdit* m_proxyHost = new QLineEdit;
    QSpinBox* m_proxyPort = new QSpinBox;
    QLineEdit* m_proxyUser = new QLineEdit;
    QLineEdit* m_proxyPassword = newSecretEdit(QStringLiteral("proxyPassword"));
    // Listing
    QCheckBox* m_defaultListing = nullptr;
    QRadioButton* m_fast = new QRadioButton(tr("&Fast"));
    QRadioButton* m_simple = new QRadioButton(tr("&Simple"));
    QCheckBox* m_mlsd = new QCheckBox(tr("Use &MLSD command"));
    QCheckBox* m_hidden = new QCheckBox(tr("Show &hidden [-a]"));
    QCheckBox* m_long = new QCheckBox(tr("Force &long format [-l]"));
    QCheckBox* m_complete = new QCheckBox(tr("&Complete timestamps [-T]"));
    QCheckBox* m_resolve = new QCheckBox(tr("&Resolve links [-L]"));
    QCheckBox* m_fetch = new QCheckBox(tr("Fetch &incomplete timestamps"));
    // Transfer
    QCheckBox* m_defaultTransfer = nullptr;
    QComboBox* m_transfer = new QComboBox;
    QCheckBox* m_times = new QCheckBox(tr("Copy &timestamps on upload"));
    QCheckBox* m_permissions = new QCheckBox(tr("Copy Unix &permissions on upload"));
    QSpinBox* m_download = new QSpinBox;
    QSpinBox* m_upload = new QSpinBox;
};

FtpProfilePage::FtpProfilePage(bool isDefault, QWidget* parent)
    : ProfilePage(parent)
    , m_isDefault(isDefault)
{
    auto* tabs = new QTabWidget;
    tabs->setObjectName(QStringLiteral("ftpTabs"));
    // The <default> profile is no place itself.
    QWidget* login = loginTab();
    if (isDefault) {
        login->setParent(this);
        login->hide();
    } else {
        tabs->addTab(login, tr("Login"));
    }
    tabs->addTab(serverTab(), tr("Server"));
    tabs->addTab(connectionTab(), tr("Connection"));
    tabs->addTab(proxyTab(), tr("Proxy"));
    tabs->addTab(listingTab(), tr("Listing"));
    tabs->addTab(transferTab(), tr("Transfer"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(tabs);
}

QWidget* FtpProfilePage::sharedTab(QLayout* content, QCheckBox* usesDefault)
{
    auto* tab = new QWidget;
    auto* layout = new QVBoxLayout(tab);
    auto* inside = new QWidget;
    content->setContentsMargins(0, 0, 0, 0);
    inside->setLayout(content);
    if (m_isDefault) {
        usesDefault->hide();
        usesDefault->setParent(tab);
    } else {
        layout->addWidget(usesDefault);
        connect(usesDefault, &QCheckBox::toggled, inside, &QWidget::setDisabled);
    }
    layout->addWidget(inside);
    layout->addStretch();
    return tab;
}

QWidget* FtpProfilePage::loginTab()
{
    auto* tab = new QWidget;
    m_protocol->setObjectName(QStringLiteral("protocol"));
    m_protocol->addItems({tr("FTP"), tr("FTP with SSL, explicit (FTPS)"), tr("FTP with SSL, implicit (FTPS)"),
                          tr("SFTP (SSH)")});
    m_host->setObjectName(QStringLiteral("host"));
    m_user->setObjectName(QStringLiteral("user"));
    m_port->setRange(0, 65535);
    m_port->setSpecialValueText(tr("Standard"));
    m_description->setTabChangesFocus(true);
    auto* form = new QFormLayout(tab);
    form->addRow(tr("&Protocol:"), m_protocol);
    form->addRow(tr("P&ort:"), m_port);
    form->addRow(tr("&Host:"), m_host);
    form->addRow(tr("&Username:"), m_user);
    form->addRow(tr("Pass&word:"), m_password);
    form->addRow(QString(), m_save);
    form->addRow(tr("&Description:"), m_description);
    return tab;
}

QWidget* FtpProfilePage::serverTab()
{
    m_defaultServer = new QCheckBox(tr("Use the settings of the <default> profile"));
    m_encoding->setEditable(true);
    m_encoding->addItem(tr("Automatic (UTF-8)"));
    m_encoding->addItems(usualEncodings());
    m_timeZone->addItem(tr("UTC"), 0);
    m_timeZone->addItem(tr("As on this computer"), localTimeZone);
    for (int minutes = -12 * 60; minutes <= 14 * 60; minutes += 30) {
        if (minutes != 0) {
            m_timeZone->addItem(QStringLiteral("UTC%1%2:%3")
                                    .arg(minutes < 0 ? QLatin1Char('-') : QLatin1Char('+'))
                                    .arg(qAbs(minutes) / 60, 2, 10, QLatin1Char('0'))
                                    .arg(qAbs(minutes) % 60, 2, 10, QLatin1Char('0')),
                                minutes);
        }
    }
    m_commands->setTabChangesFocus(true);
    setScaledMinimumHeight(m_commands, 70);
    auto* note = new QLabel(tr("One command on each line. Not supported by SFTP (SSH) connections."));
    note->setWordWrap(true);
    auto* form = new QFormLayout;
    form->addRow(tr("&Encoding of names:"), m_encoding);
    form->addRow(tr("&Time zone of the server:"), m_timeZone);
    form->addRow(tr("Custom login &commands:"), m_commands);
    form->addRow(QString(), note);
    return sharedTab(form, m_defaultServer);
}

QWidget* FtpProfilePage::connectionTab()
{
    m_defaultConnection = new QCheckBox(tr("Use the settings of the <default> profile"));
    m_connections->setRange(1, 10);
    m_timeout->setRange(5, 3600);
    for (QSpinBox* port : {m_firstPort, m_lastPort}) {
        port->setRange(1, 65535);
    }
    for (QComboBox* version : {m_oldestTls, m_newestTls}) {
        version->addItems({version == m_oldestTls ? tr("Automatic (1.2)") : tr("Automatic (newest)"), tr("TLS 1.0"),
                           tr("TLS 1.1"), tr("TLS 1.2"), tr("TLS 1.3")});
    }
    auto* ports = new QHBoxLayout;
    ports->addWidget(m_firstPort);
    ports->addWidget(new QLabel(tr("to")));
    ports->addWidget(m_lastPort);
    ports->addStretch();
    auto* versions = new QHBoxLayout;
    versions->addWidget(m_oldestTls);
    versions->addWidget(new QLabel(tr("to")));
    versions->addWidget(m_newestTls);
    versions->addStretch();
    auto* form = new QFormLayout;
    form->addRow(tr("&Simultaneous connections:"), m_connections);
    form->addRow(tr("&Read timeout (seconds):"), m_timeout);
    form->addRow(m_passive);
    form->addRow(m_limitPorts);
    form->addRow(tr("Ports:"), ports);
    form->addRow(m_clearControl);
    form->addRow(m_clearData);
    form->addRow(tr("Limit TLS/SSL versions:"), versions);
    connect(m_passive, &QCheckBox::toggled, this, &FtpProfilePage::showState);
    connect(m_limitPorts, &QCheckBox::toggled, this, &FtpProfilePage::showState);
    return sharedTab(form, m_defaultConnection);
}

QWidget* FtpProfilePage::proxyTab()
{
    m_defaultProxy = new QCheckBox(tr("Use the settings of the <default> profile"));
    m_proxyType->addItems({tr("HTTP CONNECT"), tr("SOCKS4"), tr("SOCKS5"), tr("FTP: user@host")});
    m_proxyPort->setRange(0, 65535);
    m_proxyPort->setSpecialValueText(tr("Standard"));
    auto* form = new QFormLayout;
    form->addRow(m_usesProxy);
    form->addRow(tr("Proxy &type:"), m_proxyType);
    form->addRow(tr("&Host:"), m_proxyHost);
    form->addRow(tr("P&ort:"), m_proxyPort);
    form->addRow(tr("User&name:"), m_proxyUser);
    form->addRow(tr("Pass&word:"), m_proxyPassword);
    connect(m_usesProxy, &QCheckBox::toggled, this, &FtpProfilePage::showState);
    return sharedTab(form, m_defaultProxy);
}

QWidget* FtpProfilePage::listingTab()
{
    m_defaultListing = new QCheckBox(tr("Use the settings of the <default> profile"));
    auto* links = new QGroupBox(tr("Link resolution"));
    auto* linksLayout = new QHBoxLayout(links);
    m_fast->setToolTip(tr("A link with an ending is a file, every other one a folder."));
    m_simple->setToolTip(tr("Each link is tried as a folder."));
    linksLayout->addWidget(m_fast);
    linksLayout->addWidget(m_simple);
    linksLayout->addStretch();
    auto* options = new QGroupBox(tr("LIST options"));
    auto* optionsLayout = new QVBoxLayout(options);
    for (QCheckBox* box : {m_mlsd, m_hidden, m_long, m_complete, m_resolve}) {
        optionsLayout->addWidget(box);
    }
    auto* layout = new QVBoxLayout;
    layout->addWidget(links);
    layout->addWidget(options);
    layout->addWidget(m_fetch);
    return sharedTab(layout, m_defaultListing);
}

QWidget* FtpProfilePage::transferTab()
{
    m_defaultTransfer = new QCheckBox(tr("Use the settings of the <default> profile"));
    m_transfer->addItems({tr("Auto"), tr("ASCII"), tr("Binary")});
    for (QSpinBox* limit : {m_download, m_upload}) {
        limit->setRange(0, 10'000'000);
        limit->setSpecialValueText(tr("None"));
    }
    auto* form = new QFormLayout;
    form->addRow(tr("Transfer &type:"), m_transfer);
    form->addRow(m_times);
    form->addRow(m_permissions);
    form->addRow(tr("Limit &download (Kbps):"), m_download);
    form->addRow(tr("Limit &upload (Kbps):"), m_upload);
    return sharedTab(form, m_defaultTransfer);
}

void FtpProfilePage::showState()
{
    m_limitPorts->setEnabled(!m_passive->isChecked());
    for (QSpinBox* port : {m_firstPort, m_lastPort}) {
        port->setEnabled(!m_passive->isChecked() && m_limitPorts->isChecked());
    }
    for (QWidget* widget : std::initializer_list<QWidget*>{m_proxyType, m_proxyHost, m_proxyPort, m_proxyUser,
                                                           m_proxyPassword}) {
        widget->setEnabled(m_usesProxy->isChecked());
    }
}

void FtpProfilePage::load(const Profile& profile)
{
    m_protocol->setCurrentIndex(int(profile.protocol));
    m_host->setText(profile.host);
    m_port->setValue(profile.port);
    m_user->setText(profile.user);
    m_password->clear();
    m_save->setChecked(profile.savePassword);
    m_description->setPlainText(profile.description);
    m_defaultServer->setChecked(profile.defaultServer);
    if (profile.encoding.isEmpty()) {
        m_encoding->setCurrentIndex(0);
    } else {
        m_encoding->setEditText(profile.encoding);
    }
    const int zone = profile.usesLocalTimeZone ? localTimeZone : profile.timeOffset;
    m_timeZone->setCurrentIndex(qMax(0, m_timeZone->findData(zone)));
    m_commands->setPlainText(profile.loginCommands.join(QLatin1Char('\n')));
    m_defaultConnection->setChecked(profile.defaultConnection);
    m_connections->setValue(profile.connections);
    m_timeout->setValue(profile.readTimeout);
    m_passive->setChecked(profile.passive);
    m_limitPorts->setChecked(profile.limitsPorts);
    m_firstPort->setValue(profile.firstPort);
    m_lastPort->setValue(profile.lastPort);
    m_clearControl->setChecked(profile.clearControl);
    m_clearData->setChecked(profile.clearData);
    m_oldestTls->setCurrentIndex(int(profile.oldestTls));
    m_newestTls->setCurrentIndex(int(profile.newestTls));
    m_defaultProxy->setChecked(profile.defaultProxy);
    m_usesProxy->setChecked(profile.usesProxy);
    m_proxyType->setCurrentIndex(int(profile.proxyType));
    m_proxyHost->setText(profile.proxyHost);
    m_proxyPort->setValue(profile.proxyPort);
    m_proxyUser->setText(profile.proxyUser);
    m_proxyPassword->clear();
    m_defaultListing->setChecked(profile.defaultListing);
    m_fast->setChecked(profile.links == remote::LinkResolution::Fast);
    m_simple->setChecked(profile.links == remote::LinkResolution::Simple);
    m_mlsd->setChecked(profile.usesMlsd);
    m_hidden->setChecked(profile.showsHidden);
    m_long->setChecked(profile.longFormat);
    m_complete->setChecked(profile.completeTimes);
    m_resolve->setChecked(profile.resolvesLinks);
    m_fetch->setChecked(profile.fetchesTimes);
    m_defaultTransfer->setChecked(profile.defaultTransfer);
    m_transfer->setCurrentIndex(int(profile.transfer));
    m_times->setChecked(profile.copiesTimes);
    m_permissions->setChecked(profile.copiesPermissions);
    m_download->setValue(profile.downloadLimit);
    m_upload->setValue(profile.uploadLimit);
    showState();
}

void FtpProfilePage::store(Profile& profile) const
{
    profile.protocol = remote::FtpProtocol(m_protocol->currentIndex());
    profile.host = m_host->text().trimmed();
    profile.port = m_port->value();
    profile.user = m_user->text().trimmed();
    profile.savePassword = m_save->isChecked();
    profile.description = m_description->toPlainText();
    profile.defaultServer = m_defaultServer->isChecked();
    const QString encoding = m_encoding->currentText().trimmed();
    profile.encoding = m_encoding->currentIndex() == 0 && encoding == m_encoding->itemText(0) ? QString() : encoding;
    const int zone = m_timeZone->currentData().toInt();
    profile.usesLocalTimeZone = zone == localTimeZone;
    profile.timeOffset = profile.usesLocalTimeZone ? 0 : zone;
    profile.loginCommands = m_commands->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    profile.defaultConnection = m_defaultConnection->isChecked();
    profile.connections = m_connections->value();
    profile.readTimeout = m_timeout->value();
    profile.passive = m_passive->isChecked();
    profile.limitsPorts = m_limitPorts->isChecked();
    // In either order, the range is the same.
    profile.firstPort = std::min(m_firstPort->value(), m_lastPort->value());
    profile.lastPort = std::max(m_firstPort->value(), m_lastPort->value());
    profile.clearControl = m_clearControl->isChecked();
    profile.clearData = m_clearData->isChecked();
    profile.oldestTls = remote::TlsVersion(m_oldestTls->currentIndex());
    profile.newestTls = remote::TlsVersion(m_newestTls->currentIndex());
    profile.defaultProxy = m_defaultProxy->isChecked();
    profile.usesProxy = m_usesProxy->isChecked();
    profile.proxyType = remote::ProxyType(m_proxyType->currentIndex());
    profile.proxyHost = m_proxyHost->text().trimmed();
    profile.proxyPort = m_proxyPort->value();
    profile.proxyUser = m_proxyUser->text().trimmed();
    profile.defaultListing = m_defaultListing->isChecked();
    profile.links = m_simple->isChecked() ? remote::LinkResolution::Simple : remote::LinkResolution::Fast;
    profile.usesMlsd = m_mlsd->isChecked();
    profile.showsHidden = m_hidden->isChecked();
    profile.longFormat = m_long->isChecked();
    profile.completeTimes = m_complete->isChecked();
    profile.resolvesLinks = m_resolve->isChecked();
    profile.fetchesTimes = m_fetch->isChecked();
    profile.defaultTransfer = m_defaultTransfer->isChecked();
    profile.transfer = remote::TransferType(m_transfer->currentIndex());
    profile.copiesTimes = m_times->isChecked();
    profile.copiesPermissions = m_permissions->isChecked();
    profile.downloadLimit = m_download->value();
    profile.uploadLimit = m_upload->value();
}

} // namespace

ProfilePage* createFtpProfilePage(bool isDefault, QWidget* parent)
{
    return new FtpProfilePage(isDefault, parent);
}

} // namespace chrono_compare

#include "ftp_profile_page.moc"
