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

#include "remote/profiles_dialog.h"

#include "formats/format_buttons.h"
#include "frame/command_icon.h"
#include "remote/cloud_service.h"
#include "remote/global_profile_page.h"
#include "remote/profile_page.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QAction>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// profiles_dialog.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

using remote::Profile;
using remote::ServiceType;

QIcon serviceIcon(ServiceType type)
{
    switch (type) {
    case ServiceType::AmazonS3:
    case ServiceType::Dropbox:
    case ServiceType::OneDrive:
        return artIcon(QStringLiteral("remote-cloud"));
    case ServiceType::Subversion:
        return artIcon(QStringLiteral("remote-versions"));
    case ServiceType::Ftp:
    case ServiceType::WebDav:
        break;
    }
    return artIcon(QStringLiteral("remote-server"));
}

QString serviceName(ServiceType type)
{
    switch (type) {
    case ServiceType::AmazonS3:
        return ProfilesDialog::tr("Amazon S3");
    case ServiceType::Dropbox:
        return ProfilesDialog::tr("Dropbox");
    case ServiceType::OneDrive:
        return ProfilesDialog::tr("OneDrive");
    case ServiceType::Subversion:
        return ProfilesDialog::tr("Subversion");
    case ServiceType::WebDav:
        return ProfilesDialog::tr("WebDAV");
    case ServiceType::Ftp:
        break;
    }
    return ProfilesDialog::tr("FTP");
}

ProfilesDialog::ProfilesDialog(const remote::ProfileSet& profiles, QWidget* parent)
    : QDialog(parent)
    , m_set(profiles)
    , m_list(new QListWidget)
    , m_stack(new QStackedWidget)
{
    setWindowTitle(tr("Profiles"));
    m_list->setObjectName(QStringLiteral("profileList"));
    m_list->setContextMenuPolicy(Qt::ActionsContextMenu);
    setScaledMinimumWidth(m_list, 150);
    auto* left = new QWidget;
    auto* leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->addWidget(m_list, 1);
    auto* add = newFormatButton("add", tr("New profile"));
    add->setObjectName(QStringLiteral("addProfile"));
    add->setPopupMode(QToolButton::InstantPopup);
    auto* kinds = new QMenu(add);
    for (int number = 0; number < remote::serviceTypeCount; ++number) {
        const auto type = ServiceType(number);
        const QString name = serviceName(type);
        const bool available = remote::isAvailable(type);
        QAction* action = kinds->addAction(
            serviceIcon(type), available ? name : tr("%1 (not available in this build)").arg(name));
        action->setEnabled(available);
        connect(action, &QAction::triggered, this, [this, type] { addProfile(type); });
    }
    add->setMenu(kinds);
    m_copy = newFormatButton("copy", tr("Copy profile"));
    m_remove = newFormatButton("remove", tr("Delete profile"));
    m_remove->setObjectName(QStringLiteral("removeProfile"));
    auto* listButtons = new QHBoxLayout;
    for (QToolButton* button : {add, m_copy, m_remove}) {
        listButtons->addWidget(button);
    }
    listButtons->addStretch();
    leftLayout->addLayout(listButtons);

    m_global = new GlobalProfilePage(m_stack);
    m_defaults = createFtpProfilePage(true, m_stack);
    m_stack->addWidget(m_global);
    m_stack->addWidget(m_defaults);
    for (int number = 0; number < remote::serviceTypeCount; ++number) {
        m_pages.append(createServiceProfilePage(ServiceType(number), m_stack));
        m_stack->addWidget(m_pages.last());
    }
    m_global->load(m_set.global);
    m_defaults->load(m_set.defaults);

    auto* splitter = new QSplitter;
    splitter->addWidget(left);
    splitter->addWidget(m_stack);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &ProfilesDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(splitter, 1);
    layout->addWidget(buttons);

    const auto addAction = [this](const QString& text, const QKeySequence& key, const auto& slot) {
        auto* action = new QAction(text, m_list);
        action->setShortcut(key);
        action->setShortcutContext(Qt::WidgetShortcut);
        m_list->addAction(action);
        connect(action, &QAction::triggered, this, slot);
    };
    addAction(tr("&Copy"), {}, &ProfilesDialog::copyCurrent);
    addAction(tr("&Rename"), QKeySequence(Qt::Key_F2), [this] {
        if (m_list->currentRow() >= firstProfileRow) {
            m_list->editItem(m_list->currentItem());
        }
    });
    addAction(tr("&Delete"), QKeySequence(Qt::Key_Delete), &ProfilesDialog::removeCurrent);
    connect(m_copy, &QToolButton::clicked, this, &ProfilesDialog::copyCurrent);
    connect(m_remove, &QToolButton::clicked, this, &ProfilesDialog::removeCurrent);
    connect(m_list, &QListWidget::currentItemChanged, this, &ProfilesDialog::showCurrent);
    connect(m_list, &QListWidget::itemChanged, this, &ProfilesDialog::nameEdited);
    fillList();
    m_list->setCurrentRow(m_set.profiles.isEmpty() ? globalRow : firstProfileRow);
    setScaledWindowSize(this, {820, 560});
    splitter->setSizes({scaledSize(240), scaledSize(580)});
}

