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

#include "compare/compare_control.h"
#include "compare/text_comparison.h"
#include "formats/file_format.h"
#include "formats/grammar_classifier.h"
#include "textcompare/text_session_settings.h"

#include <memory>
#include <optional>

// --- Version ------------------------------------------------------------
// text_compare_rules.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Each text of a merge by its own format
// v0.0.12: Initial release

namespace chrono_compare {

// The text of one side with all the comparison needs to know of it. It never
// changes after it is made; copying it is cheap.
struct AnalyzedText
{
    ComparedText text{};
    // At the start of each line; none when the format has no grammar.
    std::shared_ptr<const std::vector<GrammarState>> states{};
    std::shared_ptr<const std::vector<QList<ElementRange>>> ranges{};
};

struct AnalyzedEdit
{
    AnalyzedText text{};
    LineEdit edit{}; // with the lines whose grammar elements the edit changed
};

// The rules of a session together with the file formats of its sides, made
// ready for use. Safe from several threads at once.
class TextCompareRules
{
public:
    TextCompareRules(const TextSessionSettings& settings, const FileFormat& left, const FileFormat& right);
    // More than two texts, such as those of a merge; they are numbered in this order.
    TextCompareRules(const TextSessionSettings& settings, const QList<FileFormat>& formats);

    // Without constraints.
    const TextCompareSettings& settings() const { return m_settings; }
    const std::shared_ptr<const GrammarClassifier>& classifier(CompareSide side) const
    {
        return sideOf(side).classifier;
    }
    bool linesAreIndependent() const { return m_linesAreIndependent; }

    const std::shared_ptr<const GrammarClassifier>& classifier(int side) const
    {
        return m_sides[size_t(side)].classifier;
    }

    // All nothing when stopped.
    std::optional<AnalyzedText> analyze(ComparedText text, CompareSide side, const CompareControl& control) const;
    std::optional<AnalyzedText> analyze(ComparedText text, int side, const CompareControl& control) const;
    std::optional<AnalyzedEdit> analyzeEdit(const AnalyzedText& before, ComparedText text, const LineEdit& edit,
                                            const CompareControl& control) const;

private:
    struct Side
    {
        std::shared_ptr<const GrammarClassifier> classifier;
        std::vector<int> numbers; // of the elements of the classifier, in the settings
        FormatLineWeigher weigher;
    };

    const Side& sideOf(CompareSide side) const { return m_sides[side == CompareSide::Left ? 0 : 1]; }
    bool hasElements(const Side& side) const { return !side.classifier->isEmpty() || !m_unimportant.empty(); }
    QList<ElementRange> rangesOf(const QString& line, const Side& side, GrammarState& state, bool isFirstLine) const;
    void coverUnimportant(const QString& line, QList<ElementRange>& ranges) const;

    TextCompareSettings m_settings;
    std::vector<Side> m_sides;
    std::vector<GrammarTextFinder> m_unimportant;
    bool m_linesAreIndependent = false;
};

// Two edits of one side, the second one after the first, as a single one.
LineEdit combinedEdit(const LineEdit& first, const LineEdit& second);

} // namespace chrono_compare
