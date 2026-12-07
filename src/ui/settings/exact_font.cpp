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

#include "settings/exact_font.h"

#include <QApplication>
#include <QFile>
#include <QFontDatabase>
#include <QFontDialog>
#include <QFontInfo>
#include <QHash>
#include <QListView>
#include <QRegularExpression>
#include <QSet>
#include <QWidget>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <vector>

// --- Version ------------------------------------------------------------
// exact_font.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Initial release
namespace chrono_compare {

namespace {

constexpr qsizetype headerSize = 12;
constexpr qsizetype recordSize = 16;
constexpr qsizetype unitsPlace = 18; // in the table "head"
constexpr int smallestUnits = 16;
constexpr int largestUnits = 16384;
// What a size may be beside its exact one; a hundredth of a pixel cannot be seen.
constexpr double closeEnough = 0.01;

struct Copy
{
    QString family{}; // it is a copy of
    double factor = 1.0;
    QList<int> ids{};
    int lastAsked = 0; // the scale it was asked for at, counted
};

QHash<QString, Copy>& copies()
{
    static QHash<QString, Copy> all;
    return all;
}

int& timesScaled()
{
    static int times = 0;
    return times;
}

QStringList filesOf(const QString& family)
{
    if (family == QLatin1String("Noto Sans")) {
        return {QStringLiteral(":/fonts/NotoSans-Regular.ttf"), QStringLiteral(":/fonts/NotoSans-Bold.ttf")};
    }
    if (family == QLatin1String("Noto Sans Mono")) {
        return {QStringLiteral(":/fonts/NotoSansMono-Regular.ttf")};
    }
    return {};
}

// Also one that was let go, which the list of fonts may still hold.
bool isCopyName(const QString& name)
{
    static const QRegularExpression copy(QStringLiteral("^Noto Sans( Mono)? \\d+u\\b"));
    return copy.match(name).hasMatch();
}

QString copyOf(const QString& family, double factor)
{
    const QStringList files = filesOf(family);
    QString name;
    Copy copy{.family = family, .lastAsked = timesScaled()};
    for (const QString& path : files) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return {};
        }
        const QByteArray content = file.readAll();
        const int own = unitsOfFont(content);
        const int units = static_cast<int>(std::lround(own / factor));
        if (own == 0) {
            return {};
        }
        if (name.isEmpty()) {
            name = QStringLiteral("%1 %2u").arg(family).arg(units);
            copy.factor = static_cast<double>(own) / units;
            if (const auto known = copies().find(name); known != copies().end()) {
                known->lastAsked = timesScaled();
                return name;
            }
        }
        const int id = QFontDatabase::addApplicationFontFromData(fontWithUnits(content, units, name));
        if (id < 0) {
            return {};
        }
        copy.ids.append(id);
    }
    if (!name.isEmpty()) {
        copies().insert(name, copy);
    }
    return name;
}

struct Table
{
    QByteArray tag;
    QByteArray content;
};

std::vector<Table> tablesOf(const QByteArray& file)
{
    std::vector<Table> tables;
    if (file.size() < headerSize) {
        return tables;
    }
    const auto count = qFromBigEndian<quint16>(file.constData() + 4);
    for (int index = 0; index < count; ++index) {
        const qsizetype place = headerSize + index * recordSize;
        if (place + recordSize > file.size()) {
            return {};
        }
        const qint64 offset = qFromBigEndian<quint32>(file.constData() + place + 8);
        const qint64 length = qFromBigEndian<quint32>(file.constData() + place + 12);
        if (offset + length > file.size()) {
            return {};
        }
        tables.push_back({file.mid(place, 4), file.mid(offset, length)});
    }
    return tables;
}

void append16(QByteArray& to, quint16 value)
{
    const quint16 big = qToBigEndian(value);
    to.append(reinterpret_cast<const char*>(&big), sizeof big);
}

void append32(QByteArray& to, quint32 value)
{
    const quint32 big = qToBigEndian(value);
    to.append(reinterpret_cast<const char*>(&big), sizeof big);
}

QByteArray utf16(const QString& text)
{
    QByteArray bytes;
    for (const QChar character : text) {
        append16(bytes, character.unicode());
    }
    return bytes;
}

// The names of the font: its family, its style, and both together.
QByteArray nameTable(const QString& family, bool bold)
{
    const QString style = bold ? QStringLiteral("Bold") : QStringLiteral("Regular");
    QString together = family + QLatin1Char('-') + style;
    together.remove(QLatin1Char(' '));
    const std::vector<std::pair<quint16, QByteArray>> names{{1, utf16(family)},
                                                            {2, utf16(style)},
                                                            {3, utf16(together)},
                                                            {4, utf16(family + QLatin1Char(' ') + style)},
                                                            {6, utf16(together)}};
    QByteArray table;
    append16(table, 0);
    append16(table, static_cast<quint16>(names.size()));
    append16(table, static_cast<quint16>(6 + 12 * names.size()));
    QByteArray texts;
    for (const auto& [id, text] : names) {
        for (const quint16 part : {quint16(3), quint16(1), quint16(0x409), id, quint16(text.size()),
                                   quint16(texts.size())}) {
            append16(table, part);
        }
        texts.append(text);
    }
    return table + texts;
}

} // namespace

