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

#include "folders/folder_source.h"
#include "remote/remote_profile.h"

#include <QDialog>

#include <functional>
#include <memory>

// --- Version ------------------------------------------------------------
// profile_browser.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace chrono_compare {

// Browsing using profiles: the local file system, Quick Connect, and the named profiles, each with its folders.
class ProfileBrowser : public QDialog
{
    Q_OBJECT

public:
    enum class Mode { Folder, OpenFile, SaveFile };

    ProfileBrowser(Mode mode, const QString& start, QWidget* parent);
    ~ProfileBrowser() override;

    // The folder or file that was chosen, as a whole path.
    QString path() const { return m_path; }

    void accept() override;

    // Asks with a browser of its own, which does not hold up the program.
    static void ask(Mode mode, const QString& start, QWidget* parent,
                    const std::function<void(const QString& path)>& chosen);

private:
    QWidget* browsePage();
    QWidget* quickConnectPage();
    void placeChosen(QTreeWidgetItem* item);
    void quickConnect();
    void showQuickConnect(remote::ServiceType type);
    void openFolder(const QString& folder);
    void showListing(const QString& folder, const folders::FolderListing& listing);
    void itemActivated(QTreeWidgetItem* item);
    void itemSelected();
    void showState();
    void askToReplace(const QString& name);
    void finish();

    Mode m_mode;
    QString m_folder;
    QString m_path;
    remote::ServiceType m_quickType = remote::ServiceType::Ftp;
    std::shared_ptr<folders::JobToken> m_listing; // of the listing that runs
    QTreeWidget* m_places;
    QStackedWidget* m_stack;
    QLineEdit* m_location = nullptr;
    QToolButton* m_up = nullptr;
    QTreeWidget* m_items = nullptr;
    QLabel* m_message = nullptr;
    QLineEdit* m_name = nullptr;
    QLabel* m_quickTitle = nullptr;
    QComboBox* m_protocol = nullptr;
    QLineEdit* m_host = nullptr;
    QSpinBox* m_port = nullptr;
    QLineEdit* m_url = nullptr;
    QLineEdit* m_user = nullptr;
    QLineEdit* m_password = nullptr;
    QPushButton* m_accept = nullptr;
};

} // namespace chrono_compare
