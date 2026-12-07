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


#include "places/snapshot_progress.h"

#include "settings/scaled_sizes.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// snapshot_progress.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 reportMilliseconds = 60;
constexpr int currentWidth = 460;

} // namespace

// Shared with the thread, which may outlive the window.
struct SnapshotProgress::State
{
    SnapshotRequest request;
    folders::JobToken token;
};

SnapshotProgress::SnapshotProgress(const SnapshotRequest& request, QWidget* parent)
    : QDialog(parent)
    , m_state(std::make_shared<State>())
    , m_current(new QLabel)
    , m_count(new QLabel)
    , m_buttons(new QDialogButtonBox(QDialogButtonBox::Cancel))
{
    m_state->request = request;
    setWindowTitle(tr("Save Snapshot"));
    setWindowModality(Qt::WindowModal);
    m_current->setTextFormat(Qt::PlainText);
    auto* bar = new QProgressBar;
    bar->setRange(0, 0);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &SnapshotProgress::reject);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_current);
    layout->addWidget(bar);
    layout->addWidget(m_count);
    layout->addWidget(m_buttons);
    setScaledFixedWidth(this, 500);
    show(0, request.folder);
}

SnapshotProgress::~SnapshotProgress()
{
    m_state->token.cancel();
}

void SnapshotProgress::start()
{
    m_isRunning = true;
    QDialog::show();
    auto* watcher = new QFutureWatcher<SnapshotResult>(this);
    connect(watcher, &QFutureWatcher<SnapshotResult>::finished, this, [this, watcher] { finish(watcher->result()); });
    watcher->setFuture(QtConcurrent::run([state = m_state, self = QPointer<SnapshotProgress>(this)] {
        QElapsedTimer sinceReport;
        sinceReport.start();
        return saveSnapshot(state->request, state->token, [&](qint64 items, const QString& current) {
            if (sinceReport.elapsed() < reportMilliseconds) {
                return;
            }
            sinceReport.restart();
            QMetaObject::invokeMethod(
                qApp,
                [self, items, current] {
                    if (self) {
                        self->show(items, current);
                    }
                },
                Qt::QueuedConnection);
        });
    }));
}

void SnapshotProgress::show(qint64 items, const QString& current)
{
    m_current->setText(QFontMetrics(m_current->font()).elidedText(current, Qt::ElideMiddle, currentWidth));
    m_count->setText(tr("%1 item(s)").arg(QLocale().toString(items)));
}

void SnapshotProgress::finish(const SnapshotResult& result)
{
    m_isRunning = false;
    if (result.error.kind == FileErrorKind::Cancelled) {
        QDialog::reject();
        return;
    }
    if (result.error.ok() && result.problems.isEmpty()) {
        accept();
        return;
    }
    auto* box = new QMessageBox(QMessageBox::Warning, tr("Save Snapshot"),
                                result.error.ok()
                                    ? tr("The snapshot was saved, but not everything could be read.")
                                    : tr("The snapshot could not be saved.\n\n%1").arg(result.error.reason),
                                QMessageBox::Ok, parentWidget());
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    box->setDetailedText(result.problems.join(QLatin1Char('\n')));
    box->open();
    accept();
}

void SnapshotProgress::reject()
{
    if (!m_isRunning) {
        QDialog::reject();
        return;
    }
    m_buttons->button(QDialogButtonBox::Cancel)->setEnabled(false);
    m_count->setText(tr("Cancelling..."));
    m_state->token.cancel();
}

} // namespace chrono_compare
