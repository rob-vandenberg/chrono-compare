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

#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>

#include <cstdio>

// --- Version ------------------------------------------------------------
// make_icons.cpp 0.0.1

// --- Version history ----------------------------------------------------
// v0.0.1: Initial release

// A tool of the build, never shipped: turns the program's own icon,
// art/chrono-compare.svg, into what the desktops want (D-009), so the SVG
// stays the one source:
//   make_icons <svg> <output folder>
// writes chrono-compare-<size>.png at 16, 24, 32, 48, 64, 128 and 256.

namespace {

QImage render(QSvgRenderer& renderer, int size)
{
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    renderer.render(&painter);
    return image;
}

} // namespace

int main(int argc, char* argv[])
{
    QGuiApplication application(argc, argv);
    if (argc != 3) {
        std::fprintf(stderr, "usage: make_icons <svg> <output folder>\n");
        return 2;
    }
    QSvgRenderer renderer(QString::fromLocal8Bit(argv[1]));
    if (!renderer.isValid()) {
        std::fprintf(stderr, "make_icons: %s is not a picture it can read\n", argv[1]);
        return 1;
    }
    const QString folder = QString::fromLocal8Bit(argv[2]);
    for (const int size : {16, 24, 32, 48, 64, 128, 256}) {
        if (!render(renderer, size).save(QStringLiteral("%1/chrono-compare-%2.png").arg(folder).arg(size))) {
            std::fprintf(stderr, "make_icons: the %d-pixel icon could not be written\n", size);
            return 1;
        }
    }
    return 0;
}
