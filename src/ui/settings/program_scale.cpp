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


#include "settings/program_scale.h"

#include "settings/exact_font.h"
#include "settings/scaled_style.h"

#include <QApplication>
#include <QFontInfo>
#include <QTimer>
#include <QEvent>
#include <QFont>
#include <QWidget>

#include <algorithm>

// --- Version ------------------------------------------------------------
// program_scale.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Exact sizes of text; what follows the scale
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

constexpr int cleaningMilliseconds = 3000;

int scaleInUse = 100;

// The size the program started with. Every scale is worked out from it, so none is scaled twice.
const QFont& unscaledFont()
{
    static const QFont font = QApplication::font();
    return font;
}

} // namespace

int validProgramScale(int percent)
{
    const int limited = std::clamp(percent, smallestProgramScale, largestProgramScale);
    return (limited + programScaleStep / 2) / programScaleStep * programScaleStep;
}

void setProgramScale(int percent)
{
    const QFont& atFullSize = unscaledFont();
    const int valid = validProgramScale(percent);
    if (valid == scaleInUse) {
        return;
    }
    scaleInUse = valid;
    startNewExactFonts();
    QApplication::setFont(scaledFont(atFullSize));
    // The sizes of the style have changed with the font, and only this makes every widget measure itself again.
    // Queued behind the new font, or they would measure with the old one.
    const QWidgetList widgets = QApplication::allWidgets();
    for (QWidget* widget : widgets) {
        QCoreApplication::postEvent(widget, new QEvent(QEvent::StyleChange));
    }
    emit ProgramScaleNotifier::instance().changed();
    // Once the person is done with the slider.
    static QTimer* cleaning = nullptr;
    if (cleaning == nullptr) {
        cleaning = new QTimer(qApp);
        cleaning->setSingleShot(true);
        cleaning->setInterval(cleaningMilliseconds);
        QObject::connect(cleaning, &QTimer::timeout, qApp, forgetUnusedExactFonts);
        QObject::connect(cleaning, &QObject::destroyed, [] { cleaning = nullptr; });
    }
    cleaning->start();
}

int programScale()
{
    return scaleInUse;
}

int scaledSize(double size)
{
    const double scaled = isMeasuringAtFullSize() ? size : size * scaleInUse / 100.0;
    if (size <= 0) {
        return qRound(scaled);
    }
    return std::max(1, qRound(scaled));
}

QFont scaledFont(const QFont& atFullSize)
{
    if (scaleInUse == 100) {
        return plainFont(atFullSize);
    }
    return exactFont(atFullSize, QFontInfo(plainFont(atFullSize)).pixelSize() * scaleInUse / 100.0);
}

QFont programFontAtFullSize()
{
    return unscaledFont();
}

ProgramScaleNotifier& ProgramScaleNotifier::instance()
{
    static ProgramScaleNotifier notifier;
    return notifier;
}

void whenScaled(QObject* owner, const std::function<void()>& apply)
{
    apply();
    QObject::connect(&ProgramScaleNotifier::instance(), &ProgramScaleNotifier::changed, owner, apply);
}

} // namespace chrono_compare
