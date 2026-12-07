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

#include "picturecompare/picture_info_dialog.h"

#include "picturecompare/picture_session.h"
#include "settings/program_scale.h"

#include <QDateTime>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QVBoxLayout>

#include <algorithm>

// --- Version ------------------------------------------------------------
// picture_info_dialog.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

QLabel* valueLabel(const QString& text)
{
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

QString timeText(const PictureFile& file)
{
    return file.stamp.exists
        ? QLocale().toString(QDateTime::fromMSecsSinceEpoch(file.stamp.modifiedNanoseconds / 1000000),
                             QLocale::ShortFormat)
        : QString();
}

QString sizeText(const PictureFile& file)
{
    return file.pixels.isEmpty() ? QString()
                                 : QStringLiteral("%1 x %2 x %3")
                                       .arg(file.pixels.width())
                                       .arg(file.pixels.height())
                                       .arg(file.depth);
}

} // namespace

PictureInfoDialog::PictureInfoDialog(const PictureSession& session, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Picture Compare Info"));
    auto* grid = new QGridLayout;
    whenScaled(grid, [grid] { grid->setHorizontalSpacing(scaledSize(24)); });
    int row = 0;
    const auto addRow = [&](const QString& caption, const QString& left, const QString& right) {
        grid->addWidget(new QLabel(caption), row, 0);
        grid->addWidget(valueLabel(left), row, 1);
        grid->addWidget(valueLabel(right), row, 2);
        ++row;
    };
    const auto number = [](qint64 value) { return QLocale().toString(value); };
    const PictureFile& left = session.file(PictureSide::Left);
    const PictureFile& right = session.file(PictureSide::Right);
    const auto bytes = [&number](const PictureFile& file) {
        return file.stamp.exists ? number(file.stamp.size) : QString();
    };
    addRow(QString(), tr("Left"), tr("Right"));
    addRow(tr("File:"), left.path, right.path);
    addRow(tr("Modified:"), timeText(left), timeText(right));
    addRow(tr("Bytes:"), bytes(left), bytes(right));
    addRow(tr("Type:"), left.typeName.toUpper(), right.typeName.toUpper());
    addRow(tr("Width x height x bits per pixel:"), sizeText(left), sizeText(right));
    if (session.result()) {
        const PictureDifference& difference = session.difference();
        const qint64 compared = std::max<qint64>(1, difference.same + difference.similar + difference.different);
        const auto share = [&](qint64 count) {
            return tr("%1 (%2%)").arg(number(count), QLocale().toString(100.0 * double(count) / double(compared), 'f', 2));
        };
        addRow(tr("Same pixels:"), share(difference.same), {});
        addRow(tr("Pixels with unimportant differences:"), share(difference.similar), {});
        addRow(tr("Pixels with important differences:"), share(difference.different), {});
        addRow(tr("Pixels on this side only:"), number(difference.leftOnly), number(difference.rightOnly));
        addRow(tr("Greatest difference:"), number(difference.greatest), {});
        if (session.settings().compareMetadata) {
            addRow(tr("Metadata differences:"),
                   number(std::ranges::count_if(session.metadata(), &PictureMetadataRow::isDifferent)), {});
        }
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(grid);
    layout->addWidget(buttons);
}

} // namespace chrono_compare
