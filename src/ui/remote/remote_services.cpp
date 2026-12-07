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

#include "remote/remote_services.h"

#include "frame/command_ids.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "places/password_dialog.h"
#include "remote/ask_on_window.h"
#include "remote/cloud_service.h"
#include "remote/profiles_dialog.h"
#include "remote/remote_error.h"
#include "remote/remote_places.h"
#include "remote/secret_service_store.h"
#include "remote/trust.h"
#include "remote/trust_dialog.h"

#include <QDesktopServices>
#include <QMessageBox>
#include <QPushButton>
#include <QThreadPool>

// --- Version ------------------------------------------------------------
// remote_services.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

using remote::ProfileSet;

namespace {

// A worker waits for an answer until its work is cancelled, or the program ends.
places::StopRequested untilEnd(const places::StopRequested& stop)
{
    return [stop] { return remote::shouldStop(stop); };
}

} // namespace

RemoteServices::RemoteServices(WindowManager& windows, const QString& settingsFolder, QObject* parent)
    : QObject(parent)
    , m_file(settingsFolder + QStringLiteral("/profiles.json"))
{
    remote::setEnding(false);
    remote::registerServices();
    remote::trust::setFile(settingsFolder + QStringLiteral("/trusted-servers.json"));
    remote::credentials::setStore(std::make_shared<SecretServiceStore>());
    installQuestions();
    connect(&m_file, &SharedJsonFile::contentsRead, this, &RemoteServices::takeContents);
    connect(&m_file, &SharedJsonFile::problemChanged, this, [this](const QString& problem) {
        // Without the profiles the rest works.
        if (!m_isLoaded) {
            m_isLoaded = true;
            emit loaded();
        }
        emit problemChanged(problem);
    });
    windows.setProgramCommand(command_ids::profiles, [this](MainWindow* window) { showProfiles(window); });
}

RemoteServices::~RemoteServices()
{
    remote::setEnding(true);
    remote::credentials::setAsker({});
    remote::trust::setAsker({});
    remote::setSignInPage({});
    remote::credentials::setStore({});
}

void RemoteServices::installQuestions()
{
    using Login = std::optional<remote::credentials::Answer>;
    remote::credentials::setAsker([](const remote::credentials::Question& question, const places::StopRequested& stop) {
        return askOnWindow<Login>(
            std::nullopt,
            [question](QWidget* parent) -> QDialog* {
                PasswordDialog::Setup setup;
                setup.title = tr("Login");
                setup.name = question.prompt.isEmpty() ? question.key : question.prompt;
                setup.user = question.user;
                setup.asksUser = question.asksUser;
                setup.maySave = question.maySave;
                setup.lastWasWrong = question.lastWasWrong;
                return new PasswordDialog(setup, parent);
            },
            [](QDialog* dialog, int result) -> Login {
                if (result != QDialog::Accepted) {
                    return std::nullopt;
                }
                const auto* login = static_cast<PasswordDialog*>(dialog);
                return remote::credentials::Answer{login->user(), login->password(), login->saves()};
            },
            untilEnd(stop));
    });
    remote::trust::setAsker([](const remote::trust::Question& question, const places::StopRequested& stop) {
        return askOnWindow<remote::trust::Answer>(
            remote::trust::Answer::Refused,
            [question](QWidget* parent) -> QDialog* { return new TrustDialog(question, parent); },
            [](QDialog* dialog, int result) {
                return result == QDialog::Accepted ? static_cast<TrustDialog*>(dialog)->answer()
                                                   : remote::trust::Answer::Refused;
            },
            untilEnd(stop));
    });
    remote::setSignInPage([](const QString& service, const QUrl& page, const places::StopRequested& stop) {
        return askOnWindow<bool>(
            false,
            [service](QWidget* parent) -> QDialog* {
                auto* box = new QMessageBox(
                    QMessageBox::Question, tr("Sign In"),
                    tr("%1 asks you to sign in. This is done in your web browser, which comes back to Chrono Compare "
                       "by itself.")
                        .arg(service),
                    QMessageBox::Cancel, parent);
                box->addButton(tr("&Open Browser"), QMessageBox::AcceptRole);
                return box;
            },
            [page](QDialog* dialog, int) {
                const auto* box = static_cast<QMessageBox*>(dialog);
                const bool agrees = box->clickedButton() != nullptr
                    && box->buttonRole(box->clickedButton()) == QMessageBox::AcceptRole;
                return agrees && QDesktopServices::openUrl(page);
            },
            untilEnd(stop));
    });
}

void RemoteServices::takeContents(const QJsonObject& contents)
{
    const ProfileSet set = ProfileSet::fromJson(contents);
    const std::shared_ptr<const ProfileSet> current = ProfileSet::current();
    if (!m_isLoaded || set.toJson() != current->toJson()) {
        ProfileSet::setCurrent(set);
        remote::closeConnections();
    }
    if (!m_isLoaded) {
        m_isLoaded = true;
        emit loaded();
    }
}

void RemoteServices::showProfiles(QWidget* parent)
{
    if (m_dialog) {
        m_dialog->raise();
        m_dialog->activateWindow();
        return;
    }
    const ProfileSet before = *ProfileSet::current();
    m_dialog = new ProfilesDialog(before, parent);
    m_dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(m_dialog, &QDialog::accepted, this, [this, before] { saveProfiles(before, m_dialog->profiles()); });
    m_dialog->open();
}

void RemoteServices::saveProfiles(const ProfileSet& before, const ProfileSet& set)
{
    ProfileSet::setCurrent(set);
    remote::closeConnections();
    remote::credentials::forgetRefusals();
    remote::trust::forgetRefusals();
    const QJsonObject json = set.toJson();
    m_file.change([json](QJsonObject contents) {
        for (auto it = json.begin(); it != json.end(); ++it) {
            contents.insert(it.key(), it.value());
        }
        return contents;
    });
    // Passwords go to the password store of the desktop, or out of it, which may ask the person and so takes its time.
    const QList<ProfilesDialog::TypedSecret> typed = m_dialog->typedSecrets();
    QList<std::pair<QString, QString>> moved;
    const QMap<QString, QString> renamed = m_dialog->renamed();
    for (auto it = renamed.cbegin(); it != renamed.cend(); ++it) {
        if (before.find(it.value()) != nullptr && set.find(it.key()) != nullptr) {
            moved.append({QLatin1String("profile:") + it.value(), QLatin1String("profile:") + it.key()});
        }
    }
    QStringList gone;
    for (const remote::Profile& old : before.profiles) {
        const QString name = renamed.key(old.name, old.name);
        const remote::Profile* now = set.find(name);
        if (now == nullptr || (old.savePassword && !now->savePassword)) {
            gone.append(name);
        }
    }
    // What was typed counts at once, and after what a renamed profile had.
    const auto rememberTyped = [typed] {
        for (const ProfilesDialog::TypedSecret& secret : typed) {
            remote::credentials::remember(secret.key, secret.user, secret.secret);
        }
    };
    rememberTyped();
    QThreadPool::globalInstance()->start([typed, gone, moved, rememberTyped] {
        remote::credentials::move(moved, [] { return remote::shouldStop({}); });
        rememberTyped();
        for (const QString& name : gone) {
            remote::credentials::forget(QLatin1String("profile:") + name);
        }
        const std::shared_ptr<remote::credentials::SecretStore> store = remote::credentials::store();
        for (const ProfilesDialog::TypedSecret& secret : typed) {
            if (secret.isKept && store) {
                store->write(secret.key, secret.key, secret.secret, [] { return remote::shouldStop({}); });
            }
        }
    });
}

} // namespace chrono_compare
