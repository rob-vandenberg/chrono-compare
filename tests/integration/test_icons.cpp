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
#include "frame/icon_label.h"
#include "settings/theme.h"

#include <QApplication>
#include <QDir>
#include <QPainter>
#include <QSvgRenderer>
#include <QtTest>

#include <cmath>

// --- Version ------------------------------------------------------------
// test_icons.cpp 0.1.21

// --- Version history ----------------------------------------------------
// v0.1.21: Initial release

using namespace chrono_compare;

namespace {

constexpr int testSize = 96;

double luminance(const QColor& color)
{
    const auto part = [](double value) {
        return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * part(color.redF()) + 0.7152 * part(color.greenF()) + 0.0722 * part(color.blueF());
}

double contrast(const QColor& one, const QColor& other)
{
    const double a = luminance(one);
    const double b = luminance(other);
    return (std::max(a, b) + 0.05) / (std::min(a, b) + 0.05);
}

// What an icon stands on: lists, windows, buttons, pressed buttons.
QList<QColor> backgrounds(bool dark)
{
    const QPalette palette = dark ? darkPalette() : lightPalette();
    return {palette.color(QPalette::Base), palette.color(QPalette::Window), palette.color(QPalette::Button),
            dark ? QColor(0x3f, 0x45, 0x4b) : QColor(0xd0, 0xd5, 0xda)};
}

QStringList names(const QString& set)
{
    return QDir(QStringLiteral(":/art/icons-") + set).entryList({QStringLiteral("*.svg")}, QDir::Files, QDir::Name);
}

QImage pictureOf(const QString& name)
{
    return artIcon(name).pixmap(QSize(24, 24), 1.0).toImage();
}

} // namespace

class TestIcons : public QObject
{
    Q_OBJECT

private slots:
    void cleanup() { QApplication::setPalette(lightPalette()); }
    void both_sets_have_the_same_names();
    void every_icon_is_clear_in_its_theme_data();
    void every_icon_is_clear_in_its_theme();
    void an_icon_follows_the_theme();
    void a_picture_in_a_label_follows_the_theme();
    void a_disabled_icon_can_still_be_seen();
    void an_unknown_name_gives_no_icon();
};

void TestIcons::both_sets_have_the_same_names()
{
    QVERIFY(!names(QStringLiteral("light")).isEmpty());
    QCOMPARE(names(QStringLiteral("light")), names(QStringLiteral("dark")));
}

void TestIcons::every_icon_is_clear_in_its_theme_data()
{
    QTest::addColumn<QString>("file");
    QTest::addColumn<bool>("dark");
    for (const bool dark : {false, true}) {
        const QString set = dark ? QStringLiteral("dark") : QStringLiteral("light");
        for (const QString& name : names(set)) {
            QTest::newRow(qPrintable(set + QLatin1Char(' ') + name))
                << QStringLiteral(":/art/icons-") + set + QLatin1Char('/') + name << dark;
        }
    }
}

void TestIcons::every_icon_is_clear_in_its_theme()
{
    QFETCH(QString, file);
    QFETCH(bool, dark);
    QSvgRenderer renderer(file);
    QVERIFY(renderer.isValid());
    QImage image(testSize, testSize, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    renderer.render(&painter);
    painter.end();
    const QList<QColor> grounds = backgrounds(dark);
    QRect drawn;
    QRect clear;
    int drawnPixels = 0;
    int clearPixels = 0;
    for (int y = 0; y < testSize; ++y) {
        for (int x = 0; x < testSize; ++x) {
            const QColor pixel = image.pixelColor(x, y);
            if (pixel.alpha() < 200) {
                continue;
            }
            ++drawnPixels;
            drawn |= QRect(x, y, 1, 1);
            bool isClear = true;
            for (const QColor& ground : grounds) {
                isClear = isClear && contrast(pixel, ground) >= 3.0;
            }
            if (isClear) {
                ++clearPixels;
                clear |= QRect(x, y, 1, 1);
            }
        }
    }
    QVERIFY(drawnPixels > 0);
    // The clear lines and surfaces span the drawing, and are enough of it to be seen.
    QVERIFY2(clear.width() >= drawn.width() * 0.6 && clear.height() >= drawn.height() * 0.6,
             "the clear part is too small");
    QVERIFY2(clearPixels >= drawnPixels * 0.12, "too little of it is clear");
}

void TestIcons::an_icon_follows_the_theme()
{
    const QIcon icon = artIcon(QStringLiteral("filter-all"));
    QApplication::setPalette(lightPalette());
    const QImage light = icon.pixmap(QSize(24, 24), 1.0).toImage();
    QApplication::setPalette(darkPalette());
    const QImage dark = icon.pixmap(QSize(24, 24), 1.0).toImage();
    QVERIFY(light != dark);
    QVERIFY(light.pixelColor(12, 12).lightness() < 100);
    QVERIFY(dark.pixelColor(12, 12).lightness() > 150);
    QApplication::setPalette(lightPalette());
    QCOMPARE(icon.pixmap(QSize(24, 24), 1.0).toImage(), light);
    const QPixmap sharp = icon.pixmap(QSize(24, 24), 2.0);
    QCOMPARE(sharp.size(), QSize(48, 48));
    QCOMPARE(sharp.devicePixelRatio(), 2.0);
}

void TestIcons::a_picture_in_a_label_follows_the_theme()
{
    QApplication::setPalette(lightPalette());
    IconLabel label;
    label.setIcon(artIcon(QStringLiteral("filter-all")), 24);
    label.show();
    const QImage light = label.pixmap().toImage();
    QApplication::setPalette(darkPalette());
    QTRY_VERIFY(label.pixmap().toImage() != light);
}

void TestIcons::a_disabled_icon_can_still_be_seen()
{
    for (const bool dark : {false, true}) {
        QApplication::setPalette(dark ? darkPalette() : lightPalette());
        for (const char* name : {"filter-all", "filter-same", "folder-minor", "folder-select-all", "folder-swap"}) {
            const QImage picture =
                artIcon(QLatin1String(name)).pixmap(QSize(24, 24), 1.0, QIcon::Disabled).toImage();
            const QColor ground = QApplication::palette().color(QPalette::Window);
            double best = 1;
            for (int y = 0; y < picture.height(); ++y) {
                for (int x = 0; x < picture.width(); ++x) {
                    const QColor pixel = picture.pixelColor(x, y);
                    const auto mixed = [&](int own, int under) {
                        return (own * pixel.alpha() + under * (255 - pixel.alpha())) / 255;
                    };
                    best = std::max(best, contrast(QColor(mixed(pixel.red(), ground.red()),
                                                          mixed(pixel.green(), ground.green()),
                                                          mixed(pixel.blue(), ground.blue())),
                                                   ground));
                }
            }
            QVERIFY2(best >= 1.5, qPrintable(QStringLiteral("%1 %2 %3").arg(QLatin1String(name)).arg(dark).arg(best)));
        }
    }
}

void TestIcons::an_unknown_name_gives_no_icon()
{
    QVERIFY(artIcon({}).isNull());
    QVERIFY(artIcon(QStringLiteral("no-such-icon")).isNull());
    QVERIFY(pictureOf(QStringLiteral("no-such-icon")).isNull());
}

QTEST_MAIN(TestIcons)
#include "test_icons.moc"