void ProfilesDialog::fillList()
{
    const QSignalBlocker blocker(m_list);
    m_list->clear();
    m_list->addItem(new QListWidgetItem(artIcon(QStringLiteral("command-options")), tr("Global")));
    m_list->addItem(new QListWidgetItem(serviceIcon(ServiceType::Ftp), tr("<default> FTP")));
    for (const Profile& profile : std::as_const(m_set.profiles)) {
        auto* item = new QListWidgetItem(serviceIcon(profile.type), profile.name);
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        item->setToolTip(serviceName(profile.type));
        m_list->addItem(item);
    }
}

void ProfilesDialog::takeFromPage(int row)
{
    if (row == globalRow) {
        m_global->store(m_set.global);
    } else if (row == defaultRow) {
        m_defaults->store(m_set.defaults);
        if (!m_defaults->proxyPassword().isEmpty()) {
            m_proxyPasswords.insert(QString(), m_defaults->proxyPassword());
        }
    } else if (row >= firstProfileRow && row < rowOfProfile(int(m_set.profiles.size()))) {
        Profile& profile = m_set.profiles[row - firstProfileRow];
        const ProfilePage* page = m_pages.at(int(profile.type));
        page->store(profile);
        if (!page->password().isEmpty()) {
            m_passwords.insert(profile.name, page->password());
        }
        if (!page->proxyPassword().isEmpty()) {
            m_proxyPasswords.insert(profile.name, page->proxyPassword());
        }
    }
}

void ProfilesDialog::showCurrent(QListWidgetItem* now, QListWidgetItem* before)
{
    if (before != nullptr) {
        takeFromPage(m_list->row(before));
    }
    const int row = now == nullptr ? globalRow : m_list->row(now);
    m_copy->setEnabled(row >= firstProfileRow);
    m_remove->setEnabled(row >= firstProfileRow);
    if (row == globalRow) {
        m_stack->setCurrentWidget(m_global);
    } else if (row == defaultRow) {
        m_stack->setCurrentWidget(m_defaults);
    } else {
        const Profile& profile = m_set.profiles.at(row - firstProfileRow);
        ProfilePage* page = m_pages.at(int(profile.type));
        page->load(profile);
        m_stack->setCurrentWidget(page);
    }
}

QString ProfilesDialog::freeName(const QString& wanted) const
{
    QString name = wanted;
    for (int number = 2; m_set.find(name) != nullptr; ++number) {
        name = QStringLiteral("%1 %2").arg(wanted).arg(number);
    }
    return name;
}

void ProfilesDialog::addProfile(ServiceType type)
{
    takeFromPage(m_list->currentRow());
    Profile profile;
    profile.type = type;
    profile.name = freeName(serviceName(type));
    m_set.profiles.append(profile);
    fillList();
    m_list->setCurrentRow(rowOfProfile(int(m_set.profiles.size()) - 1));
    m_list->editItem(m_list->currentItem());
}

