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

#include "text/grammar_syntax_source.h"

#include "text/syntax_elements.h"

// --- Version ------------------------------------------------------------
// grammar_syntax_source.cpp 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

// How far an edit is followed at once; the rest waits for the new states.
constexpr int linesFollowed = 200;

} // namespace

GrammarSyntaxSource::GrammarSyntaxSource(TextDocument& document, QObject* parent)
    : SyntaxSource(parent)
    , m_document(document)
{
    connect(&document, &TextDocument::changed, this, &GrammarSyntaxSource::follow);
    connect(&document, &TextDocument::contentReset, this, [this] { setStates(nullptr, nullptr); });
}

void GrammarSyntaxSource::setStates(std::shared_ptr<const GrammarClassifier> classifier,
                                    std::shared_ptr<const std::vector<GrammarState>> states)
{
    if (classifier != m_classifier) {
        m_numbers.clear();
        if (classifier) {
            for (const QString& name : classifier->elementNames()) {
                m_numbers.push_back(syntaxElementNumber(name));
            }
        }
    }
    m_classifier = std::move(classifier);
    m_shared = std::move(states);
    m_own.clear();
    emit changed();
}

ClassifiedLine GrammarSyntaxSource::classified(int line) const
{
    const std::vector<GrammarState>* states = m_own.empty() ? m_shared.get() : &m_own;
    if (!m_classifier || m_classifier->isEmpty() || states == nullptr || line < 0 || line >= m_document.lineCount()
        || size_t(line) >= states->size()) {
        return {};
    }
    return m_classifier->classify(m_document.line(line), (*states)[size_t(line)], line == 0);
}

QList<SyntaxRun> GrammarSyntaxSource::runs(int line) const
{
    QList<SyntaxRun> runs;
    for (const GrammarRun& run : classified(line).runs) {
        if (run.element >= 0 && size_t(run.element) < m_numbers.size()) {
            runs.append({int(run.start), int(run.length), m_numbers[size_t(run.element)]});
        }
    }
    return runs;
}

QString GrammarSyntaxSource::elementName(int line, int column) const
{
    for (const GrammarRun& run : classified(line).runs) {
        if (column >= run.start && column < run.start + run.length && run.element >= 0) {
            return m_classifier->elementNames().value(run.element);
        }
    }
    return {};
}

void GrammarSyntaxSource::follow(const TextChange& change)
{
    if (!m_classifier || m_classifier->isEmpty() || (m_own.empty() && !m_shared)) {
        return;
    }
    if (m_own.empty()) {
        m_own = *m_shared;
    }
    const auto first = size_t(change.firstLine()) + 1;
    const auto removed = size_t(change.removedLines());
    const auto inserted = size_t(change.insertedLines());
    if (first > m_own.size()) {
        return;
    }
    const auto place = m_own.begin() + std::ptrdiff_t(first);
    if (removed > inserted) {
        m_own.erase(place, place + std::ptrdiff_t(std::min(removed - inserted, m_own.size() - first)));
    } else {
        m_own.insert(place, inserted - removed, m_own[first - 1]);
    }
    const int last = std::min(change.firstLine() + int(inserted) + linesFollowed, m_document.lineCount() - 1);
    for (int line = change.firstLine(); line <= last && size_t(line) < m_own.size(); ++line) {
        const GrammarState next = classified(line).next;
        if (size_t(line) + 1 >= m_own.size()) {
            m_own.push_back(next);
        } else if (line >= change.firstLine() + int(inserted) && m_own[size_t(line) + 1] == next) {
            break;
        } else {
            m_own[size_t(line) + 1] = next;
        }
    }
    emit changed();
}

} // namespace chrono_compare
