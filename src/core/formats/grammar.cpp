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

#include "formats/grammar.h"

#include <QCoreApplication>
#include <QRegularExpression>

// --- Version ------------------------------------------------------------
// grammar.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

namespace {

class GrammarText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::GrammarText)

public:
    static QString description(const GrammarItem& item)
    {
        switch (item.kind) {
        case GrammarItemKind::Basic:
            return tr("%1=Text matching %2").arg(item.element, item.text);
        case GrammarItemKind::Delimited:
            if (item.endText.isEmpty()) {
                return tr("%1=Text from %2 to end of line").arg(item.element, item.text);
            }
            return tr("%1=Text from %2 to %3").arg(item.element, item.text, item.endText);
        case GrammarItemKind::List:
            return tr("%1=Text in list: %2").arg(item.element, item.tokens.join(QLatin1Char(',')));
        case GrammarItemKind::Columns:
            if (item.toEndOfLine) {
                return tr("%1=Columns from %2 to end of line").arg(item.element).arg(item.firstColumn);
            }
            return tr("%1=Columns from %2 to %3").arg(item.element).arg(item.firstColumn).arg(item.lastColumn);
        case GrammarItemKind::Lines:
            return tr("%1=%n line(s) from text matching %2", nullptr, item.lineCount).arg(item.element, item.text);
        }
        return {};
    }
    static QString noElement() { return tr("Enter the name of the element."); }
    static QString noText() { return tr("Enter the text to be matched."); }
    static QString noEnd() { return tr("Enter an ending delimiter, or mark \"Stop at end of line\"."); }
    static QString noTokens() { return tr("Enter at least one token."); }
    static QString badColumns() { return tr("The ending column is before the starting column."); }
    static QString badExpression(const QString& text, const QString& reason)
    {
        return tr("The regular expression \"%1\" is not valid: %2.").arg(text, reason);
    }
};

QString expressionProblem(const QString& text)
{
    const QRegularExpression expression(text);
    return expression.isValid() ? QString() : GrammarText::badExpression(text, expression.errorString());
}

} // namespace

QStringList grammarElementNames(const Grammar& grammar)
{
    QStringList names;
    for (const GrammarItem& item : grammar) {
        if (!names.contains(item.element)) {
            names.append(item.element);
        }
    }
    return names;
}

QString grammarItemDescription(const GrammarItem& item)
{
    return GrammarText::description(item);
}

QString grammarItemProblem(const GrammarItem& item)
{
    if (item.element.trimmed().isEmpty()) {
        return GrammarText::noElement();
    }
    QStringList expressions;
    switch (item.kind) {
    case GrammarItemKind::Columns:
        return !item.toEndOfLine && item.lastColumn < item.firstColumn ? GrammarText::badColumns() : QString();
    case GrammarItemKind::List:
        expressions = item.tokens;
        if (expressions.join(QString()).trimmed().isEmpty()) {
            return GrammarText::noTokens();
        }
        break;
    case GrammarItemKind::Delimited:
        if (item.endText.isEmpty() && !item.stopAtEndOfLine) {
            return GrammarText::noEnd();
        }
        expressions = {item.text, item.endText};
        break;
    case GrammarItemKind::Basic:
        expressions = {item.text};
        break;
    case GrammarItemKind::Lines:
        expressions = {item.text};
        break;
    }
    if (item.kind != GrammarItemKind::List && item.text.isEmpty()
        && !(item.kind == GrammarItemKind::Lines && item.orFirstLine)) {
        return GrammarText::noText();
    }
    if (item.regularExpression) {
        for (const QString& expression : std::as_const(expressions)) {
            if (const QString problem = expressionProblem(expression); !problem.isEmpty()) {
                return problem;
            }
        }
    }
    return {};
}

} // namespace chrono_compare