int unitsOfFont(const QByteArray& file)
{
    for (const Table& table : tablesOf(file)) {
        if (table.tag == "head" && table.content.size() >= unitsPlace + 2) {
            return qFromBigEndian<quint16>(table.content.constData() + unitsPlace);
        }
    }
    return 0;
}

QByteArray fontWithUnits(const QByteArray& file, int units, const QString& family)
{
    std::vector<Table> tables = tablesOf(file);
    const int own = unitsOfFont(file);
    if (own == 0 || units < smallestUnits || units > largestUnits) {
        return {};
    }
    constexpr qsizetype macStylePlace = 44;
    bool bold = false;
    std::erase_if(tables, [](const Table& table) { return table.tag == "DSIG"; });
    for (Table& table : tables) {
        if (table.tag == "head") {
            bold = table.content.size() > macStylePlace + 1 && (table.content.at(macStylePlace + 1) & 1) != 0;
            qToBigEndian<quint16>(static_cast<quint16>(units), table.content.data() + unitsPlace);
        }
    }
    for (Table& table : tables) {
        if (table.tag == "name") {
            table.content = nameTable(family, bold);
        }
    }
    QByteArray result = file.left(4);
    append16(result, static_cast<quint16>(tables.size()));
    result.append(file.mid(6, 6)); // what only speeds up looking for a table
    qsizetype place = headerSize + recordSize * static_cast<qsizetype>(tables.size());
    QByteArray contents;
    for (const Table& table : tables) {
        result.append(table.tag);
        append32(result, 0); // a sum nothing looks at
        append32(result, static_cast<quint32>(place));
        append32(result, static_cast<quint32>(table.content.size()));
        contents.append(table.content);
        while (contents.size() % 4 != 0) {
            contents.append('\0');
        }
        place = headerSize + recordSize * static_cast<qsizetype>(tables.size()) + contents.size();
    }
    return result + contents;
}

QFont plainFont(const QFont& font)
{
    const auto copy = copies().constFind(font.family());
    if (copy == copies().constEnd()) {
        return font;
    }
    QFont plain = font;
    plain.setFamily(copy->family);
    return plain;
}

double exactPixelSize(const QFont& font)
{
    const auto copy = copies().constFind(font.family());
    return QFontInfo(font).pixelSize() * (copy == copies().constEnd() ? 1.0 : copy->factor);
}

QFont exactFont(const QFont& font, double pixels)
{
    const QFont plain = plainFont(font);
    const int whole = std::max(1, static_cast<int>(std::lround(pixels)));
    const double factor = pixels / whole;
    QFont exact = plain;
    if (std::abs(pixels - whole) > closeEnough && !filesOf(plain.family()).isEmpty()) {
        if (const QString copy = copyOf(plain.family(), factor); !copy.isEmpty()) {
            exact.setFamily(copy);
        }
    }
    // In points, as every font of the program: a font in pixels has no size in points to work with.
    const double pixelsOfPoint = exact.pointSizeF() > 0 ? QFontMetricsF(exact).fontDpi() / 72.0 : 0;
    if (pixelsOfPoint > 0) {
        exact.setPointSizeF(whole / pixelsOfPoint);
    } else {
        exact.setPixelSize(whole);
    }
    return exact;
}

void hideExactFonts(QFontDialog& dialog)
{
    auto* list = dialog.findChild<QListView*>();
    if (list == nullptr || list->model() == nullptr) {
        return;
    }
    const auto hide = [list] {
        for (int row = 0; row < list->model()->rowCount(); ++row) {
            list->setRowHidden(row, isCopyName(list->model()->index(row, 0).data().toString()));
        }
    };
    hide();
    QObject::connect(list->model(), &QAbstractItemModel::modelReset, list, hide);
}

std::optional<QFont> chooseFont(QWidget* parent, const QFont& font, const QString& title, bool monospaced)
{
    QFontDialog dialog(font, parent);
    dialog.setWindowTitle(title);
    dialog.setOption(QFontDialog::MonospacedFonts, monospaced);
    hideExactFonts(dialog);
    return dialog.exec() == QDialog::Accepted ? std::optional<QFont>(dialog.selectedFont()) : std::nullopt;
}

void startNewExactFonts()
{
    ++timesScaled();
}

void forgetUnusedExactFonts()
{
    QSet<QString> used{QApplication::font().family()};
    const QWidgetList widgets = QApplication::allWidgets();
    for (const QWidget* widget : widgets) {
        used.insert(widget->font().family());
    }
    for (auto copy = copies().begin(); copy != copies().end();) {
        if (copy->lastAsked == timesScaled() || used.contains(copy.key())) {
            ++copy;
            continue;
        }
        for (const int id : std::as_const(copy->ids)) {
            QFontDatabase::removeApplicationFont(id);
        }
        copy = copies().erase(copy);
    }
}

} // namespace chrono_compare
