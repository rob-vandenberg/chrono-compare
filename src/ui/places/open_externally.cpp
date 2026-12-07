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


#include "places/open_externally.h"

#include "places/places.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QFutureWatcher>
#include <QMessageBox>
#include <QUrl>
#include <QtConcurrentRun>

#include <vector>

// --- Version ------------------------------------------------------------
// open_externally.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare {

namespace {

std::vector<places::LocalCopy>& keptCopies()
{
    static std::vector<places::LocalCopy> copies;
    return copies;
}

void tell(const QString& path, const QString& reason, QWidget* parent)
{
    const QString text = QCoreApplication::translate("chrono_compare::OpenExternally", "\"%1\" could not be opened.").arg(path);
    auto* message = new QMessageBox(QMessageBox::Warning, QCoreApplication::applicationName(),
                                    reason.isEmpty() ? text : text + QStringLiteral("\n\n") + reason, QMessageBox::Ok,
                                    parent);
    message->setAttribute(Qt::WA_DeleteOnClose);
    message->open();
}

} // namespace

void openWithApplication(const QString& path, QObject* context, const std::function<void()>& failed)
{
    auto* watcher = new QFutureWatcher<FileResult<places::LocalCopy>>(context);
    QObject::connect(watcher, &QFutureWatcher<FileResult<places::LocalCopy>>::finished, context,
                     [watcher, failed, path, context] {
                         const FileResult<places::LocalCopy> copy = watcher->result();
                         watcher->deleteLater();
                         if (copy.ok() && copy.value->keptBy) {
                             keptCopies().push_back(*copy.value);
                         }
                         if (copy.ok() && QDesktopServices::openUrl(QUrl::fromLocalFile(copy.value->path))) {
                             return;
                         }
                         if (failed) {
                             failed();
                         } else if (copy.error.kind != FileErrorKind::Cancelled) {
                             tell(path, copy.error.reason, qobject_cast<QWidget*>(context));
                         }
                     });
    watcher->setFuture(QtConcurrent::run([path] { return places::namedCopy(path, {}); }));
}

} // namespace chrono_compare
