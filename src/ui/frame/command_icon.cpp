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

#include "frame/command_icon.h"

#include "settings/scaled_style.h"

#include <QFile>
#include <QGuiApplication>
#include <QIconEngine>
#include <QPalette>
#include <QPixmap>

// --- Version ------------------------------------------------------------
// command_icon.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Sharp at every scale
// v0.1.21: Two sets, the one of the theme in use
// v0.0.3: Initial release

namespace chrono_compare {

namespace {

// Two pictures of one icon; each time it is drawn, the one of the theme in use.
class ThemedIconEngine : public QIconEngine
{
public:
    ThemedIconEngine(const QIcon& light, const QIcon& dark)
        : m_light(light)
        , m_dark(dark)
    {
    }

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override
    {
        current().paint(painter, rect, Qt::AlignCenter, mode, state);
    }
    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        return current().pixmap(size, 1.0, mode, state);
    }
    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override
    {
        // In a control that is drawn enlarged, as many points as it takes to be sharp.
        return current().pixmap(size, scale * drawnScale(), mode, state);
    }
    QSize actualSize(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        return current().actualSize(size, mode, state);
    }
    QList<QSize> availableSizes(QIcon::Mode mode, QIcon::State state) override
    {
        return current().availableSizes(mode, state);
    }
    QString key() const override { return QStringLiteral("chrono-compare-themed"); }
    QIconEngine* clone() const override { return new ThemedIconEngine(m_light, m_dark); }
    bool isNull() override { return current().isNull(); }

private:
    const QIcon& current() const
    {
        return QGuiApplication::palette().color(QPalette::Window).lightness() < 128 ? m_dark : m_light;
    }

    QIcon m_light;
    QIcon m_dark;
};

} // namespace

QIcon artIcon(const QString& name)
{
    const QString light = QStringLiteral(":/art/icons-light/%1.svg").arg(name);
    if (name.isEmpty() || !QFile::exists(light)) {
        return {};
    }
    return QIcon(new ThemedIconEngine(QIcon(light), QIcon(QStringLiteral(":/art/icons-dark/%1.svg").arg(name))));
}

} // namespace chrono_compare
