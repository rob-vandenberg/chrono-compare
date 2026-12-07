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

#include <QWidget>

// --- Version ------------------------------------------------------------
// path_edit.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

class QLineEdit;

namespace chrono_compare {

// A field for a file or a folder with a button that browses for it.
class PathEdit : public QWidget
{
    Q_OBJECT

public:
    enum class Kind { File, Folder };

    explicit PathEdit(Kind kind, QWidget* parent = nullptr);

    QString path() const;
    void setPath(const QString& path);

private:
    void browse();

    const Kind m_kind;
    QLineEdit* m_edit;
};

} // namespace chrono_compare
