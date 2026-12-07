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

#include "patch/patch_parser.h"

#include <QRegularExpression>

// --- Version ------------------------------------------------------------
// patch_parser.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

namespace {

using Kind = PatchLine::Kind;

// A name behind "--- " and its like, without the time behind it.
QString nameOf(const QString& line)
{
    QString name = line.mid(4);
    if (const qsizetype tab = name.indexOf(QLatin1Char('\t')); tab >= 0) {
        name.truncate(tab);
    } else {
        static const QRegularExpression time(QStringLiteral("\\s+\\d{4}-\\d\\d-\\d\\d \\d\\d:\\d\\d.*$"));
        name.remove(time);
    }
    name = name.trimmed();
    if (name.size() >= 2 && name.startsWith(QLatin1Char('"')) && name.endsWith(QLatin1Char('"'))) {
        name = name.mid(1, name.size() - 2);
    }
    return name;
}

int numberFrom(const QRegularExpressionMatch& match, int group, int standard)
{
    bool ok = false;
    const int number = match.captured(group).toInt(&ok);
    return ok ? number : standard;
}

class PatchReader
{
public:
    explicit PatchReader(const QStringList& lines)
        : m_lines(lines)
    {
    }

    QList<PatchFile> run()
    {
        while (m_at < m_lines.size()) {
            readNext();
        }
        // Renamed, binary and unchanged files have nothing to show.
        m_files.removeIf([](const PatchFile& file) { return file.hunks.isEmpty(); });
        return m_files;
    }

private:
    QString line(qsizetype ahead = 0) const { return m_lines.value(m_at + ahead); }

    PatchFile& file()
    {
        if (m_files.isEmpty()) {
            m_files.append(PatchFile());
        }
        return m_files.last();
    }

    void startFile(const QString& oldName, const QString& newName)
    {
        // A header without a hunk yet, such as "diff -r a b", belongs to the same file.
        if (!m_files.isEmpty() && m_files.last().hunks.isEmpty()) {
            m_files.last() = {oldName, newName, {}};
        } else {
            m_files.append({oldName, newName, {}});
        }
    }

    void readNext()
    {
        static const QRegularExpression unified(QStringLiteral("^@@ -(\\d+)(?:,(\\d+))? \\+(\\d+)(?:,(\\d+))? @@"));
        static const QRegularExpression normal(QStringLiteral("^(\\d+)(?:,(\\d+))?([acd])(\\d+)(?:,(\\d+))?$"));
        static const QRegularExpression contextOld(QStringLiteral("^\\*\\*\\* (\\d+)(?:,(\\d+))? \\*\\*\\*\\*$"));
        const QString now = line();
        if (now.startsWith(QLatin1String("--- ")) && line(1).startsWith(QLatin1String("+++ "))) {
            startFile(nameOf(now), nameOf(line(1)));
            m_at += 2;
        } else if (const auto match = contextOld.match(now); match.hasMatch()) {
            readContext(match);
        } else if (now.startsWith(QLatin1String("*** ")) && line(1).startsWith(QLatin1String("--- "))) {
            startFile(nameOf(now), nameOf(line(1)));
            m_at += 2;
        } else if (const auto hunk = unified.match(now); hunk.hasMatch()) {
            readUnified(hunk);
        } else if (const auto change = normal.match(now); change.hasMatch()) {
            readNormal(change);
        } else if (now.startsWith(QLatin1String("diff "))) {
            const QStringList words = now.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            startFile(words.size() > 2 ? words.at(words.size() - 2) : QString(), words.last());
            ++m_at;
        } else if (now.startsWith(QLatin1String("Index: "))) {
            startFile(now.mid(7).trimmed(), now.mid(7).trimmed());
            ++m_at;
        } else {
            ++m_at;
        }
    }

    void readUnified(const QRegularExpressionMatch& match)
    {
        PatchHunk hunk{numberFrom(match, 1, 1), numberFrom(match, 3, 1), {}};
        int oldLeft = match.captured(2).isEmpty() ? 1 : numberFrom(match, 2, 0);
        int newLeft = match.captured(4).isEmpty() ? 1 : numberFrom(match, 4, 0);
        // Where there are no lines, the number is that of the line before.
        hunk.oldStart += oldLeft == 0 ? 1 : 0;
        hunk.newStart += newLeft == 0 ? 1 : 0;
        ++m_at;
        for (; m_at < m_lines.size() && (oldLeft > 0 || newLeft > 0); ++m_at) {
            const QString now = line();
            const QChar sign = now.isEmpty() ? QLatin1Char(' ') : now.front();
            if (sign == QLatin1Char('\\')) {
                continue;
            }
            if (sign == QLatin1Char('-') && oldLeft > 0) {
                hunk.lines.append({Kind::Removed, now.mid(1)});
                --oldLeft;
            } else if (sign == QLatin1Char('+') && newLeft > 0) {
                hunk.lines.append({Kind::Added, now.mid(1)});
                --newLeft;
            } else if (sign == QLatin1Char(' ') && oldLeft > 0 && newLeft > 0) {
                hunk.lines.append({Kind::Same, now.mid(1)});
                --oldLeft;
                --newLeft;
            } else {
                break;
            }
        }
        addHunk(hunk);
    }

