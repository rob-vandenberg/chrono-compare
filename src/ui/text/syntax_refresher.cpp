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

#include "text/syntax_refresher.h"

#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>

// --- Version ------------------------------------------------------------
// syntax_refresher.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

namespace {

constexpr int quietMilliseconds = 300;
constexpr int linesPerCheck = 512;

using States = std::shared_ptr<const std::vector<GrammarState>>;

States statesOf(const QStringList& lines, const GrammarClassifier& classifier, const std::atomic_bool& stopped)
{
    std::vector<GrammarState> states;
    states.reserve(size_t(lines.size()) + 1);
    GrammarState state;
    for (qsizetype line = 0; line < lines.size(); ++line) {
        if (line % linesPerCheck == 0 && stopped.load()) {
            return nullptr;
        }
        states.push_back(state);
        state = classifier.classify(lines.at(line), state, line == 0).next;
    }
    states.push_back(state);
    return std::make_shared<const std::vector<GrammarState>>(std::move(states));
}

} // namespace

SyntaxRefresher::SyntaxRefresher(TextDocument& document, GrammarSyntaxSource& source, QObject* parent)
    : QObject(parent)
    , m_document(document)
    , m_source(source)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &SyntaxRefresher::refresh);
    connect(&document, &TextDocument::changed, this, [this] {
        ++m_revision;
        m_timer.start(quietMilliseconds);
    });
    connect(&document, &TextDocument::contentReset, this, [this] {
        ++m_revision;
        m_timer.start(0);
    });
}

SyntaxRefresher::~SyntaxRefresher()
{
    stop();
}

void SyntaxRefresher::stop()
{
    if (m_stop) {
        m_stop->store(true);
    }
}

void SyntaxRefresher::setGrammar(const Grammar& grammar)
{
    if (m_classifier && m_classifier->grammar() == grammar) {
        return;
    }
    m_classifier = std::make_shared<const GrammarClassifier>(grammar);
    ++m_revision;
    m_timer.start(0);
}

void SyntaxRefresher::refresh()
{
    stop();
    if (!m_classifier || m_classifier->isEmpty()) {
        m_source.setStates(nullptr, nullptr);
        return;
    }
    QStringList lines;
    lines.reserve(m_document.lineCount());
    for (int line = 0; line < m_document.lineCount(); ++line) {
        lines.append(m_document.line(line));
    }
    m_stop = std::make_shared<std::atomic_bool>(false);
    auto* watcher = new QFutureWatcher<States>(this);
    connect(watcher, &QFutureWatcher<States>::finished, this,
            [this, watcher, revision = m_revision, classifier = m_classifier] {
                watcher->deleteLater();
                if (const States states = watcher->result(); states && revision == m_revision) {
                    m_source.setStates(classifier, states);
                }
            });
    watcher->setFuture(QtConcurrent::run([lines, classifier = m_classifier, stopped = m_stop] {
        return statesOf(lines, *classifier, *stopped);
    }));
}

} // namespace chrono_compare
