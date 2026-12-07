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

#include "picturecompare/picture_comparison.h"
#include "picturecompare/picture_metadata.h"
#include "picturecompare/picture_transform.h"

#include <QtEndian>
#include <QtTest>

// --- Version ------------------------------------------------------------
// test_picture_core.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

using namespace chrono_compare;

namespace {

constexpr PicturePixel black = 0xff000000;
constexpr PicturePixel white = 0xffffffff;

PicturePixels picture(QSize size, const std::function<PicturePixel(int x, int y)>& pixel)
{
    const std::shared_ptr<PicturePixel> room = PicturePixels::room(size);
    for (int y = 0; y < size.height(); ++y) {
        for (int x = 0; x < size.width(); ++x) {
            room.get()[y * size.width() + x] = pixel(x, y);
        }
    }
    return {size, room};
}

PicturePixels plain(QSize size, PicturePixel color)
{
    return picture(size, [color](int, int) { return color; });
}

QByteArray two(quint16 number)
{
    QByteArray bytes(2, 0);
    qToLittleEndian(number, bytes.data());
    return bytes;
}

QByteArray four(quint32 number)
{
    QByteArray bytes(4, 0);
    qToLittleEndian(number, bytes.data());
    return bytes;
}

QByteArray entry(quint16 tag, quint16 type, quint32 count, const QByteArray& value)
{
    return two(tag) + two(type) + four(count) + value.leftJustified(4, '\0');
}

// A JPEG file as a camera makes it, up to its pixels: orientation, date, and the exposure time of the camera part.
QByteArray photo(const QByteArray& date)
{
    // The directory of 3 entries ends at 8 + 2 + 36 + 4 = 50.
    const QByteArray text = date + '\0';
    const quint32 camera = 50 + quint32(text.size());
    QByteArray exif = QByteArray("II*\0", 4) + four(8) + two(3);
    exif += entry(0x0112, 3, 1, two(6));
    exif += entry(0x0132, 2, quint32(text.size()), four(50));
    exif += entry(0x8769, 4, 1, four(camera));
    exif += four(0) + text;
    exif += two(1) + entry(0x829a, 5, 1, four(camera + 18)) + four(0) + four(1) + four(40);
    const QByteArray segment = QByteArray("Exif\0\0", 6) + exif;
    QByteArray length(2, 0);
    qToBigEndian(quint16(segment.size() + 2), length.data());
    return QByteArray("\xff\xd8\xff\xe1", 4) + length + segment + QByteArray("\xff\xda\0\0", 4);
}

} // namespace

class TestPictureCore : public QObject
{
    Q_OBJECT

private slots:
    void differences_are_same_similar_or_different();
    void a_replaced_color_is_an_unimportant_difference();
    void a_cropped_picture_is_compared_at_its_offset();
    void range_and_blend_show_the_degree_and_the_mix();
    void invisible_pixels_are_the_same();
    void a_turned_picture_is_turned_back();
    void the_smaller_picture_is_enlarged();
    void a_large_comparison_can_be_stopped();
    void a_picture_too_large_is_refused();
    void the_metadata_of_two_photos_are_compared();
    void a_cut_off_photo_gives_what_is_there();
    void the_settings_come_back();
};

void TestPictureCore::differences_are_same_similar_or_different()
{
    PictureCompareRequest request;
    request.left = plain({4, 1}, black);
    request.right = picture({4, 1}, [](int x, int) { return x == 1 ? 0xff101010 : x == 2 ? white : black; });
    request.tolerance = 25;
    request.isShaded = false;
    PictureDifference result = comparePictures(request);
    QCOMPARE(result.same, 2);
    QCOMPARE(result.similar, 1);
    QCOMPARE(result.different, 1);
    QCOMPARE(result.greatest, 255);
    QCOMPARE(result.picture.at(0, 0), request.colors.same);
    QCOMPARE(result.picture.at(1, 0), request.colors.similar);
    QCOMPARE(result.picture.at(2, 0), request.colors.different);
    request.ignoreUnimportant = true;
    result = comparePictures(request);
    QCOMPARE(result.similar, 0);
    QCOMPARE(result.picture.at(1, 0), request.colors.same);
}

void TestPictureCore::a_replaced_color_is_an_unimportant_difference()
{
    PictureCompareRequest request;
    request.left = plain({2, 2}, 0xffcc0000);
    request.right = plain({2, 2}, 0xff00cc00);
    request.replacements = {{0x00cc0000, 0x0000cc00, PictureReplacement::Side::Left}};
    QCOMPARE(comparePictures(request).similar, 4);
    std::swap(request.left, request.right);
    QCOMPARE(comparePictures(request).different, 4);
    request.replacements[0].side = PictureReplacement::Side::Either;
    QCOMPARE(comparePictures(request).similar, 4);
}

void TestPictureCore::a_cropped_picture_is_compared_at_its_offset()
{
    const auto pixel = [](int x, int y) { return makePixel(255, x, y, x * y % 251); };
    PictureCompareRequest request;
    request.left = picture({60, 50}, pixel);
    request.right = picture({30, 20}, [&pixel](int x, int y) { return pixel(x + 12, y + 7); });
    request.offset = {12, 7};
    const PictureDifference result = comparePictures(request);
    QCOMPARE(result.overlap, QRect(12, 7, 30, 20));
    QCOMPARE(result.same, 600);
    QCOMPARE(result.leftOnly, 2400);
    QCOMPARE(result.rightOnly, 0);
    QCOMPARE(offsetWithin({60, 50}, {30, 20}, {900, -900}), QPoint(59, -19));
}

