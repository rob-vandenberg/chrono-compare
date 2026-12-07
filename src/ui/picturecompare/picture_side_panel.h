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

#include "picturecompare/picture_side.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QToolButton;

// --- Version ------------------------------------------------------------
// picture_side_panel.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

class PictureSession;

// The path of one side, and what is known of its file.
class PictureSidePanel : public QWidget
{
    Q_OBJECT

public:
    PictureSidePanel(PictureSide side, PictureSession& session, QWidget* parent = nullptr);

    QComboBox* pathBox() const { return m_path; }
    QString sizeText() const;
    void setInfoVisible(bool visible);
    void setRecentPaths(const QStringList& paths);

signals:
    void pathEntered(const QString& path);
    void openRequested();
    void openClipboardRequested();
    void formatChosen(const QString& id);

private:
    void enterPath();
    void showSide();
    void fillFormats();

    const PictureSide m_side;
    PictureSession& m_session;
    QComboBox* m_path;
    QToolButton* m_open;
    QWidget* m_infoBar;
    QLabel* m_date;
    QLabel* m_bytes;
    QToolButton* m_format;
    QLabel* m_size;
};

} // namespace chrono_compare
