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

#include "remote/profile_browser.h"

#include "folders/folder_columns.h"
#include "folders/job_token.h"
#include "folders/local_folder_source.h"
#include "frame/command_icon.h"
#include "remote/credentials.h"
#include "remote/profile_page.h"
#include "remote/profiles_dialog.h"
#include "remote/remote_address.h"
#include "remote/trust.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QtConcurrent>

#include <algorithm>

// --- Version ------------------------------------------------------------
// profile_browser.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

using remote::ServiceType;

namespace {

constexpr int placeRole = Qt::UserRole; // the folder a place begins at
constexpr int quickRole = Qt::UserRole + 1; // the service of a Quick Connect
constexpr int folderRole = Qt::UserRole + 2; // whether an item is a folder

QString withoutEnd(QString path)
{
    while (path.size() > 1 && path.endsWith(QLatin1Char('/')) && !path.endsWith(QLatin1String("//"))) {
        path.chop(1);
    }
    return path;
}

} // namespace

ProfileBrowser::ProfileBrowser(Mode mode, const QString& start, QWidget* parent)
    : QDialog(parent)
    , m_mode(mode)
    , m_places(new QTreeWidget)
    , m_stack(new QStackedWidget)
{
    setWindowTitle(mode == Mode::Folder         ? tr("Browse Using Profile")
                       : mode == Mode::OpenFile ? tr("Open File Using Profile")
                                                : tr("Save File Using Profile As"));
    m_places->setObjectName(QStringLiteral("places"));
    m_places->setHeaderHidden(true);
    const auto addPlace = [this](const QIcon& icon, const QString& name, const QString& folder) {
        auto* item = new QTreeWidgetItem(m_places, {name});
        item->setIcon(0, icon);
        item->setData(0, placeRole, folder);
        return item;
    };
    addPlace(artIcon(QStringLiteral("folder-browse")), tr("Local File System"), QDir::homePath());
    auto* quick = addPlace(artIcon(QStringLiteral("remote-server")), tr("Quick Connect"), {});
    quick->setFlags(Qt::ItemIsEnabled);
    const auto addQuick = [quick](const QString& name, ServiceType type) {
        auto* item = new QTreeWidgetItem(quick, {name});
        item->setIcon(0, serviceIcon(type));
        item->setData(0, quickRole, int(type) + 1);
    };
    addQuick(tr("FTP Profile"), ServiceType::Ftp);
    addQuick(tr("Subversion Profile"), ServiceType::Subversion);
    quick->setExpanded(true);
    const std::shared_ptr<const remote::ProfileSet> set = remote::ProfileSet::current();
    for (const remote::Profile& profile : set->profiles) {
        addPlace(serviceIcon(profile.type), profile.name,
                 remote::absolutePath(remote::profileContainer(profile.name)));
    }
    m_stack->addWidget(browsePage());
    m_stack->addWidget(quickConnectPage());
    auto* splitter = new QSplitter;
    splitter->addWidget(m_places);
    splitter->addWidget(m_stack);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_accept = buttons->button(QDialogButtonBox::Ok);
    m_accept->setAutoDefault(false);
    connect(buttons, &QDialogButtonBox::accepted, this, &ProfileBrowser::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(splitter, 1);
    layout->addWidget(buttons);
    connect(m_places, &QTreeWidget::itemClicked, this, &ProfileBrowser::placeChosen);
    connect(m_places, &QTreeWidget::itemActivated, this, &ProfileBrowser::placeChosen);
    setScaledWindowSize(this, {820, 520});
    splitter->setSizes({scaledSize(220), scaledSize(600)});
    showState();
    if (remote::isRemotePath(start)) {
        openFolder(mode == Mode::Folder ? start : remote::parentOf(start));
    } else if (!set->profiles.isEmpty()) {
        m_places->setCurrentItem(m_places->topLevelItem(2));
    }
}

ProfileBrowser::~ProfileBrowser()
{
    if (m_listing) {
        m_listing->cancel();
    }
}

void ProfileBrowser::ask(Mode mode, const QString& start, QWidget* parent,
                         const std::function<void(const QString& path)>& chosen)
{
    auto* browser = new ProfileBrowser(mode, start, parent);
    browser->setAttribute(Qt::WA_DeleteOnClose);
    connect(browser, &QDialog::accepted, parent, [browser, chosen] { chosen(browser->path()); });
    browser->open();
}

QWidget* ProfileBrowser::browsePage()
{
    auto* page = new QWidget;
    m_location = new QLineEdit;
    m_location->setObjectName(QStringLiteral("location"));
    m_up = new QToolButton;
    m_up->setIcon(artIcon(QStringLiteral("folder-up")));
    m_up->setToolTip(tr("Up One Level"));
    m_up->setAutoRaise(true);
    auto* top = new QHBoxLayout;
    top->addWidget(m_location, 1);
    top->addWidget(m_up);
    m_items = new QTreeWidget;
    m_items->setObjectName(QStringLiteral("items"));
    m_items->setRootIsDecorated(false);
    m_items->setUniformRowHeights(true);
    m_items->setHeaderLabels({tr("Name"), tr("Size"), tr("Modified")});
    setScaledSection(m_items->header(), 0, 250);
    setScaledSection(m_items->header(), 1, 100);
    m_message = new QLabel;
    m_message->setObjectName(QStringLiteral("message"));
    m_message->setTextFormat(Qt::PlainText);
    m_message->setWordWrap(true);
    m_name = new QLineEdit;
    m_name->setObjectName(QStringLiteral("name"));
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(top);
    layout->addWidget(m_items, 1);
    layout->addWidget(m_message);
    if (m_mode == Mode::Folder) {
        m_name->setParent(page);
        m_name->hide();
    } else {
        auto* form = new QFormLayout;
        form->addRow(tr("&File name:"), m_name);
        layout->addLayout(form);
    }
    connect(m_location, &QLineEdit::returnPressed, this,
            [this] { openFolder(remote::absolutePath(m_location->text().trimmed(), QDir::homePath())); });
    connect(m_up, &QToolButton::clicked, this, [this] { openFolder(remote::parentOf(m_folder)); });
    connect(m_items, &QTreeWidget::itemActivated, this, &ProfileBrowser::itemActivated);
    connect(m_items, &QTreeWidget::currentItemChanged, this, &ProfileBrowser::itemSelected);
    connect(m_name, &QLineEdit::textChanged, this, &ProfileBrowser::showState);
    return page;
}

QWidget* ProfileBrowser::quickConnectPage()
{
    auto* page = new QWidget;
    m_quickTitle = new QLabel;
    m_protocol = new QComboBox;
    m_protocol->addItem(tr("FTP"), QStringLiteral("ftp"));
    m_protocol->addItem(tr("FTP with SSL (FTPS)"), QStringLiteral("ftps"));
    m_protocol->addItem(tr("SFTP (SSH)"), QStringLiteral("sftp"));
    m_host = new QLineEdit;
    m_host->setObjectName(QStringLiteral("quickHost"));
    m_port = new QSpinBox;
    m_port->setObjectName(QStringLiteral("quickPort"));
    m_port->setRange(0, 65535);
    m_port->setSpecialValueText(tr("Standard"));
    m_url = new QLineEdit;
    m_url->setObjectName(QStringLiteral("quickUrl"));
    m_url->setPlaceholderText(QStringLiteral("svn://"));
    m_user = new QLineEdit;
    m_user->setObjectName(QStringLiteral("quickUser"));
    m_password = newSecretEdit(QStringLiteral("quickPassword"));
    auto* connectButton = new QPushButton(tr("&Connect && Browse"));
    connectButton->setObjectName(QStringLiteral("connect"));
    auto* form = new QFormLayout(page);
    form->addRow(m_quickTitle);
    form->addRow(tr("&Protocol:"), m_protocol);
    form->addRow(tr("&Host:"), m_host);
    form->addRow(tr("P&ort:"), m_port);
    form->addRow(tr("&URL of repository:"), m_url);
    form->addRow(tr("User&name:"), m_user);
    form->addRow(tr("Pass&word:"), m_password);
    form->addRow(QString(), connectButton);
    connect(connectButton, &QPushButton::clicked, this, &ProfileBrowser::quickConnect);
    return page;
}

void ProfileBrowser::showQuickConnect(ServiceType type)
{
    m_quickType = type;
    const bool isFtp = type == ServiceType::Ftp;
    m_quickTitle->setText(isFtp ? tr("FTP Profile") : tr("Subversion Profile"));
    auto* form = static_cast<QFormLayout*>(m_stack->widget(1)->layout());
    for (QWidget* widget : std::initializer_list<QWidget*>{m_protocol, m_host, m_port}) {
        form->setRowVisible(widget, isFtp);
    }
    form->setRowVisible(m_url, !isFtp);
    m_stack->setCurrentIndex(1);
    showState();
}

void ProfileBrowser::placeChosen(QTreeWidgetItem* item)
{
    if (const int quick = item->data(0, quickRole).toInt(); quick > 0) {
        showQuickConnect(ServiceType(quick - 1));
        return;
    }
    const QString folder = item->data(0, placeRole).toString();
    if (!folder.isEmpty()) {
        openFolder(folder);
    }
}

void ProfileBrowser::quickConnect()
{
    remote::RemoteHost host;
    QString inside;
    if (m_quickType == ServiceType::Ftp) {
        host.scheme = m_protocol->currentData().toString();
        host.host = m_host->text().trimmed();
        host.port = m_port->value();
    } else {
        // The address of a web server is Subversion's here.
        QString url = m_url->text().trimmed();
        if (url.startsWith(QLatin1String("http"))) {
            url.prepend(QLatin1String("svn+"));
        }
        const std::optional<remote::RemotePath> path = remote::splitRemotePath(url);
        const std::optional<remote::RemoteHost> written
            = path ? remote::remoteHostOf(path->container) : std::nullopt;
        if (written) {
            host = *written;
            inside = path->inside;
        }
    }
    if (!m_user->text().trimmed().isEmpty()) {
        host.user = m_user->text().trimmed();
    }
    const QString container = remote::containerOf(host);
    if (host.host.isEmpty() || !remote::remoteHostOf(container)) {
        m_stack->setCurrentIndex(0);
        m_items->clear();
        m_message->setText(tr("The address of the server is not written right."));
        return;
    }
    if (!m_password->text().isEmpty()) {
        remote::credentials::remember(container, host.user, m_password->text());
        m_password->clear();
    }
    openFolder(remote::absolutePath(container + QLatin1Char('/') + inside));
}

// Reads a folder on a worker thread; a folder that was asked for before is no longer waited for.
void ProfileBrowser::openFolder(const QString& folder)
{
    if (m_listing) {
        m_listing->cancel();
    }
    remote::credentials::forgetRefusals();
    remote::trust::forgetRefusals();
    m_stack->setCurrentIndex(0);
    m_folder = withoutEnd(folder);
    m_location->setText(m_folder);
    m_items->clear();
    m_message->setText(tr("Reading the folder..."));
    showState();
    const auto token = std::make_shared<folders::JobToken>();
    m_listing = token;
    auto* watcher = new QFutureWatcher<folders::FolderListing>(this);
    connect(watcher, &QFutureWatcher<folders::FolderListing>::finished, this, [this, watcher, token, folder] {
        watcher->deleteLater();
        if (m_listing == token) {
            m_listing.reset();
            showListing(folder, watcher->result());
        }
    });
    watcher->setFuture(QtConcurrent::run([path = m_folder, token] {
        return folders::LocalFolderSource(path).list({}, true, *token);
    }));
}

void ProfileBrowser::showListing(const QString& folder, const folders::FolderListing& listing)
{
    Q_UNUSED(folder)
    m_message->setText(listing.error);
    std::vector<folders::FolderEntry> entries = listing.entries;
    std::ranges::sort(entries, [](const folders::FolderEntry& a, const folders::FolderEntry& b) {
        return a.isFolder() != b.isFolder() ? a.isFolder() : a.name.localeAwareCompare(b.name) < 0;
    });
    const QIcon folderIcon = artIcon(QStringLiteral("folder-browse"));
    const QIcon fileIcon = artIcon(QStringLiteral("formats-kind-text"));
    for (const folders::FolderEntry& entry : entries) {
        if (m_mode == Mode::Folder && !entry.isFolder()) {
            continue;
        }
        auto* item = new QTreeWidgetItem(m_items, {entry.name});
        item->setIcon(0, entry.isFolder() ? folderIcon : fileIcon);
        item->setData(0, folderRole, entry.isFolder());
        if (!entry.isFolder()) {
            item->setText(1, folderSizeText(entry.size));
            item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
        }
        if (entry.modified != 0) {
            item->setText(2, QLocale().toString(QDateTime::fromMSecsSinceEpoch(entry.modified), QLocale::ShortFormat));
        }
    }
    showState();
}

void ProfileBrowser::itemActivated(QTreeWidgetItem* item)
{
    if (item->data(0, folderRole).toBool()) {
        openFolder(remote::joined(m_folder, item->text(0)));
    } else if (m_accept->isEnabled()) {
        accept();
    }
}

void ProfileBrowser::itemSelected()
{
    const QTreeWidgetItem* item = m_items->currentItem();
    if (m_mode != Mode::Folder && item != nullptr && !item->data(0, folderRole).toBool()) {
        m_name->setText(item->text(0));
    }
    showState();
}

void ProfileBrowser::showState()
{
    if (m_accept == nullptr) {
        return;
    }
    const bool isBrowsing = m_stack->currentIndex() == 0 && !m_folder.isEmpty() && !m_listing;
    m_up->setEnabled(!m_folder.isEmpty() && remote::parentOf(m_folder) != m_folder);
    const QString name = m_name->text().trimmed();
    m_accept->setEnabled(isBrowsing
                         && (m_mode == Mode::Folder || (!name.isEmpty() && !name.contains(QLatin1Char('/')))));
}

void ProfileBrowser::accept()
{
    if (m_mode == Mode::Folder) {
        const QTreeWidgetItem* item = m_items->currentItem();
        m_path = item != nullptr ? remote::joined(m_folder, item->text(0)) : m_folder;
    } else {
        const QString name = m_name->text().trimmed();
        m_path = remote::joined(m_folder, name);
        const QList<QTreeWidgetItem*> same = m_items->findItems(name, Qt::MatchExactly | Qt::MatchCaseSensitive);
        if (!same.isEmpty() && same.first()->data(0, folderRole).toBool()) {
            openFolder(m_path);
            return;
        }
        if (m_mode == Mode::SaveFile && !same.isEmpty()) {
            askToReplace(name);
            return;
        }
    }
    finish();
}

void ProfileBrowser::askToReplace(const QString& name)
{
    auto* box = new QMessageBox(QMessageBox::Warning, windowTitle(),
                                tr("\"%1\" is there already. Replace it?").arg(name),
                                QMessageBox::Yes | QMessageBox::No, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    box->setDefaultButton(QMessageBox::No);
    connect(box, &QMessageBox::finished, this, [this](int answer) {
        if (answer == QMessageBox::Yes) {
            finish();
        }
    });
    box->open();
}

void ProfileBrowser::finish()
{
    m_path = remote::absolutePath(m_path);
    QDialog::accept();
}

} // namespace chrono_compare
