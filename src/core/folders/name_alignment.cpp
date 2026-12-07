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

#include "name_alignment.h"

#include "wildcard_pattern.h"

#include <QHash>
#include <QRegularExpression>

#include <functional>

// --- Version ------------------------------------------------------------
// name_alignment.cpp 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

using Entries = std::vector<FolderEntry>;
using Positions = std::vector<int>;
using Key = std::function<QString(const FolderEntry &)>;

Positions positions(const Entries *entries, bool folders)
{
    Positions result;
    for (std::size_t i = 0; entries && i < entries->size(); ++i) {
        if ((*entries)[i].isFolder() == folders)
            result.push_back(static_cast<int>(i));
    }
    return result;
}

QString folderOf(const FolderEntry &entry, const AlignmentInput &input)
{
    return input.flat ? QString::fromUtf8(entry.flatFolder) : input.folder;
}

QString withoutExtension(const QString &name)
{
    const qsizetype period = name.lastIndexOf(QLatin1Char('.'));
    return period > 0 ? name.first(period) : name;
}

// Pairs the items of two sides and takes them out of the lists of what is left.
class Pairing
{
public:
    Pairing(const Entries &first, const Entries &second, Positions firstLeft, Positions secondLeft)
        : first_(first)
        , second_(second)
        , firstLeft_(std::move(firstLeft))
        , secondLeft_(std::move(secondLeft))
    {
    }

    void byKey(const Key &key)
    {
        if (firstLeft_.empty() || secondLeft_.empty())
            return;
        QHash<QString, QList<int>> wanted;
        for (const int at : secondLeft_)
            wanted[key(second_[static_cast<std::size_t>(at)])].append(at);
        take([&](int at) {
            const auto found = wanted.find(key(first_[static_cast<std::size_t>(at)]));
            return found == wanted.end() || found->isEmpty() ? -1 : found->takeFirst();
        });
    }

    void byOverride(const AlignmentOverride &item, const AlignmentInput &input)
    {
        if (firstLeft_.empty() || secondLeft_.empty())
            return;
        QHash<QString, QList<int>> byName;
        for (const int at : secondLeft_)
            byName[second_[static_cast<std::size_t>(at)].name.toCaseFolded()].append(at);
        const WildcardPattern left(item.left, WildcardPattern::Style::Plain);
        const WildcardPattern right(item.right, WildcardPattern::Style::Plain);
        QString replacement = item.right;
        static const QRegularExpression dollarReference(QStringLiteral("\\$(\\d)"));
        replacement.replace(dollarReference, QStringLiteral("\\\\1"));
        const QRegularExpression expression(item.left, QRegularExpression::CaseInsensitiveOption);
        const QString onlyIn = item.onlyInFolder == QLatin1String(".") ? QString() : item.onlyInFolder;

        const auto unused = [this](int at) { return !secondUsed_.contains(at); };
        take([&](int at) {
            const FolderEntry &entry = first_[static_cast<std::size_t>(at)];
            if (!item.onlyInFolder.isEmpty() && folderOf(entry, input) != onlyIn)
                return -1;
            QString wanted;
            if (item.regularExpression) {
                if (!expression.isValid() || !expression.match(entry.name).hasMatch())
                    return -1;
                wanted = entry.name;
                wanted.replace(expression, replacement);
            } else {
                QStringList captured;
                if (!left.capture(entry.name, &captured))
                    return -1;
                const WildcardPattern target(right.filledIn(captured), WildcardPattern::Style::Plain);
                // Without a wildcard that stayed, the name itself is known and is looked up.
                const QString name = literal(right.filledIn(captured));
                if (name.isNull()) {
                    for (const int other : secondLeft_) {
                        if (unused(other) && target.matches(second_[static_cast<std::size_t>(other)].name))
                            return other;
                    }
                    return -1;
                }
                wanted = name;
            }
            int loose = -1;
            const QList<int> candidates = byName.value(wanted.toCaseFolded());
            for (const int other : candidates) {
                if (!unused(other))
                    continue;
                if (second_[static_cast<std::size_t>(other)].name == wanted)
                    return other;
                if (loose < 0)
                    loose = other;
            }
            return loose;
        });
    }

    const std::vector<std::pair<int, int>> &pairs() const { return pairs_; }
    const Positions &firstLeft() const { return firstLeft_; }
    const Positions &secondLeft() const { return secondLeft_; }

private:
    // The name a pattern without wildcards stands for; nothing when it has a wildcard.
    static QString literal(const QString &pattern)
    {
        QString name(QLatin1String(""));
        for (qsizetype i = 0; i < pattern.size(); ++i) {
            const QChar character = pattern.at(i);
            if (character == QLatin1Char('[') && i + 2 < pattern.size() && pattern.at(i + 2) == QLatin1Char(']')
                && pattern.at(i + 1) != QLatin1Char('!')) {
                name += pattern.at(i + 1);
                i += 2;
            } else if (character == QLatin1Char('[') || character == QLatin1Char('*')
                       || character == QLatin1Char('?')) {
                return {};
            } else {
                name += character;
            }
        }
        return name;
    }

