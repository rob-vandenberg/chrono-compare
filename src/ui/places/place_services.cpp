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


#include "places/place_services.h"

#include "folders/folder_session_record.h"
#include "frame/command_ids.h"
#include "frame/main_window.h"
#include "frame/session_view.h"
#include "frame/window_manager.h"
#include "places/archive_passwords.h"
#include "places/archive_types.h"
#include "places/password_dialog.h"
#include "places/places.h"
#include "places/snapshot_dialog.h"
#include "places/snapshot_progress.h"

#include <QApplication>
#include <QFileDialog>
#include <QPointer>
#include <QSettings>
#include <QTimer>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>

// --- Version ------------------------------------------------------------
// place_services.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare {

namespace {

constexpr const char* masksGroup = "archive-types";
constexpr std::chrono::milliseconds pollTime{100};

std::atomic<bool> isEnding = false;

bool isFolderSession(SessionType type)
{
    return type == SessionType::FolderCompare || type == SessionType::FolderSync || type == SessionType::FolderMerge;
}

} // namespace

// A question of a worker thread, which waits for its answer.
struct PlaceServices::Asking
{
    QString archive;
    bool lastWasWrong = false;
    std::mutex mutex;
    std::condition_variable changed;
    bool isAnswered = false;
    bool isOver = false; // nobody waits for it any more
    std::optional<QString> answer;

    void finish(const std::optional<QString>& given)
    {
        const std::lock_guard lock(mutex);
        if (isAnswered) {
            return;
        }
        answer = given;
        isAnswered = true;
        changed.notify_all();
    }
};

PlaceServices::PlaceServices(WindowManager& windows, QObject* parent)
    : QObject(parent)
    , m_windows(windows)
{
    isEnding = false;
    loadArchiveTypes(windows.settings());
    windows.setProgramCommand(command_ids::saveSnapshot, [this](MainWindow* window) { saveSnapshot(window); });
    places::passwords::setAsker([self = QPointer<PlaceServices>(this)](const QString& archive, bool lastWasWrong,
                                                                      const places::StopRequested& stop) {
        auto asking = std::make_shared<Asking>();
        asking->archive = archive;
        asking->lastWasWrong = lastWasWrong;
        QMetaObject::invokeMethod(
            qApp,
            [self, asking] {
                if (self) {
                    self->askPassword(asking);
                } else {
                    asking->finish(std::nullopt);
                }
            },
            Qt::QueuedConnection);
        std::unique_lock lock(asking->mutex);
        while (!asking->isAnswered) {
            if (isEnding || (stop && stop())) {
                asking->isOver = true;
                return std::optional<QString>();
            }
            asking->changed.wait_for(lock, pollTime);
        }
        return asking->answer;
    });
}

PlaceServices::~PlaceServices()
{
    isEnding = true;
    places::passwords::setAsker({});
}

void PlaceServices::loadArchiveTypes(QSettings& settings)
{
    QMap<QString, QString> masks;
    settings.beginGroup(QLatin1String(masksGroup));
    const QStringList ids = settings.childKeys();
    for (const QString& id : ids) {
        masks.insert(id, settings.value(id).toString());
    }
    settings.endGroup();
    places::ArchiveTypes::setCurrent(places::ArchiveTypes::withMasks(masks));
}

void PlaceServices::saveArchiveTypes(QSettings& settings)
{
    const QMap<QString, QString> masks = places::ArchiveTypes::current()->changedMasks();
    settings.remove(QLatin1String(masksGroup));
    settings.beginGroup(QLatin1String(masksGroup));
    for (auto it = masks.cbegin(); it != masks.cend(); ++it) {
        settings.setValue(it.key(), it.value());
    }
    settings.endGroup();
}

void PlaceServices::askPassword(const std::shared_ptr<Asking>& asking)
{
    {
        const std::lock_guard lock(asking->mutex);
        if (asking->isOver) {
            return;
        }
    }
    QWidget* parent = QApplication::activeModalWidget();
    auto* dialog = new PasswordDialog(asking->archive, asking->lastWasWrong,
                                      parent != nullptr ? parent : QApplication::activeWindow());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    // It goes when the job that asks is cancelled.
    auto* watch = new QTimer(dialog);
    connect(watch, &QTimer::timeout, dialog, [dialog, asking] {
        const std::lock_guard lock(asking->mutex);
        if (asking->isOver) {
            QMetaObject::invokeMethod(dialog, &QDialog::reject, Qt::QueuedConnection);
        }
    });
    watch->start(pollTime);
    connect(dialog, &QDialog::finished, this, [dialog, asking](int result) {
        asking->finish(result == QDialog::Accepted ? std::optional(dialog->password()) : std::nullopt);
    });
    // The window may go with its parent, without an answer.
    connect(dialog, &QObject::destroyed, this, [asking] { asking->finish(std::nullopt); });
    dialog->open();
}

void PlaceServices::saveSnapshot(MainWindow* window)
{
    SnapshotDialog::Setup setup;
    const SessionView* view = window != nullptr ? window->currentView() : nullptr;
    if (view != nullptr && isFolderSession(view->type())) {
        setup.session = folderSettingsOf(view->sessionRecord());
        setup.leftFolder = setup.session->sides[folders::index(folders::Side::Left)].folder;
        setup.rightFolder = setup.session->sides[folders::index(folders::Side::Right)].folder;
    }
    auto* dialog = new SnapshotDialog(setup, m_windows.settings(), window);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    const QPointer<MainWindow> target(window);
    connect(dialog, &QDialog::accepted, this, [this, dialog, target] {
        SnapshotRequest request = dialog->request();
        auto* files = new QFileDialog(target, tr("Save Snapshot"), request.folder);
        files->setAttribute(Qt::WA_DeleteOnClose);
        files->setAcceptMode(QFileDialog::AcceptSave);
        files->setNameFilter(tr("Snapshots (*%1)").arg(places::snapshotExtension()));
        files->setDefaultSuffix(places::snapshotExtension().mid(1));
        connect(files, &QFileDialog::fileSelected, this, [this, target, request](const QString& path) mutable {
            request.target = path;
            startSaving(target, request);
        });
        files->open();
    });
    dialog->open();
}

void PlaceServices::startSaving(MainWindow* window, const SnapshotRequest& request)
{
    auto* progress = new SnapshotProgress(request, window);
    progress->setAttribute(Qt::WA_DeleteOnClose);
    progress->start();
}

} // namespace chrono_compare