    void addHunk(const PatchHunk& hunk)
    {
        if (!hunk.lines.isEmpty()) {
            file().hunks.append(hunk);
        }
    }

    // The lines of one half of a context hunk: the sign and the text.
    QList<std::pair<QChar, QString>> contextHalf(int count)
    {
        QList<std::pair<QChar, QString>> half;
        for (; m_at < m_lines.size() && half.size() < count; ++m_at) {
            const QString now = line();
            if (now.startsWith(QLatin1Char('\\'))) {
                continue;
            }
            const QChar sign = now.isEmpty() ? QLatin1Char(' ') : now.front();
            const bool fits = now.isEmpty() || (now.size() >= 2 && now.at(1) == QLatin1Char(' '))
                || (now.size() == 1 && sign == QLatin1Char(' '));
            if (!fits || !QStringLiteral(" -+!").contains(sign)) {
                break;
            }
            half.append({sign, now.mid(2)});
        }
        return half;
    }

    static int countOf(const QRegularExpressionMatch& match)
    {
        const int start = numberFrom(match, 1, 1);
        return match.captured(2).isEmpty() ? (start == 0 ? 0 : 1) : numberFrom(match, 2, start) - start + 1;
    }

    void readContext(const QRegularExpressionMatch& oldMatch)
    {
        static const QRegularExpression contextNew(QStringLiteral("^--- (\\d+)(?:,(\\d+))? ----$"));
        PatchHunk hunk{numberFrom(oldMatch, 1, 1), 1, {}};
        ++m_at;
        const bool oldIsLeftOut = contextNew.match(line()).hasMatch();
        const QList<std::pair<QChar, QString>> before = contextHalf(oldIsLeftOut ? 0 : countOf(oldMatch));
        while (line().startsWith(QLatin1Char('\\'))) {
            ++m_at;
        }
        const QRegularExpressionMatch newMatch = contextNew.match(line());
        if (!newMatch.hasMatch()) {
            return;
        }
        hunk.newStart = numberFrom(newMatch, 1, 1);
        ++m_at;
        const QList<std::pair<QChar, QString>> after
            = m_at < m_lines.size() && !line().startsWith(QLatin1Char('*')) ? contextHalf(countOf(newMatch))
                                                                            : QList<std::pair<QChar, QString>>();
        // A half without changes is left out; the other one has its lines.
        qsizetype i = 0;
        qsizetype j = 0;
        while (i < before.size() || j < after.size()) {
            if (i < before.size() && before.at(i).first != QLatin1Char(' ')) {
                hunk.lines.append({Kind::Removed, before.at(i++).second});
            } else if (j < after.size() && after.at(j).first != QLatin1Char(' ')) {
                hunk.lines.append({Kind::Added, after.at(j++).second});
            } else {
                hunk.lines.append({Kind::Same, i < before.size() ? before.at(i).second : after.at(j).second});
                i += i < before.size() ? 1 : 0;
                j += j < after.size() ? 1 : 0;
            }
        }
        addHunk(hunk);
    }

    void readNormal(const QRegularExpressionMatch& match)
    {
        const QChar command = match.captured(3).front();
        PatchHunk hunk{numberFrom(match, 1, 1), numberFrom(match, 4, 1), {}};
        // Where there are no lines, the number is that of the line before.
        hunk.oldStart += command == QLatin1Char('a') ? 1 : 0;
        hunk.newStart += command == QLatin1Char('d') ? 1 : 0;
        ++m_at;
        for (; m_at < m_lines.size(); ++m_at) {
            const QString now = line();
            if (now.startsWith(QLatin1String("< ")) || now == QLatin1String("<")) {
                hunk.lines.append({Kind::Removed, now.mid(2)});
            } else if (now.startsWith(QLatin1String("> ")) || now == QLatin1String(">")) {
                hunk.lines.append({Kind::Added, now.mid(2)});
            } else if (now != QLatin1String("---") && !now.startsWith(QLatin1Char('\\'))) {
                break;
            }
        }
        addHunk(hunk);
    }

    const QStringList& m_lines;
    qsizetype m_at = 0;
    QList<PatchFile> m_files;
};

} // namespace

QList<PatchFile> parsePatch(const QStringList& lines)
{
    return PatchReader(lines).run();
}

PatchSides patchSides(const PatchFile& file)
{
    PatchSides sides;
    int oldEnd = 1; // the line behind what was shown so far
    int newEnd = 1;
    for (const PatchHunk& hunk : file.hunks) {
        const int hidden = std::max(hunk.oldStart - oldEnd, hunk.newStart - newEnd);
        sides.gaps.append({int(sides.left.size()), int(sides.right.size()), std::max(0, hidden)});
        int oldLine = hunk.oldStart;
        int newLine = hunk.newStart;
        for (const PatchLine& line : hunk.lines) {
            if (line.kind == Kind::Same) {
                sides.sameLines.append({int(sides.left.size()), int(sides.right.size())});
            }
            if (line.kind != Kind::Added) {
                sides.left.append(line.text);
                sides.leftNumbers.append(oldLine++);
            }
            if (line.kind != Kind::Removed) {
                sides.right.append(line.text);
                sides.rightNumbers.append(newLine++);
            }
        }
        oldEnd = oldLine;
        newEnd = newLine;
    }
    return sides;
}

} // namespace chrono_compare
