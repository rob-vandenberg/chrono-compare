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

#include <QMargins>
#include <QSize>

class QAbstractButton;
class QBoxLayout;
class QGridLayout;
class QHeaderView;
class QLayout;
class QToolBar;
class QWidget;

// --- Version ------------------------------------------------------------
// scaled_sizes.h 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Initial release
namespace chrono_compare {

// Sizes at 100%, each of which follows the scale in use while the program runs (D-030).

void setScaledMargins(QLayout* layout, const QMargins& margins);
void setScaledMargins(QWidget* widget, const QMargins& margins);
void setScaledSpacing(QLayout* layout, int spacing);
void addScaledSpacing(QBoxLayout* layout, int size);
void setScaledColumnMinimumWidth(QGridLayout* layout, int column, int width);
void setScaledFixedWidth(QWidget* widget, int width);
void setScaledFixedSize(QWidget* widget, const QSize& size);
void setScaledMinimumWidth(QWidget* widget, int width);
void setScaledMinimumHeight(QWidget* widget, int height);
void setScaledMaximumWidth(QWidget* widget, int width);
void setScaledIconSize(QAbstractButton* button, int size);
void setScaledIconSize(QToolBar* bar, int size);

// The first size of a window, and then the size the person gave it, each times the scale, as far as the screen goes.
// A size without a height gets the height the window asks for.
void setScaledWindowSize(QWidget* window, const QSize& size);
// The width of a column, and then the one the person gave it, each times the scale.
void setScaledSection(QHeaderView* header, int section, int width);

} // namespace chrono_compare
