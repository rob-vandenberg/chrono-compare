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

#pragma once

#include "picturecompare/picture_metadata.h"
#include "picturecompare/picture_view_options.h"

#include <QTreeWidget>

// --- Version ------------------------------------------------------------
// picture_metadata_tree.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// The metadata of both pictures next to each other.
class PictureMetadataTree : public QTreeWidget
{
    Q_OBJECT

public:
    explicit PictureMetadataTree(QWidget* parent = nullptr);

    void setRows(const QList<PictureMetadataRow>& rows);
    void setOptions(const PictureViewOptions& options);
    // The selected rows, each a line.
    QString selectedText() const;

signals:
    void focused();

protected:
    void changeEvent(QEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;

private:
    void showRows();
    void showFont();
    QString shown(const QString& text) const;

    QList<PictureMetadataRow> m_rows;
    PictureViewOptions m_options;
};

} // namespace chrono_compare