void TestPictureCore::range_and_blend_show_the_degree_and_the_mix()
{
    PictureCompareRequest request;
    request.left = plain({1, 1}, black);
    request.right = plain({1, 1}, 0xff640000);
    request.mode = PictureMode::Range;
    QCOMPARE(comparePictures(request).picture.at(0, 0), makePixel(255, 100, 100, 0));
    request.mode = PictureMode::Blend;
    request.blendPercent = 25;
    QCOMPARE(comparePictures(request).picture.at(0, 0), makePixel(255, 75, 0, 0));
}

void TestPictureCore::invisible_pixels_are_the_same()
{
    QCOMPARE(pixelDifference(0x00ff0000, 0x0000ff00), 0);
    QCOMPARE(pixelDifference(0xff102030, 0xff102040), 16);
    QCOMPARE(pixelDifference(0xffffffff, 0x00ffffff), 255);
}

void TestPictureCore::a_turned_picture_is_turned_back()
{
    const PicturePixels original = picture({5, 3}, [](int x, int y) { return PicturePixel(y * 5 + x); });
    PictureTurn turn;
    turn.rotateRight();
    const PicturePixels right = turnedPicture(original, turn);
    QCOMPARE(right.size(), QSize(3, 5));
    QCOMPARE(right.at(0, 0), original.at(0, 2));
    QCOMPARE(right.at(2, 0), original.at(0, 0));
    turn.flipHorizontally();
    QCOMPARE(turnedPicture(original, turn).at(0, 0), right.at(2, 0));
    turn.flipVertically();
    QCOMPARE(turnedPicture(original, turn).at(0, 0), right.at(2, 4));
    turn.rotateRight(); // half a turn together with both flips, a quarter to the right, one more, one back
    turn.rotateRight();
    turn.rotateRight();
    turn.rotateLeft();
    turn.flipHorizontally();
    turn.flipVertically();
    QCOMPARE(turn.mirrored, false);
    QCOMPARE(turn.quarters, 3);
}

void TestPictureCore::the_smaller_picture_is_enlarged()
{
    const PictureSizes sizes = autoScaledSizes({1354, 903}, {1440, 960});
    QCOMPARE(sizes.right, QSize(1440, 960));
    QCOMPARE(sizes.left, QSize(1439, 960));
    const PicturePixels small = picture({2, 1}, [](int x, int) { return x == 0 ? black : white; });
    const PicturePixels large = scaledPicture(small, {4, 2});
    QCOMPARE(large.size(), QSize(4, 2));
    QCOMPARE(large.at(0, 0), black);
    QCOMPARE(large.at(1, 1), makePixel(255, 64, 64, 64));
    QCOMPARE(large.at(3, 1), white);
    QCOMPARE(halvedPicture(large).at(1, 0), makePixel(255, 223, 223, 223));
}

void TestPictureCore::a_large_comparison_can_be_stopped()
{
    PictureCompareRequest request;
    request.left = plain({1000, 2000}, black);
    request.right = request.left;
    QCOMPARE(comparePictures(request, [] { return true; }).outcome, PictureDifference::Outcome::Cancelled);
    QCOMPARE(comparePictures(request).same, 2000000);
}

void TestPictureCore::a_picture_too_large_is_refused()
{
    QVERIFY(!isPictureSizeAllowed(100000, 100000));
    QVERIFY(!PicturePixels::room({100000, 100000}));
    QVERIFY(isPictureSizeAllowed(8000, 6000));
}

void TestPictureCore::the_metadata_of_two_photos_are_compared()
{
    const QList<PictureMetadataEntry> left = readPictureMetadata(photo("2012:09:07 13:55:59"));
    QCOMPARE(left.size(), 4);
    QCOMPARE(left.at(0).name, QStringLiteral("Orientation"));
    QCOMPARE(left.at(0).value, QStringLiteral("Rotated 90 degrees"));
    QCOMPARE(left.at(1).value, QStringLiteral("2012-09-07 13:55:59"));
    QCOMPARE(left.at(3).group, QStringLiteral("Camera"));
    QCOMPARE(left.at(3).value, QStringLiteral("1/40\""));
    QList<PictureMetadataEntry> right = readPictureMetadata(photo("2012:09:07 13:53:18"));
    right.removeFirst();
    const QList<PictureMetadataRow> rows = alignPictureMetadata(left, right);
    QCOMPARE(rows.size(), 4);
    QVERIFY(rows.at(0).isDifferent && rows.at(0).right.isEmpty());
    QVERIFY(rows.at(1).isDifferent);
    QVERIFY(!rows.at(3).isDifferent);
}

void TestPictureCore::a_cut_off_photo_gives_what_is_there()
{
    const QByteArray whole = photo("2012:09:07 13:55:59");
    for (qsizetype length = 0; length < whole.size(); ++length) {
        QVERIFY(readPictureMetadata(whole.first(length)).size() <= 4);
    }
}

void TestPictureCore::the_settings_come_back()
{
    PictureSettings settings;
    settings.mode = PictureMode::Blend;
    settings.tolerance = 7;
    settings.autoScale = true;
    settings.replacements = {{0x112233, 0x445566, PictureReplacement::Side::Right}};
    QCOMPARE(PictureSettings::fromJson(settings.toJson()), settings);
    QCOMPARE(PictureSettings::fromJson(QJsonObject()), PictureSettings());
}

QTEST_APPLESS_MAIN(TestPictureCore)
#include "test_picture_core.moc"
