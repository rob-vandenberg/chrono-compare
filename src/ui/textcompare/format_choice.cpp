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

#include "textcompare/format_choice.h"

#include "files/block_reader.h"
#include "files/encoding_detector.h"
#include "files/file_descriptor.h"
#include "files/text_encoding.h"
#include "formats/file_format_library.h"
#include "formats/file_format_store.h"
#include "formats/file_formats_dialog.h"
#include "frame/session_view_registry.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QMenu>
#include <QPointer>

// --- Version ------------------------------------------------------------
// format_choice.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Menus shared by the views of text
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 examinedBytes = 64 * 1024;

bool looksBinary(const QString& path)
{
    const FileResult<FileDescriptor> opened = openForReading(path);
    QByteArray bytes;
    if (!opened.ok() || readFullyAt(opened.value->get(), 0, examinedBytes, bytes) != 0) {
        return false;
    }
    EncodingDetector detector;
    detector.feed(bytes);
    return detector.result(systemFallbackEncoding()).looksBinary;
}

SessionType typeOf(FileFormatKind kind)
{
    switch (kind) {
    case FileFormatKind::Table:
        return SessionType::TableCompare;
    case FileFormatKind::Hex:
        return SessionType::HexCompare;
    case FileFormatKind::Picture:
        return SessionType::PictureCompare;
    case FileFormatKind::Media:
        return SessionType::MediaCompare;
    case FileFormatKind::Text:
    case FileFormatKind::External:
        break;
    }
    return SessionType::TextCompare;
}

} // namespace

QList<FileFormat> textFormats()
{
    QList<FileFormat> formats;
    for (const FileFormat& format : FileFormatLibrary::instance().formats()) {
        if (format.kind == FileFormatKind::Text && format.enabled) {
            formats.append(format);
        }
    }
    return formats;
}

FileFormat textFormatFor(const TextSessionSettings& settings, const QStringList& paths, int side)
{
    const FileFormatLibrary& library = FileFormatLibrary::instance();
    const QString id = settings.formatId(side);
    if (const qsizetype index = indexOfFileFormat(library.formats(), id);
        index >= 0 && library.formats().at(index).kind == FileFormatKind::Text) {
        return library.formats().at(index);
    }
    const FileFormatFinder::Pair pair
        = library.finder()->findForPair(paths.value(0), paths.value(1), FileFormatKind::Text);
    const std::optional<FileFormat>& found = side == 1 && !settings.rightFormatSameAsLeft ? pair.right : pair.left;
    if (found) {
        return *found;
    }
    // Without any path: the format of everything else.
    FileFormat format = library.finder()->find(QStringLiteral("x.x"), FileFormatKind::Text).value_or(FileFormat{});
    return format;
}

QString detectedFormatCaption(const QString& path)
{
    const FileFormat format = textFormatFor({}, {path}, 0);
    return QCoreApplication::translate("chrono_compare::FormatChoice", "Detected (%1)").arg(format.name);
}

void openFileFormats(QWidget* parent, const QString& formatId, bool showGrammar)
{
    static QPointer<FileFormatsDialog> open;
    FileFormatLibrary& library = FileFormatLibrary::instance();
    if (!open) {
        open = new FileFormatsDialog(
            library.formats(),
            [folder = library.settingsFolder()](const FileFormatList& formats) {
                return folder.isEmpty() ? FileError{} : saveFileFormats(folder, formats);
            },
            parent);
        open->setAttribute(Qt::WA_DeleteOnClose);
        open->setWindowModality(Qt::WindowModal);
        QObject::connect(open, &FileFormatsDialog::formatsChanged, &library, &FileFormatLibrary::setFormats);
    }
    if (!formatId.isEmpty()) {
        if (showGrammar) {
            open->selectGrammar(formatId);
        } else {
            open->selectFormat(formatId);
        }
    }
    open->show();
    open->raise();
    open->activateWindow();
}

void fillTextFormatMenu(QMenu& menu, const QString& current, const QString& path, QWidget* parent,
                        const QString& edited, const std::function<void(const QString& id)>& picked)
{
    menu.clear();
    QObject::connect(menu.addAction(QCoreApplication::translate("chrono_compare::FormatChoice", "&Edit...")),
                     &QAction::triggered, parent, [parent, edited] { openFileFormats(parent, edited); });
    menu.addSeparator();
    const auto add = [&](QString text, const QString& id) {
        QAction* action = menu.addAction(text.replace(QLatin1Char('&'), QLatin1String("&&")));
        action->setCheckable(true);
        action->setChecked(id == current);
        QObject::connect(action, &QAction::triggered, parent, [picked, id] { picked(id); });
    };
    add(detectedFormatCaption(path), QString());
    for (const FileFormat& format : textFormats()) {
        add(format.name, format.id);
    }
}

void fillTextEncodingMenu(QMenu& menu, const QString& current,
                          const std::function<void(const QString& encoding)>& picked)
{
    static const QStringList common{QStringLiteral("UTF-8"),        QStringLiteral("UTF-16LE"),
                                    QStringLiteral("UTF-16BE"),     QStringLiteral("WINDOWS-1252"),
                                    QStringLiteral("ISO-8859-1"),   QStringLiteral("ISO-8859-15")};
    menu.clear();
    const auto add = [&](const QString& text, const QString& encoding) {
        QAction* action = menu.addAction(text);
        action->setCheckable(true);
        action->setChecked(encoding == current);
        QObject::connect(action, &QAction::triggered, &menu, [picked, encoding] { picked(encoding); });
    };
    add(QCoreApplication::translate("chrono_compare::FormatChoice", "Detected"), QString());
    QStringList encodings = common;
    if (!current.isEmpty() && !encodings.contains(current)) {
        encodings.append(current);
    }
    for (const QString& encoding : std::as_const(encodings)) {
        add(encoding, encoding);
    }
}

QString clipboardText()
{
    return QGuiApplication::clipboard()->text();
}

SessionType chooseFileSessionType(const QStringList& paths)
{
    const std::shared_ptr<const FileFormatFinder> finder = FileFormatLibrary::instance().finderWhenLoaded();
    SessionType type = SessionType::TextCompare;
    for (const QString& path : paths) {
        if (path.isEmpty()) {
            continue;
        }
        const std::optional<FileFormat> format = finder->find(path);
        if (format && !(format->isFallback && format->kind == FileFormatKind::Text)) {
            type = typeOf(format->kind);
            break;
        }
        if (looksBinary(path)) {
            type = SessionType::HexCompare;
        }
    }
    return SessionViewRegistry::instance().isAvailable(type) ? type : SessionType::TextCompare;
}

} // namespace chrono_compare
