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

#include "settings/settings_section.h"
#include "text/text_view_options.h"

class QCheckBox;
class QLabel;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

// --- Version ------------------------------------------------------------
// section_file_view_colors.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

// A button with a color that is picked; without one the color of a higher
// element stays.
class ColorChoice : public QWidget
{
    Q_OBJECT

public:
    explicit ColorChoice(QWidget* parent = nullptr);

    QColor color() const { return m_color; }
    // `standard` is what is picked first when there is no color yet.
    void setColor(const QColor& color, const QColor& standard);
    // Whether there may be no color.
    void setDefaultAllowed(bool allowed);

signals:
    void picked();

private:
    void showColor();
    void pick();

    QColor m_color;
    QColor m_standard;
    QPushButton* m_button;
    QCheckBox* m_default;
};

// The colors and the font of the file views. The colors are those of the
// theme that is shown.
class FileViewColorsSection : public SettingsSection
{
    Q_OBJECT

public:
    explicit FileViewColorsSection(const SettingsContext& context);

    void load() override;
    void apply() override;
    void showDefaults() override;

protected:
    void changeEvent(QEvent* event) override;

private:
    void buildTree();
    void showCurrent();
    void takeCurrent();
    void showFont();
    void pickFont();
    QTreeWidgetItem* addElement(QTreeWidgetItem* parent, const QString& text, int element);

    QSettings& m_settings;
    TextColors m_colors;
    QFont m_font;
    QTreeWidget* m_tree;
    QLabel* m_textLabel;
    QLabel* m_backgroundLabel;
    QLabel* m_textBackgroundLabel;
    ColorChoice* m_text;
    ColorChoice* m_background;
    ColorChoice* m_textBackground;
    QCheckBox* m_bold;
    QCheckBox* m_italic;
    QCheckBox* m_stripes;
    QCheckBox* m_systemSelection;
    QLabel* m_sample;
    bool m_showing = false;
};

} // namespace chrono_compare