void ProfilesDialog::copyCurrent()
{
    const int row = m_list->currentRow();
    if (row < firstProfileRow) {
        return;
    }
    takeFromPage(row);
    Profile profile = m_set.profiles.at(row - firstProfileRow);
    profile.name = freeName(profile.name);
    m_set.profiles.insert(row - firstProfileRow + 1, profile);
    fillList();
    m_list->setCurrentRow(row + 1);
}

void ProfilesDialog::removeCurrent()
{
    const int row = m_list->currentRow();
    if (row < firstProfileRow) {
        return;
    }
    const QString name = m_set.profiles.at(row - firstProfileRow).name;
    auto* box = new QMessageBox(QMessageBox::Question, tr("Delete Profile"),
                                tr("Delete the profile \"%1\"?").arg(name), QMessageBox::Yes | QMessageBox::No, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    connect(box, &QMessageBox::finished, this, [this, name](int answer) {
        const auto index = m_set.find(name) - m_set.profiles.constData();
        if (answer != QMessageBox::Yes || m_set.find(name) == nullptr) {
            return;
        }
        m_set.profiles.removeAt(index);
        m_passwords.remove(name);
        m_proxyPasswords.remove(name);
        m_renamed.remove(name);
        fillList();
        m_list->setCurrentRow(qMin(int(index) + firstProfileRow, m_list->count() - 1));
    });
    box->open();
}

void ProfilesDialog::nameEdited(QListWidgetItem* item)
{
    const int row = m_list->row(item);
    if (row < firstProfileRow) {
        return;
    }
    Profile& profile = m_set.profiles[row - firstProfileRow];
    const QString name = item->text().trimmed();
    const Profile* same = m_set.find(name);
    if (name == profile.name) {
        return;
    }
    if (!remote::isUsableProfileName(name) || (same != nullptr && same != &profile)) {
        const QSignalBlocker blocker(m_list);
        item->setText(profile.name);
        auto* box = new QMessageBox(QMessageBox::Warning, tr("Rename Profile"),
                                    tr("The name is in use, or has one of the characters / and ?, or is empty."),
                                    QMessageBox::Ok, this);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->open();
        return;
    }
    for (QMap<QString, QString>* typed : {&m_passwords, &m_proxyPasswords}) {
        if (typed->contains(profile.name)) {
            typed->insert(name, typed->take(profile.name));
        }
    }
    const QString had = m_renamed.contains(profile.name) ? m_renamed.take(profile.name) : profile.name;
    if (had != name) {
        m_renamed.insert(name, had);
    }
    profile.name = name;
}

void ProfilesDialog::accept()
{
    takeFromPage(m_list->currentRow());
    QDialog::accept();
}

QList<ProfilesDialog::TypedSecret> ProfilesDialog::typedSecrets() const
{
    QList<TypedSecret> secrets;
    for (auto it = m_passwords.cbegin(); it != m_passwords.cend(); ++it) {
        if (const Profile* profile = m_set.find(it.key())) {
            const QString user
                = profile->type == ServiceType::AmazonS3 ? profile->accessKey : profile->user;
            secrets.append({QLatin1String("profile:") + profile->name, user, it.value(), profile->savePassword});
        }
    }
    for (auto it = m_proxyPasswords.cbegin(); it != m_proxyPasswords.cend(); ++it) {
        const Profile* profile = it.key().isEmpty() ? &m_set.defaults : m_set.find(it.key());
        if (profile != nullptr && !profile->proxyUser.isEmpty()) {
            const QString key = QStringLiteral("proxy://%1@%2:%3")
                                    .arg(profile->proxyUser, profile->proxyHost)
                                    .arg(profile->proxyPort);
            secrets.append({key, profile->proxyUser, it.value(), true});
        }
    }
    return secrets;
}

} // namespace chrono_compare
