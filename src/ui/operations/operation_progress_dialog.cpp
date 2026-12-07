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

#include "operations/operation_progress_dialog.h"

#include "settings/scaled_sizes.h"

#include <QDialogButtonBox>
#include <QFontMetrics>
#include <QLabel>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// operation_progress_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.7: Initial release

namespace chrono_compare::operations {

namespace {

constexpr int steps = 1000;

void showPart(QProgressBar* bar, qint64 done, qint64 total)
{
    bar->setMaximum(steps);
    bar->setValue(total > 0 ? int(double(done) / double(total) * steps) : 0);
}

} // namespace

OperationProgressDialog::OperationProgressDialog(const QString& title, QWidget* parent)
    : QDialog(parent)
    , m_current(new QLabel)
    , m_file(new QProgressBar)
    , m_all(new QProgressBar)
    , m_counts(new QLabel)
{
    setWindowTitle(title);
    setWindowModality(Qt::WindowModal);
    m_current->setTextFormat(Qt::PlainText);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    m_cancel = buttons->button(QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::rejected, this, &OperationProgressDialog::reject);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_current);
    layout->addWidget(m_file);
    layout->addWidget(m_all);
    layout->addWidget(m_counts);
    layout->addWidget(buttons);
    setScaledFixedWidth(this, 520);
}

void OperationProgressDialog::show(const Progress& progress)
{
    m_current->setText(QFontMetrics(m_current->font()).elidedText(progress.current, Qt::ElideMiddle, 490));
    m_current->setToolTip(progress.current);
    if (progress.isPreparing) {
        m_all->setMaximum(0);
        m_counts->setText(tr("Preparing: %1 item(s)").arg(progress.filesTotal));
        return;
    }
    showPart(m_file, progress.fileBytesDone, progress.fileBytesTotal);
    if (progress.bytesTotal > 0)
        showPart(m_all, progress.bytesDone, progress.bytesTotal);
    else
        showPart(m_all, progress.filesDone, progress.filesTotal);
    const QLocale locale;
    m_counts->setText(tr("%1 of %2 item(s), %3 of %4")
                          .arg(locale.toString(progress.filesDone), locale.toString(progress.filesTotal),
                               locale.formattedDataSize(progress.bytesDone),
                               locale.formattedDataSize(progress.bytesTotal)));
}

void OperationProgressDialog::showCancelling()
{
    m_cancel->setEnabled(false);
    m_counts->setText(tr("Cancelling..."));
}

void OperationProgressDialog::reject()
{
    if (m_cancel->isEnabled())
        emit cancelRequested();
}

} // namespace chrono_compare::operations
