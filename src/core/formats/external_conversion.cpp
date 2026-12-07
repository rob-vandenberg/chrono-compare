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

#include "formats/external_conversion.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QtConcurrent>

#include <csignal>

// --- Version ------------------------------------------------------------
// external_conversion.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

namespace {

class ConversionText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::ConversionText)

public:
    static QString noProgram() { return tr("The file format names no conversion program."); }
    static QString noFolder() { return tr("No temporary folder could be made for the conversion."); }
    static QString notStarted(const QString& program)
    {
        return tr("The conversion program \"%1\" could not be started. Is it installed?").arg(program);
    }
    static QString tooSlow(const QString& program)
    {
        return tr("The conversion program \"%1\" took too long and was stopped.").arg(program);
    }
    static QString crashed(const QString& program) { return tr("The conversion program \"%1\" crashed.").arg(program); }
    static QString failed(const QString& program, int code)
    {
        return tr("The conversion program \"%1\" reported an error (exit code %2).").arg(program).arg(code);
    }
    static QString nothing(const QString& program)
    {
        return tr("The conversion program \"%1\" produced no file, or an empty one.").arg(program);
    }
};

QString withFiles(const QString& argument, const ConversionRequest& request, const QString& target)
{
    QString result;
    for (qsizetype index = 0; index < argument.size(); ++index) {
        const QChar kind = argument[index] == QLatin1Char('%') && index + 1 < argument.size() ? argument[index + 1]
                                                                                              : QChar();
        if (kind == QLatin1Char('s')) {
            result += request.sourceFile;
        } else if (kind == QLatin1Char('t')) {
            result += target;
        } else if (kind == QLatin1Char('o')) {
            result += request.originalFile.isEmpty() ? request.sourceFile : request.originalFile;
        } else {
            result += argument[index];
            continue;
        }
        ++index;
    }
    return result;
}

void endProcess(QProcess& process)
{
    // The program leads its own process group: what it started ends too.
    if (const qint64 id = process.processId(); id > 0) {
        ::kill(static_cast<pid_t>(-id), SIGKILL);
    }
    process.kill();
    process.waitForFinished(5000);
}

} // namespace

FileResult<ConvertedFile> runConversion(const ConversionRequest& request, std::stop_token stop)
{
    const auto failure = [&request](const QString& reason, const QString& output = {}) {
        const QString details = output.trimmed();
        return FileError{FileErrorKind::Other, request.sourceFile,
                         details.isEmpty() ? reason : reason + QLatin1Char('\n') + details};
    };
    if (stop.stop_requested()) {
        return makeFileError(FileErrorKind::Cancelled, request.sourceFile);
    }
    QStringList arguments = QProcess::splitCommand(request.commandLine);
    if (arguments.isEmpty()) {
        return failure(ConversionText::noProgram());
    }
    // Without this the program would only say that its source is missing, in its own words.
    const QFileInfo source(request.sourceFile);
    if (!source.exists()) {
        return makeFileError(FileErrorKind::NotFound, request.sourceFile);
    }
    if (!source.isReadable()) {
        return makeFileError(FileErrorKind::PermissionDenied, request.sourceFile);
    }
    ConvertedFile converted;
    converted.folder = std::make_shared<QTemporaryDir>();
    if (!converted.folder->isValid()) {
        return failure(ConversionText::noFolder(), converted.folder->errorString());
    }
    // The name is kept: programs look at the extension.
    const QString name
        = QFileInfo(request.originalFile.isEmpty() ? request.sourceFile : request.originalFile).fileName();
    converted.path = converted.folder->filePath(name);

    const QString program = arguments.takeFirst();
    for (QString& argument : arguments) {
        argument = withFiles(argument, request, converted.path);
    }
    QProcess process;
    QProcess::UnixProcessParameters parameters;
    parameters.flags = QProcess::UnixProcessFlag::CreateNewSession;
    process.setUnixProcessParameters(parameters);
    process.setWorkingDirectory(converted.folder->path());
    process.setStandardInputFile(QProcess::nullDevice());
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(program, arguments);
    if (!process.waitForStarted(10'000)) {
        return failure(ConversionText::notStarted(program));
    }

    constexpr qsizetype mostOutput = 2000;
    QByteArray output;
    QElapsedTimer timer;
    timer.start();
    while (process.state() != QProcess::NotRunning) {
        process.waitForFinished(50);
        const QByteArray more = process.readAll();
        output += more.left(std::max<qsizetype>(0, mostOutput - output.size()));
        if (process.state() == QProcess::NotRunning) {
            break;
        }
        if (stop.stop_requested()) {
            endProcess(process);
            return makeFileError(FileErrorKind::Cancelled, request.sourceFile);
        }
        if (timer.durationElapsed() > request.timeout) {
            endProcess(process);
            return failure(ConversionText::tooSlow(program));
        }
    }
    output += process.readAll().left(std::max<qsizetype>(0, mostOutput - output.size()));
    if (process.exitStatus() != QProcess::NormalExit) {
        return failure(ConversionText::crashed(program), QString::fromLocal8Bit(output));
    }
    if (process.exitCode() != 0) {
        return failure(ConversionText::failed(program, process.exitCode()), QString::fromLocal8Bit(output));
    }
    if (QFileInfo(converted.path).size() == 0) {
        return failure(ConversionText::nothing(program), QString::fromLocal8Bit(output));
    }
    return converted;
}

QFuture<FileResult<ConvertedFile>> startConversion(const ConversionRequest& request, std::stop_token stop)
{
    return QtConcurrent::run([request, stop] { return runConversion(request, stop); });
}

bool needsConversion(const FileFormat& format)
{
    return format.conversion.method == FormatConversion::Method::ExternalProgram
           && !format.conversion.loading.trimmed().isEmpty();
}

bool canSaveConverted(const FileFormat& format)
{
    return !needsConversion(format)
           || (!format.conversion.disableEditing && !format.conversion.saving.trimmed().isEmpty());
}

} // namespace chrono_compare
