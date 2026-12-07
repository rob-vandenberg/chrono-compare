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

#include "files/backup_options.h"
#include "frame/difference_files.h"
#include "frame/frame_services.h"
#include "frame/session_view_registry.h"
#include "remote/remote_address.h"
#include "tablecompare/table_compare_view.h"
#include "tablecompare/table_formats.h"
#include "tablecompare/table_side_panel.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"
#include "textcompare/text_view_state.h"

#include <QApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSettings>

// --- Version ------------------------------------------------------------
// table_compare_view_files.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.27: Initial release

// Opening, saving and what a file can be opened with.
namespace chrono_compare {

namespace {

const QList<TableSide> bothSides{TableSide::Left, TableSide::Right};

QMessageBox* newBox(QWidget* parent, QMessageBox::Icon icon, const QString& title, const QString& text)
{
    auto* box = new QMessageBox(icon, title, text, QMessageBox::NoButton, parent);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    return box;
}

} // namespace

void TableCompareView::openPath(TableSide side, const QString& path)
{
    const QString absolute = path.isEmpty() ? path : remote::absolutePath(path);
    askToSave({side}, [this, side, absolute] {
        m_widths.clear();
        m_session.open(side, absolute);
        emit titleChanged();
    });
}

// One file for the pane it was dropped on, two for both.
void TableCompareView::openPaths(TableSide side, const QStringList& paths)
{
    if (paths.size() == 1) {
        openPath(side, paths.first());
        return;
    }
    askToSave(bothSides, [this, paths] {
        m_widths.clear();
        m_session.open(paths.at(0), paths.at(1));
        emit titleChanged();
    });
}

void TableCompareView::browse(TableSide side)
{
    const QString own = m_session.side(side).path;
    const QString from = own.isEmpty() ? m_session.side(otherSide(side)).path : own;
    auto* dialog = new QFileDialog(this, tr("Open File"), from.isEmpty() ? QString() : QFileInfo(from).absolutePath());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    connect(dialog, &QFileDialog::fileSelected, this, [this, side](const QString& path) { openPath(side, path); });
    dialog->open();
}

void TableCompareView::openClipboard(TableSide side)
{
    const QString text = clipboardText();
    askToSave({side}, [this, side, text] { m_session.openText(side, text, tr("Clipboard")); });
}

void TableCompareView::reload()
{
    askToSave(bothSides, [this] {
        m_rowAfterReload = grid(TableSide::Left).topRow();
        m_session.reload();
    });
}

void TableCompareView::askToSave(const QList<TableSide>& sides, const std::function<void()>& then)
{
    QList<TableSide> edited;
    QStringList names;
    for (const TableSide side : sides) {
        if (m_session.isModified(side)) {
            edited.append(side);
            const TableSession::Side& own = m_session.side(side);
            names.append(own.path.isEmpty() ? own.caption : own.path);
        }
    }
    if (edited.isEmpty()) {
        then();
        return;
    }
    QMessageBox* box = newBox(this, QMessageBox::Warning, tr("Save Changes"),
                              tr("These changes are not saved. Save them?\n\n%1").arg(names.join(QLatin1Char('\n'))));
    box->setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    box->setDefaultButton(QMessageBox::Save);
    connect(box, &QMessageBox::finished, this, [this, edited, sides, then](int answer) {
        if (answer == QMessageBox::Save) {
            saveSides(edited, [this, sides, then](bool saved) {
                if (saved) {
                    // What was edited while it was saved is asked about as well.
                    askToSave(sides, then);
                }
            });
        } else if (answer == QMessageBox::Discard) {
            then();
        } else {
            // The path bars show again what is there.
            for (const TableSide side : bothSides) {
                panel(side).showSide();
            }
        }
    });
    box->open();
}

void TableCompareView::saveSides(QList<TableSide> sides, const std::function<void(bool)>& done)
{
    if (sides.isEmpty()) {
        done(true);
        return;
    }
    const TableSide side = sides.takeFirst();
    save(side, false, [this, sides, done](bool saved) {
        if (saved) {
            saveSides(sides, done);
        } else {
            done(false);
        }
    });
}

void TableCompareView::save(TableSide side, bool underNewName, const std::function<void(bool)>& done)
{
    const TableSession::Side& own = m_session.side(side);
    if (m_saveDone[size_t(side)]) {
        // It goes on when the running save, with its questions, has ended.
        m_saveDone[size_t(side)] = [this, side, underNewName, done, before = m_saveDone[size_t(side)]](bool saved) {
            before(saved);
            if (saved && (underNewName || m_session.isModified(side))) {
                save(side, underNewName, done);
            } else if (done) {
                done(saved);
            }
        };
        return;
    }
    TableSession::SaveOptions options;
    options.path = own.path;
    options.backup = loadBackupSettings(services().settings());
    m_saveDone[size_t(side)] = done ? done : [](bool) {};
    if (!underNewName && !options.path.isEmpty()) {
        m_session.save(side, options);
        return;
    }
    auto* dialog = new QFileDialog(this, tr("Save File As"), QFileInfo(own.path).absolutePath());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setAcceptMode(QFileDialog::AcceptSave);
    dialog->selectFile(QFileInfo(own.path).fileName());
    connect(dialog, &QFileDialog::finished, this, [this, dialog, side, options](int result) {
        if (result == QDialog::Accepted && !dialog->selectedFiles().isEmpty()) {
            // It asked itself before an existing file is replaced.
            TableSession::SaveOptions chosen = options;
            chosen.path = dialog->selectedFiles().first();
            chosen.mayReplaceChanged = true;
            m_session.save(side, chosen);
        } else {
            finishSave(side, false);
        }
    });
    dialog->open();
}

// Whether an existing file is replaced was asked before.
void TableCompareView::saveUsingProfile(TableSide side, const QString& path)
{
    if (m_saveDone[size_t(side)]) {
        return;
    }
    TableSession::SaveOptions options;
    options.path = path;
    options.mayReplaceChanged = true;
    options.backup = loadBackupSettings(services().settings());
    m_saveDone[size_t(side)] = [](bool) {};
    m_session.save(side, options);
}

void TableCompareView::finishSave(TableSide side, bool done)
{
    const QPointer<TableCompareView> guard(this);
    if (const auto call = std::exchange(m_saveDone[size_t(side)], nullptr)) {
        call(done);
    }
    if (guard && done) {
        rememberPaths();
        reportResult();
    }
}

void TableCompareView::saved(TableSide side, const QString& path, const TextSaveResult& result)
{
    if (result.ok()) {
        finishSave(side, true);
        return;
    }
    const QString title = tr("Save File");
    TableSession::SaveOptions again;
    again.path = path;
    again.backup = loadBackupSettings(services().settings());
    QMessageBox* box = nullptr;
    QPushButton* proceed = nullptr;
    QPushButton* asUtf8 = nullptr;
    switch (result.error.kind) {
    case FileErrorKind::UnrepresentableCharacters:
        box = newBox(this, QMessageBox::Warning, title,
                     tr("%n character(s) cannot be saved in %1:\n%2", nullptr, int(result.unrepresentableCount))
                         .arg(m_session.side(side).content.encoding.name, path));
        asUtf8 = box->addButton(tr("Save as &UTF-8"), QMessageBox::AcceptRole);
        proceed = box->addButton(tr("Replace by \"?\""), QMessageBox::DestructiveRole);
        again.replaceUnrepresentable = true;
        break;
    case FileErrorKind::ChangedOnDisk:
        box = newBox(this, QMessageBox::Warning, title,
                     tr("Another program changed this file after it was read:\n%1\n\nReplace it?").arg(path));
        proceed = box->addButton(tr("&Replace"), QMessageBox::DestructiveRole);
        again.mayReplaceChanged = true;
        break;
    case FileErrorKind::ReadOnly:
        box = newBox(this, QMessageBox::Warning, title, tr("This file is read-only:\n%1\n\nReplace it?").arg(path));
        proceed = box->addButton(tr("&Replace"), QMessageBox::DestructiveRole);
        again.replaceReadOnly = true;
        break;
    case FileErrorKind::BackupFailed:
        box = newBox(this, QMessageBox::Warning, title,
                     tr("No backup could be made: %1\n%2\n\nSave without a backup?").arg(result.error.reason, path));
        proceed = box->addButton(tr("&Save Without Backup"), QMessageBox::DestructiveRole);
        again.backup = {};
        break;
    default:
        box = newBox(this, QMessageBox::Critical, title,
                     tr("The file could not be saved: %1\n%2").arg(result.error.reason, path));
        break;
    }
    QPushButton* cancel = box->addButton(proceed != nullptr ? QMessageBox::Cancel : QMessageBox::Ok);
    box->setEscapeButton(cancel);
    box->setDefaultButton(asUtf8 != nullptr ? asUtf8 : cancel);
    connect(box, &QMessageBox::finished, this, [this, box, proceed, asUtf8, again, side] {
        if (asUtf8 != nullptr && box->clickedButton() == asUtf8) {
            TableSession::SaveOptions utf8 = again;
            utf8.replaceUnrepresentable = false;
            utf8.asUtf8 = true;
            m_session.save(side, utf8);
        } else if (proceed != nullptr && box->clickedButton() == proceed) {
            m_session.save(side, again);
        } else {
            finishSave(side, false);
        }
    });
    box->open();
}

CloseAnswer TableCompareView::saveBeforeClose()
{
    // Later, because the answer is the save's, and that runs on another thread.
    QMetaObject::invokeMethod(
        this,
        [this] {
            QList<TableSide> edited;
            for (const TableSide side : bothSides) {
                if (m_session.isModified(side)) {
                    edited.append(side);
                }
            }
            saveSides(edited, [this](bool saved) {
                // What was edited while it was saved is asked about as well; Later answers by itself.
                const CloseAnswer answer = saved ? queryClose() : CloseAnswer::Stay;
                if (answer != CloseAnswer::Later) {
                    emit closeDecided(answer == CloseAnswer::Close);
                }
            });
        },
        Qt::QueuedConnection);
    return CloseAnswer::Later;
}

void TableCompareView::askAboutChange(TableSide side, bool deleted)
{
    const QString path = m_session.side(side).path;
    if (deleted) {
        m_message->showLasting(tr("Another program deleted or moved this file: %1").arg(path));
        return;
    }
    const bool isEdited = m_session.isModified(side);
    QMessageBox* box = newBox(
        this, QMessageBox::Question, tr("File Changed"),
        (isEdited ? tr("Another program changed this file:\n%1\n\nRead it again? Your own changes of it are lost then.")
                  : tr("Another program changed this file:\n%1\n\nRead it again?"))
            .arg(path));
    box->setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    box->setDefaultButton(isEdited ? QMessageBox::No : QMessageBox::Yes);
    connect(box, &QMessageBox::finished, this, [this, side, path](int answer) {
        if (answer == QMessageBox::Yes && m_session.side(side).path == path) {
            m_rowAfterReload = grid(TableSide::Left).topRow();
            m_session.reload(side);
        }
    });
    box->open();
}

// What is on disk was compared: edits that are not saved do not count.
void TableCompareView::reportResult()
{
    const bool areFiles =
        !m_session.side(TableSide::Left).path.isEmpty() && !m_session.side(TableSide::Right).path.isEmpty();
    if (!areFiles || !m_session.isCurrent() || !m_session.hasBothSides() || m_session.isModified()) {
        return;
    }
    DifferenceKind kind = DifferenceKind::Same;
    for (const TableSheetComparison& sheet : m_session.comparison()) {
        kind = std::max(kind, sheet.kind());
        if (sheet.place.left < 0 || sheet.place.right < 0) {
            kind = DifferenceKind::Important;
        }
    }
    emit filesCompared(kind == DifferenceKind::Same          ? FilesCompared::Same
                           : kind == DifferenceKind::Important ? FilesCompared::Different
                                                               : FilesCompared::OnlyUnimportantDifferences);
}

DifferenceFiles* TableCompareView::differenceFiles() const
{
    return dynamic_cast<DifferenceFiles*>(parentView());
}

void TableCompareView::goToFiles(bool forward)
{
    DifferenceFiles* files = differenceFiles();
    if (files != nullptr && files->hasDifferenceFiles(*this, forward, m_nextOptions.onlyCurrentFolder)) {
        files->openDifferenceFiles(*this, forward, m_nextOptions.onlyCurrentFolder);
    } else {
        QApplication::beep();
        m_message->showText(tr("There are no more files with differences."));
    }
}

void TableCompareView::copyFileAndNext(TableSide from)
{
    if (!m_editor.copyFile(from)) {
        QApplication::beep();
        m_message->showText(tr("The tables of these files differ in their sheets or in how they are written; copy their rows instead."));
        return;
    }
    const TableSide to = otherSide(from);
    if (!m_session.isModified(to)) {
        goToFiles(true);
        return;
    }
    save(to, false, [this](bool saved) {
        if (saved) {
            goToFiles(true);
        }
    });
}

void TableCompareView::openOther(SessionType type, const QStringList& paths)
{
    SessionRecord record;
    record.type = type;
    record.paths = paths;
    services().openSession(record, SessionOrigin::New, this);
}

void TableCompareView::rememberPaths()
{
    for (const TableSide side : {TableSide::Right, TableSide::Left}) {
        if (m_session.side(side).state == TableSession::FileState::Loaded) {
            addToFileHistory(services().settings(), m_session.side(side).path);
        }
    }
    const QStringList history = loadFileHistory(services().settings());
    for (const TableSide side : bothSides) {
        panel(side).setHistory(history);
    }
}

// Of one side, or of both when none is given.
void TableCompareView::chooseFormat(std::optional<TableSide> side, const QString& id)
{
    TableSessionSettings settings = m_session.settings();
    if (!side) {
        settings.rightFormatSameAsLeft = true;
        settings.sides[0].formatId = id;
    } else {
        if (settings.rightFormatSameAsLeft) {
            settings.sides[1].formatId = settings.sides[0].formatId;
            settings.rightFormatSameAsLeft = false;
        }
        settings.sides[size_t(*side)].formatId = id;
    }
    applySettings(settings);
}

void TableCompareView::fillFormats(std::optional<TableSide> side, QMenu& menu)
{
    menu.clear();
    const TableSide shown = side.value_or(m_cursor.side());
    const TableSession::Side& own = m_session.side(shown);
    connect(menu.addAction(tr("&Edit...")), &QAction::triggered, this,
            [this, id = own.format.id] { openFileFormats(this, id); });
    menu.addSeparator();
    const QString current = m_session.settings().formatId(int(shown));
    const auto add = [&](QString text, const QString& id) {
        QAction* action = menu.addAction(text.replace(QLatin1Char('&'), QLatin1String("&&")));
        action->setCheckable(true);
        action->setChecked(id == current);
        connect(action, &QAction::triggered, this, [this, side, id] { chooseFormat(side, id); });
    };
    add(detectedTableFormat(own.path), QString());
    for (const FileFormat& format : tableFormats()) {
        add(format.name, format.id);
    }
}

} // namespace chrono_compare
