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

#include "formats/grammar_classifier.h"
#include "text/text_decorations.h"
#include "textdocument/text_document.h"

#include <memory>
#include <vector>

// --- Version ------------------------------------------------------------
// grammar_syntax_source.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

// Gives a pane the grammar elements of its lines from states made on another
// thread. Between an edit and the new states it follows the edit by itself.
class GrammarSyntaxSource : public SyntaxSource
{
    Q_OBJECT

public:
    explicit GrammarSyntaxSource(TextDocument& document, QObject* parent = nullptr);

    // The states at the start of each line; null when there is no grammar.
    void setStates(std::shared_ptr<const GrammarClassifier> classifier,
                   std::shared_ptr<const std::vector<GrammarState>> states);

    QList<SyntaxRun> runs(int line) const override;
    QString elementName(int line, int column) const override;

private:
    ClassifiedLine classified(int line) const;
    void follow(const TextChange& change);

    TextDocument& m_document;
    std::shared_ptr<const GrammarClassifier> m_classifier;
    std::vector<int> m_numbers; // of the elements of the classifier
    std::shared_ptr<const std::vector<GrammarState>> m_shared;
    std::vector<GrammarState> m_own; // once edited
};

} // namespace chrono_compare
