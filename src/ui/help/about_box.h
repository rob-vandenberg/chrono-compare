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

#include <QDialog>

// --- Version ------------------------------------------------------------
// about_box.h 0.4.47

// --- Version history ----------------------------------------------------
// v0.4.47: The licence read from the installed file beside the drawing thread; the colours of both themes
// v0.4.40: Initial release

class QLabel;
class QEvent;
class QPlainTextEdit;
class QPushButton;
class QSettings;

namespace chrono_compare {

class LicenceScrollBar;
class Updater;

// Help > About... and F1: a window, not a dialog box, since it holds the
// licence text: it can be resized and comes back at its size and place.
class AboutBox : public QDialog
{
    Q_OBJECT

public:
    AboutBox(QSettings& settings, Updater& updater, QWidget* parent = nullptr);

    // The licence as shown; empty until it is read, or when its file cannot be read.
    QString licenceText() const;
    QPushButton* checkButton() const { return m_check; }
    // The update check's answer: checking, up to date, GitHub not reached, not installed from a package.
    QLabel* answerLabel() const { return m_answer; }

signals:
    // The licence file was read and its text put in the field.
    void licenceShown();

protected:
    void done(int result) override;
    bool event(QEvent* event) override;

private:
    void showAnswer();
    void readLicence();
    void showColors();

    QSettings& m_settings;
    Updater& m_updater;
    QPlainTextEdit* m_licence;
    QPushButton* m_close;
    QPushButton* m_check;
    LicenceScrollBar* m_scrollBar = nullptr;
    QLabel* m_link = nullptr;
    QLabel* m_answer;
};

} // namespace chrono_compare
