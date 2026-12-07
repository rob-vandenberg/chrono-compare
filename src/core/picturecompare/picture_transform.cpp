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

#include "picturecompare/picture_transform.h"

#include <algorithm>
#include <cmath>
#include <vector>

// --- Version ------------------------------------------------------------
// picture_transform.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

// The mean of pixels with these weights, which together are 1. A transparent pixel has no color to give.
PicturePixel mix(const PicturePixel (&pixels)[4], const double (&weights)[4])
{
    double alpha = 0;
    double red = 0;
    double green = 0;
    double blue = 0;
    for (int i = 0; i < 4; ++i) {
        const double part = weights[i] * pixelAlpha(pixels[i]);
        alpha += part;
        red += part * pixelRed(pixels[i]);
        green += part * pixelGreen(pixels[i]);
        blue += part * pixelBlue(pixels[i]);
    }
    if (alpha <= 0) {
        return 0;
    }
    const auto channel = [](double value) { return std::clamp(int(value + 0.5), 0, 255); };
    return makePixel(channel(alpha), channel(red / alpha), channel(green / alpha), channel(blue / alpha));
}

// Where a pixel of the enlarged picture lies between two of the picture.
struct Between
{
    int first = 0;
    int second = 0;
    double part = 0; // of the second
};

Between between(int position, int length, int originalLength)
{
    const double place = std::clamp((position + 0.5) * originalLength / length - 0.5, 0.0, double(originalLength - 1));
    Between result;
    result.first = int(place);
    result.second = std::min(result.first + 1, originalLength - 1);
    result.part = place - result.first;
    return result;
}

QSize scaledBy(QSize size, double factor)
{
    return {std::max(1, int(std::lround(size.width() * factor))), std::max(1, int(std::lround(size.height() * factor)))};
}

} // namespace

// What is mirrored after a turn is turned the other way after mirroring.
void PictureTurn::flipHorizontally()
{
    mirrored = !mirrored;
    quarters = (4 - quarters) % 4;
}

void PictureTurn::flipVertically()
{
    flipHorizontally();
    quarters = (quarters + 2) % 4;
}

PicturePixels turnedPicture(const PicturePixels& picture, PictureTurn turn, const PictureCancelled& isCancelled)
{
    if (turn.isNone() || picture.isEmpty()) {
        return picture;
    }
    const int width = picture.width();
    const int height = picture.height();
    const QSize size = turn.quarters % 2 == 0 ? picture.size() : picture.size().transposed();
    const std::shared_ptr<PicturePixel> room = PicturePixels::room(size);
    if (!room) {
        return {};
    }
    const bool done = forEachPictureStrip(size.height(), isCancelled, [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            PicturePixel* target = room.get() + qint64(y) * size.width();
            for (int x = 0; x < size.width(); ++x) {
                int fromX = x;
                int fromY = y;
                switch (turn.quarters) {
                case 1:
                    fromX = y;
                    fromY = height - 1 - x;
                    break;
                case 2:
                    fromX = width - 1 - x;
                    fromY = height - 1 - y;
                    break;
                case 3:
                    fromX = width - 1 - y;
                    fromY = x;
                    break;
                default:
                    break;
                }
                target[x] = picture.at(turn.mirrored ? width - 1 - fromX : fromX, fromY);
            }
        }
    });
    return done ? PicturePixels(size, room) : PicturePixels();
}

PictureSizes autoScaledSizes(QSize left, QSize right)
{
    if (left.isEmpty() || right.isEmpty()) {
        return {left, right};
    }
    const double width = double(left.width()) / right.width();
    const double height = double(left.height()) / right.height();
    if (width == 1 || height == 1) {
        return {left, right};
    }
    // The least enlargement that makes one of the two the same.
    struct Choice
    {
        double factor;
        bool enlargesRight;
    };
    const Choice choices[] = {{width, true}, {height, true}, {1 / width, false}, {1 / height, false}};
    Choice best{0, true};
    for (const Choice& choice : choices) {
        if (choice.factor > 1 && (best.factor == 0 || choice.factor < best.factor)) {
            best = choice;
        }
    }
    return best.enlargesRight ? PictureSizes{left, scaledBy(right, best.factor)}
                              : PictureSizes{scaledBy(left, best.factor), right};
}

PicturePixels scaledPicture(const PicturePixels& picture, QSize size, const PictureCancelled& isCancelled)
{
    if (picture.isEmpty() || size == picture.size()) {
        return picture;
    }
    const std::shared_ptr<PicturePixel> room = PicturePixels::room(size);
    if (!room) {
        return {};
    }
    std::vector<Between> columns;
    columns.reserve(size_t(size.width()));
    for (int x = 0; x < size.width(); ++x) {
        columns.push_back(between(x, size.width(), picture.width()));
    }
    const bool done = forEachPictureStrip(size.height(), isCancelled, [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            PicturePixel* target = room.get() + qint64(y) * size.width();
            const Between row = between(y, size.height(), picture.height());
            const PicturePixel* upper = picture.row(row.first);
            const PicturePixel* lower = picture.row(row.second);
            for (int x = 0; x < size.width(); ++x) {
                const Between& column = columns[size_t(x)];
                target[x] = mix({upper[column.first], upper[column.second], lower[column.first], lower[column.second]},
                                {(1 - row.part) * (1 - column.part), (1 - row.part) * column.part,
                                 row.part * (1 - column.part), row.part * column.part});
            }
        }
    });
    return done ? PicturePixels(size, room) : PicturePixels();
}

PicturePixels halvedPicture(const PicturePixels& picture, const PictureCancelled& isCancelled)
{
    const QSize size((picture.width() + 1) / 2, (picture.height() + 1) / 2);
    const std::shared_ptr<PicturePixel> room = PicturePixels::room(size);
    if (!room) {
        return {};
    }
    const bool done = forEachPictureStrip(size.height(), isCancelled, [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            PicturePixel* target = room.get() + qint64(y) * size.width();
            const PicturePixel* upper = picture.row(2 * y);
            const PicturePixel* lower = picture.row(std::min(2 * y + 1, picture.height() - 1));
            for (int x = 0; x < size.width(); ++x) {
                const int left = 2 * x;
                const int right = std::min(left + 1, picture.width() - 1);
                const PicturePixel four[4] = {upper[left], upper[right], lower[left], lower[right]};
                if ((four[0] & four[1] & four[2] & four[3]) >> 24 == 0xff) {
                    const auto mean = [&four](int (*channel)(PicturePixel)) {
                        return (channel(four[0]) + channel(four[1]) + channel(four[2]) + channel(four[3]) + 2) / 4;
                    };
                    target[x] = makePixel(255, mean(pixelRed), mean(pixelGreen), mean(pixelBlue));
                } else {
                    target[x] = mix(four, {0.25, 0.25, 0.25, 0.25});
                }
            }
        }
    });
    return done ? PicturePixels(size, room) : PicturePixels();
}

} // namespace chrono_compare
