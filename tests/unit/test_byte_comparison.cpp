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

#include "compare/byte_comparison.h"

#include <QRandomGenerator>
#include <QtTest>

#include <algorithm>
#include <cstring>

// --- Version ------------------------------------------------------------
// test_byte_comparison.cpp 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

using namespace chrono_compare;

namespace {

class MemorySource : public ByteSource
{
public:
    explicit MemorySource(const QByteArray &bytes, bool fails = false) : m_bytes(bytes), m_fails(fails) {}
    qint64 size() const override { return m_bytes.size(); }
    bool read(qint64 offset, char *buffer, qint64 length) override
    {
        if (m_fails || offset + length > m_bytes.size())
            return false;
        std::memcpy(buffer, m_bytes.constData() + offset, size_t(length));
        return true;
    }

private:
    QByteArray m_bytes;
    bool m_fails;
};

ByteComparison compared(const QByteArray &left, const QByteArray &right, ByteAlignment alignment,
                        const CompareControl &control = {})
{
    MemorySource leftSource(left);
    MemorySource rightSource(right);
    return compareBytes(leftSource, rightSource, alignment, control);
}

// A program file or picture: bytes without much repetition.
QByteArray binaryFile(qsizetype size)
{
    QRandomGenerator generator(1);
    QByteArray bytes(size, Qt::Uninitialized);
    for (char &byte : bytes)
        byte = char(generator.bounded(256));
    return bytes;
}

using Ranges = std::vector<ByteRange>;

} // namespace

class TestByteComparison : public QObject
{
    Q_OBJECT

private slots:
    void unaligned_bytes_are_compared_in_place();
    void an_insertion_in_a_small_file_is_found();
    void insertions_and_changes_in_a_large_file_are_found();
    void every_byte_is_in_one_range();
    void equal_and_empty_files();
    void an_unreadable_file_is_reported();
    void a_cancelled_comparison_stops();
};

void TestByteComparison::unaligned_bytes_are_compared_in_place()
{
    QCOMPARE(compared("abcdef", "abXXefgh", ByteAlignment::None).ranges,
             (Ranges{{0, 2, 0, 2, ByteRangeKind::Same},
                     {2, 2, 2, 2, ByteRangeKind::Different},
                     {4, 2, 4, 2, ByteRangeKind::Same},
                     {6, 0, 6, 2, ByteRangeKind::RightOnly}}));
}

void TestByteComparison::an_insertion_in_a_small_file_is_found()
{
    QCOMPARE(compared("0123456789abcdefghij", "0123456789XYabcdefghiJ", ByteAlignment::Complete).ranges,
             (Ranges{{0, 10, 0, 10, ByteRangeKind::Same},
                     {10, 0, 10, 2, ByteRangeKind::RightOnly},
                     {10, 9, 12, 9, ByteRangeKind::Same},
                     {19, 1, 21, 1, ByteRangeKind::Different}}));
}

void TestByteComparison::insertions_and_changes_in_a_large_file_are_found()
{
    const QByteArray left = binaryFile(300000);
    QByteArray right = left;
    right[250000] = char(~right[250000]);
    right.remove(150000, 1000);
    right.insert(50000, QByteArray(77, '\0'));
    for (ByteAlignment alignment : {ByteAlignment::Fast, ByteAlignment::Complete}) {
        const ByteComparison result = compared(left, right, alignment);
        QCOMPARE(result.outcome, ByteComparisonOutcome::Finished);
        QVERIFY(result.exact);
        qint64 same = 0;
        for (const ByteRange &range : result.ranges)
            same += range.kind == ByteRangeKind::Same ? range.leftLength : 0;
        QCOMPARE(same, 300000 - 1000 - 1);
    }
}

void TestByteComparison::every_byte_is_in_one_range()
{
    const QByteArray left = binaryFile(40000);
    const QByteArray right = left.mid(5000, 3000) + left.first(20000) + "0123" + left.sliced(21000);
    for (ByteAlignment alignment : {ByteAlignment::None, ByteAlignment::Fast, ByteAlignment::Complete}) {
        qint64 leftEnd = 0;
        qint64 rightEnd = 0;
        for (const ByteRange &range : compared(left, right, alignment).ranges) {
            QCOMPARE(range.leftStart, leftEnd);
            QCOMPARE(range.rightStart, rightEnd);
            leftEnd += range.leftLength;
            rightEnd += range.rightLength;
            const bool same = left.mid(range.leftStart, range.leftLength)
                              == right.mid(range.rightStart, range.rightLength);
            QCOMPARE(same, range.kind == ByteRangeKind::Same);
        }
        QCOMPARE(leftEnd, left.size());
        QCOMPARE(rightEnd, right.size());
    }
}

void TestByteComparison::equal_and_empty_files()
{
    QCOMPARE(compared("", "", ByteAlignment::Complete).ranges, Ranges());
    QCOMPARE(compared("ab", "", ByteAlignment::Fast).ranges, (Ranges{{0, 2, 0, 0, ByteRangeKind::LeftOnly}}));
    const QByteArray bytes = binaryFile(100000);
    QCOMPARE(compared(bytes, bytes, ByteAlignment::Complete).ranges,
             (Ranges{{0, 100000, 0, 100000, ByteRangeKind::Same}}));
}

void TestByteComparison::an_unreadable_file_is_reported()
{
    MemorySource left("abc", true);
    MemorySource right("abc");
    QCOMPARE(compareBytes(left, right, ByteAlignment::Complete).outcome, ByteComparisonOutcome::ReadError);
}

void TestByteComparison::a_cancelled_comparison_stops()
{
    CompareControl control;
    control.isCancelled = [] { return true; };
    const QByteArray bytes = binaryFile(200000);
    QCOMPARE(compared(bytes, bytes, ByteAlignment::Fast, control).outcome, ByteComparisonOutcome::Cancelled);
}

QTEST_GUILESS_MAIN(TestByteComparison)
#include "test_byte_comparison.moc"
