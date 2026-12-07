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

#include "hex/hex_info_dialog.h"

#include "hex/hex_session.h"
#include "settings/program_scale.h"

#include <QDateTime>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// hex_info_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

QLabel* valueLabel(const QString& text)
{
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

} // namespace

HexInfoDialog::HexInfoDialog(const HexSession& session, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Hex Compare Info"));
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
    const auto time = [&session](HexSide side) {
        const FileStamp& stamp = session.file(side).stamp;
        return stamp.exists ? QLocale().toString(QDateTime::fromMSecsSinceEpoch(stamp.modifiedNanoseconds / 1000000),
                                                 QLocale::ShortFormat)
                            : QString();
    };
    const HexAlignment::Statistics statistics = session.alignment().statistics();
    const bool compared = session.hasBothSides() && session.isCompared();
    addRow(QString(), tr("Left"), tr("Right"));
    addRow(tr("File:"), session.file(HexSide::Left).path, session.file(HexSide::Right).path);
    addRow(tr("Modified:"), time(HexSide::Left), time(HexSide::Right));
    addRow(tr("Bytes:"), number(session.content(HexSide::Left).size()), number(session.content(HexSide::Right).size()));
    if (compared) {
        addRow(tr("Same bytes:"), number(statistics.same), number(statistics.same));
        addRow(tr("Different bytes:"), number(statistics.different), number(statistics.different));
        addRow(tr("Bytes on this side only:"), number(statistics.leftOnly), number(statistics.rightOnly));
        addRow(tr("Difference sections:"), number(statistics.sections), {});
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(grid);
    layout->addWidget(buttons);
}

} // namespace chrono_compare
