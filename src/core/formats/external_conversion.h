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

#include "files/file_error.h"
#include "formats/file_format.h"

#include <QFuture>
#include <QString>
#include <QTemporaryDir>

#include <chrono>
#include <memory>
#include <stop_token>

// --- Version ------------------------------------------------------------
// external_conversion.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

// A converted file in a temporary folder that disappears with the last copy of this value.
struct ConvertedFile
{
    QString path;
    std::shared_ptr<QTemporaryDir> folder;
};

struct ConversionRequest
{
    QString commandLine; // FormatConversion::loading or ::saving
    QString sourceFile;  // %s
    QString originalFile; // %o: the file the source stands for (an archive's, the one being saved)
    std::chrono::milliseconds timeout = std::chrono::minutes(2);
};

// Runs a conversion program. The program is started directly, without a shell,
// so that no file name can be taken for a command. It has succeeded only when
// its exit code is 0 and it made a file that is not empty. Timeout and stop end
// the program and all it started. Not for the GUI thread.
FileResult<ConvertedFile> runConversion(const ConversionRequest& request, std::stop_token stop = {});
// The same in a thread of its own.
QFuture<FileResult<ConvertedFile>> startConversion(const ConversionRequest& request, std::stop_token stop = {});

// Whether files of this format have to be converted before they are compared.
bool needsConversion(const FileFormat& format);
// Whether edited files of this format can be saved.
bool canSaveConverted(const FileFormat& format);

} // namespace chrono_compare