    void take(const std::function<int(int)> &partner)
    {
        Positions left;
        secondUsed_.clear();
        for (const int at : firstLeft_) {
            const int other = partner(at);
            if (other < 0) {
                left.push_back(at);
                continue;
            }
            pairs_.emplace_back(at, other);
            secondUsed_.insert(other, true);
        }
        firstLeft_ = std::move(left);
        std::erase_if(secondLeft_, [this](int at) { return secondUsed_.contains(at); });
    }

    const Entries &first_;
    const Entries &second_;
    Positions firstLeft_;
    Positions secondLeft_;
    QHash<int, bool> secondUsed_;
    std::vector<std::pair<int, int>> pairs_;
};

void pairByName(Pairing *pairing, const AlignmentInput &input, bool folders)
{
    const auto name = [](const FolderEntry &entry) { return entry.name; };
    const auto folded = [](const FolderEntry &entry) { return entry.name.toCaseFolded(); };
    if (input.flat) {
        // Among files of one name, the one in the same folder goes first.
        pairing->byKey([](const FolderEntry &entry) {
            return QString::fromUtf8(entry.flatFolder) + QLatin1Char('/') + entry.name;
        });
    }
    // A name that is not valid UTF-8 is shown with stand-ins; its bytes decide.
    pairing->byKey([](const FolderEntry &entry) { return QString::fromLatin1(entry.nameOnDisk()); });
    pairing->byKey(name);
    pairing->byKey(folded);
    if (input.settings.alignDifferentNormalization) {
        pairing->byKey([](const FolderEntry &entry) {
            return entry.name.normalized(QString::NormalizationForm_C).toCaseFolded();
        });
    }
    if (input.settings.alignDifferentExtensions && !folders)
        pairing->byKey([](const FolderEntry &entry) { return withoutExtension(entry.name).toCaseFolded(); });
}

void alignKind(const AlignmentInput &input, bool folders, std::vector<AlignedLine> *lines)
{
    static const Entries none;
    const auto entriesOf = [&input](Side side) -> const Entries & {
        const Entries *entries = input.entries[index(side)];
        return entries ? *entries : none;
    };
    const Entries &left = entriesOf(Side::Left);
    const Entries &right = entriesOf(Side::Right);
    const Entries &center = entriesOf(Side::Center);

    std::vector<AlignedLine> found;
    Pairing sides(left, right, positions(&left, folders), positions(&right, folders));
    for (const AlignmentOverride &item : input.overrides)
        sides.byOverride(item, input);
    pairByName(&sides, input, folders);
    for (const auto &[leftAt, rightAt] : sides.pairs())
        found.push_back({leftAt, rightAt, -1});
    for (const int at : sides.firstLeft())
        found.push_back({at, -1, -1});
    for (const int at : sides.secondLeft())
        found.push_back({-1, at, -1});

    // The ancestor belongs to the line whose left name it has, or else the right name.
    Entries lineNames;
    Positions lineAt;
    const auto addCenter = [&](Side side, Positions centerLeft) {
        lineNames.clear();
        std::vector<std::size_t> lineOf;
        for (std::size_t i = 0; i < found.size(); ++i) {
            const int at = found[i][index(side)];
            if (at >= 0 && found[i][index(Side::Center)] < 0) {
                lineNames.push_back(entriesOf(side)[static_cast<std::size_t>(at)]);
                lineOf.push_back(i);
            }
        }
        Pairing pairing(lineNames, center, positions(&lineNames, folders), std::move(centerLeft));
        pairByName(&pairing, input, folders);
        for (const auto &[line, at] : pairing.pairs())
            found[lineOf[static_cast<std::size_t>(line)]][index(Side::Center)] = at;
        return pairing.secondLeft();
    };
    if (!center.empty()) {
        const Positions left1 = addCenter(Side::Left, positions(&center, folders));
        const Positions left2 = addCenter(Side::Right, left1);
        for (const int at : left2)
            found.push_back({-1, -1, at});
    }
    lines->insert(lines->end(), found.begin(), found.end());
}

} // namespace

std::vector<AlignedLine> alignNames(const AlignmentInput &input)
{
    std::vector<AlignedLine> lines;
    alignKind(input, true, &lines);
    alignKind(input, false, &lines);
    return lines;
}

} // namespace chrono_compare::folders
