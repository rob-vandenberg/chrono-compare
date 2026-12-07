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

#include "formats/grammar.h"
#include "text/grammar_syntax_source.h"

#include <QTimer>

#include <atomic>

// --- Version ------------------------------------------------------------
// syntax_refresher.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

// Keeps the grammar states of a document without a comparison up to date, on
// another thread, after it was read and after edits.
class SyntaxRefresher : public QObject
{
    Q_OBJECT

public:
    // The document and the source outlive the refresher.
    SyntaxRefresher(TextDocument& document, GrammarSyntaxSource& source, QObject* parent = nullptr);
    ~SyntaxRefresher() override;

    void setGrammar(const Grammar& grammar);

private:
    void refresh();
    void stop();

    TextDocument& m_document;
    GrammarSyntaxSource& m_source;
    std::shared_ptr<const GrammarClassifier> m_classifier;
    QTimer m_timer;
    std::shared_ptr<std::atomic_bool> m_stop;
    int m_revision = 0;
};

} // namespace chrono_compare
