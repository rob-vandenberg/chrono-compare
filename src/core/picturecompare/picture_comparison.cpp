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

#include <algorithm>
#include <cstdlib>
#include <mutex>

// --- Version ------------------------------------------------------------
// picture_comparison.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

struct Counts
{
    qint64 same = 0;
    qint64 similar = 0;
    qint64 different = 0;
    int greatest = 0;
};

enum class Kind { Same, Similar, Different };

// How bright a pixel is, 0 to 255; what is transparent is seen on white.
int brightness(PicturePixel pixel)
{
    const int color = (pixelRed(pixel) * 77 + pixelGreen(pixel) * 150 + pixelBlue(pixel) * 29) >> 8;
    return (color * pixelAlpha(pixel) + 255 * (255 - pixelAlpha(pixel))) / 255;
}

// Never so dark that the color could not be told.
PicturePixel shaded(PicturePixel color, int bright)
{
    const int part = 96 + bright * 160 / 255;
    return makePixel(255, pixelRed(color) * part / 256, pixelGreen(color) * part / 256, pixelBlue(color) * part / 256);
}

PicturePixel blended(PicturePixel left, PicturePixel right, int percent)
{
    const auto mix = [percent](int own, int other) { return (own * percent + other * (100 - percent) + 50) / 100; };
    // A transparent pixel has no color to give.
    const int alpha = mix(pixelAlpha(left), pixelAlpha(right));
    if (pixelAlpha(left) == pixelAlpha(right)) {
        return makePixel(alpha, mix(pixelRed(left), pixelRed(right)), mix(pixelGreen(left), pixelGreen(right)),
                         mix(pixelBlue(left), pixelBlue(right)));
    }
    const int leftWeight = pixelAlpha(left) * percent;
    const int rightWeight = pixelAlpha(right) * (100 - percent);
    const int sum = leftWeight + rightWeight;
    if (sum == 0) {
        return 0;
    }
    const auto weighed = [&](int own, int other) {
        return int((qint64(own) * leftWeight + qint64(other) * rightWeight) / sum);
    };
    return makePixel(alpha, weighed(pixelRed(left), pixelRed(right)), weighed(pixelGreen(left), pixelGreen(right)),
                     weighed(pixelBlue(left), pixelBlue(right)));
}

Kind kindOf(const PictureCompareRequest& request, PicturePixel left, PicturePixel right, int difference)
{
    if (difference == 0) {
        return Kind::Same;
    }
    if (difference <= request.tolerance
        || std::ranges::any_of(request.replacements,
                               [left, right](const PictureReplacement& item) { return item.matches(left, right); })) {
        return request.ignoreUnimportant ? Kind::Same : Kind::Similar;
    }
    return Kind::Different;
}

PicturePixel shownPixel(const PictureCompareRequest& request, PicturePixel left, PicturePixel right, int difference,
                        Kind kind)
{
    switch (request.mode) {
    case PictureMode::Range:
        return makePixel(255, difference, difference, 0);
    case PictureMode::Blend:
        return blended(left, right, request.blendPercent);
    case PictureMode::Tolerance:
        break;
    }
    const PicturePixel color = kind == Kind::Same ? request.colors.same
        : kind == Kind::Similar                   ? request.colors.similar
                                                  : request.colors.different;
    return request.isShaded ? shaded(color, (brightness(left) + brightness(right)) / 2) : color | 0xff000000;
}

} // namespace

int pixelDifference(PicturePixel left, PicturePixel right)
{
    if (left == right || (pixelAlpha(left) == 0 && pixelAlpha(right) == 0)) {
        return 0;
    }
    return std::max({std::abs(pixelAlpha(left) - pixelAlpha(right)), std::abs(pixelRed(left) - pixelRed(right)),
                     std::abs(pixelGreen(left) - pixelGreen(right)), std::abs(pixelBlue(left) - pixelBlue(right))});
}

QRect pictureOverlap(QSize left, QSize right, QPoint offset)
{
    return QRect(QPoint(0, 0), left).intersected(QRect(offset, right));
}

QPoint offsetWithin(QSize left, QSize right, QPoint offset)
{
    if (left.isEmpty() || right.isEmpty()) {
        return {};
    }
    return {std::clamp(offset.x(), 1 - right.width(), left.width() - 1),
            std::clamp(offset.y(), 1 - right.height(), left.height() - 1)};
}

PictureDifference comparePictures(const PictureCompareRequest& request, const PictureCancelled& isCancelled)
{
    PictureDifference result;
    const PicturePixels& left = request.left;
    const PicturePixels& right = request.right;
    if (left.isEmpty() || right.isEmpty()) {
        return result;
    }
    const QRect overlap = pictureOverlap(left.size(), right.size(), request.offset);
    result.overlap = overlap;
    const auto area = [](QSize size) { return qint64(size.width()) * size.height(); };
    const qint64 shared = overlap.isEmpty() ? 0 : area(overlap.size());
    result.leftOnly = area(left.size()) - shared;
    result.rightOnly = area(right.size()) - shared;
    if (shared == 0) {
        return result;
    }
    const std::shared_ptr<PicturePixel> room = PicturePixels::room(overlap.size());
    if (!room) {
        result.outcome = PictureDifference::Outcome::NoRoom;
        return result;
    }
    std::mutex mutex;
    const bool done = forEachPictureStrip(overlap.height(), isCancelled, [&](int first, int last) {
        Counts counts;
        for (int y = first; y < last; ++y) {
            const PicturePixel* leftRow = left.row(overlap.y() + y) + overlap.x();
            const PicturePixel* rightRow =
                right.row(overlap.y() + y - request.offset.y()) + (overlap.x() - request.offset.x());
            PicturePixel* target = room.get() + qint64(y) * overlap.width();
            for (int x = 0; x < overlap.width(); ++x) {
                const int difference = pixelDifference(leftRow[x], rightRow[x]);
                const Kind kind = kindOf(request, leftRow[x], rightRow[x], difference);
                ++(kind == Kind::Same ? counts.same : kind == Kind::Similar ? counts.similar : counts.different);
                counts.greatest = std::max(counts.greatest, difference);
                target[x] = shownPixel(request, leftRow[x], rightRow[x], difference, kind);
            }
        }
        const std::scoped_lock lock(mutex);
        result.same += counts.same;
        result.similar += counts.similar;
        result.different += counts.different;
        result.greatest = std::max(result.greatest, counts.greatest);
    });
    if (!done) {
        result.outcome = PictureDifference::Outcome::Cancelled;
        return result;
    }
    result.picture = PicturePixels(overlap.size(), room);
    return result;
}

} // namespace chrono_compare
