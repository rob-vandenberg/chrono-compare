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

#include "mediacompare/media_info_dialog.h"

#include "mediacompare/media_session.h"
#include "settings/program_scale.h"

#include <QDateTime>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// media_info_dialog.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

QLabel* valueLabel(const QString& text)
{
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

struct Counts
{
    int same = 0;
    int important = 0;
    int unimportant = 0;
    int leftOnly = 0;
    int rightOnly = 0;
};

Counts countsOf(const MediaComparison& comparison)
{
    Counts counts;
    for (const MediaRow& row : comparison.rows) {
        if (row.isOrphan()) {
            ++(row.left ? counts.leftOnly : counts.rightOnly);
        } else if (row.kind == DifferenceKind::Same) {
            ++counts.same;
        } else {
            ++(row.kind == DifferenceKind::Important ? counts.important : counts.unimportant);
        }
    }
    return counts;
}

} // namespace

MediaInfoDialog::MediaInfoDialog(const MediaSession& session, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Media Compare Info"));
    auto* grid = new QGridLayout;
    whenScaled(grid, [grid] { grid->setHorizontalSpacing(scaledSize(24)); });
    int row = 0;
    const auto addRow = [&](const QString& caption, const QString& left, const QString& right) {
        grid->addWidget(new QLabel(caption), row, 0);
        grid->addWidget(valueLabel(left), row, 1);
        grid->addWidget(valueLabel(right), row, 2);
        ++row;
    };
    const auto time = [](const MediaFile& file) {
        return file.stamp.exists
            ? QLocale().toString(QDateTime::fromMSecsSinceEpoch(file.stamp.modifiedNanoseconds / 1000000),
                                 QLocale::ShortFormat)
            : QString();
    };
    const MediaFile& left = session.file(MediaSide::Left);
    const MediaFile& right = session.file(MediaSide::Right);
    const auto number = [](qint64 value) { return QLocale().toString(value); };
    addRow(QString(), tr("Left"), tr("Right"));
    addRow(tr("File:"), left.path, right.path);
    addRow(tr("Modified:"), time(left), time(right));
    addRow(tr("Bytes:"), number(left.stamp.size), number(right.stamp.size));
    addRow(tr("Format:"), left.formatText, right.formatText);
    if (session.isCompared() && session.hasBothSides()) {
        const Counts counts = countsOf(session.comparison());
        addRow(tr("Same items:"), number(counts.same), number(counts.same));
        addRow(tr("Items with important differences:"), number(counts.important), number(counts.important));
        addRow(tr("Items with unimportant differences:"), number(counts.unimportant), number(counts.unimportant));
        addRow(tr("Items on this side only:"), number(counts.leftOnly), number(counts.rightOnly));
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(grid);
    layout->addWidget(buttons);
}

} // namespace chrono_compare
