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

#include "textedit/text_edit_view.h"

#include "formats/file_format_library.h"
#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "remote/remote_address.h"
#include "settings/exact_font.h"
#include "settings/scaled_sizes.h"
#include "text/find_panel.h"
#include "text/go_to_dialog.h"
#include "text/grammar_syntax_source.h"
#include "text/syntax_refresher.h"
#include "text/text_pane.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"
#include "textcompare/text_compare_command_ids.h"
#include "textcompare/text_pane_commands.h"
#include "textcompare/text_side_panel.h"
#include "textedit/find_in_files_dialog.h"
#include "textedit/text_edit_command_ids.h"
#include "places/open_externally.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QFontDialog>
#include <QMenu>
#include <QMessageBox>
#include <QSettings>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// text_edit_view.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Opens files in archives with their application
// v0.1.23: Every size follows the scale
// v0.0.16: Initial release

namespace chrono_compare {

namespace ids = text_command_ids;

namespace {

const SessionViewRegistrar<TextEditView> registrar(SessionType::TextEdit);

constexpr int diskCheckMilliseconds = 3000;
constexpr int quietMilliseconds = 400;
const QString findHistoryKey = QStringLiteral("file-views/find-history");
const QString replaceHistoryKey = QStringLiteral("file-views/replace-history");

} // namespace

TextEditView::TextEditView(FrameServices& services, QWidget* parent)
    : SessionView(SessionType::TextEdit, services, parent)
    , m_file(new TextFileSide(services.settings(), this))
    , m_rows(new LineRowModel(m_file->document(), this))
    , m_syntax(new GrammarSyntaxSource(m_file->document(), this))
    , m_refresher(new SyntaxRefresher(m_file->document(), *m_syntax, this))
    , m_panel(new TextSidePanel(*m_file, *m_rows))
    , m_finder(new TextFinder(this))
    , m_findPanel(nullptr)
    , m_message(new MessageStrip)
{
    m_finder->addPane(pane());
    m_findPanel = new FindPanel(*m_finder, {});
    m_findPanel->setHistory(services.settings().value(findHistoryKey).toStringList(),
                            services.settings().value(replaceHistoryKey).toStringList());
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(layout, 2);
    layout->addWidget(m_panel, 1);
    layout->addWidget(m_findPanel);
    layout->addWidget(m_message);
    m_panel->setHistory(loadFileHistory(services.settings()));
    buildPane();

    connect(m_file, &TextFileSide::changed, this, [this] {
        showFileState();
        emit titleChanged();
        announce();
    });
    connect(m_file, &TextFileSide::loaded, this, [this] {
        showFileState();
        if (m_loadTime.isValid()) {
            m_loadSeconds = double(m_loadTime.elapsed()) / 1000;
            m_loadTime.invalidate();
        }
        if (const std::optional<TextPosition> place = std::exchange(m_goTo, std::nullopt)) {
            pane().goTo(place->line, place->column);
        }
        announce();
    });
    connect(m_file, &TextFileSide::loadProgress, this, [this](int percent) {
        if (m_loadTime.isValid() && m_loadTime.elapsed() > quietMilliseconds) {
            m_panel->overlay().showProgress(tr("Loading..."), percent);
        }
    });
    connect(m_file, &TextFileSide::changedOnDisk, this, &TextEditView::onChangedOnDisk);
    connect(&m_file->document(), &TextDocument::modifiedChanged, this, [this] {
        emit titleChanged();
        announce();
    });
    connect(&m_file->document(), &TextDocument::historyChanged, this, &TextEditView::announce);
    connect(m_findPanel, &FindPanel::closed, this, [this] {
        pane().setFocus();
        this->services().settings().setValue(findHistoryKey, m_findPanel->findHistory());
        this->services().settings().setValue(replaceHistoryKey, m_findPanel->replaceHistory());
    });
    connect(&TextViewOptionsNotifier::instance(), &TextViewOptionsNotifier::changed, this, &TextEditView::applyOptions);
    connect(&FileFormatLibrary::instance(), &FileFormatLibrary::changed, this, [this] {
        if (std::exchange(m_waitingForFormats, false)) {
            load();
        } else {
            m_file->setFormat(textFormatFor(m_settings, {m_path}, 0));
            showFileState();
        }
    });
    m_diskTimer.setInterval(diskCheckMilliseconds);
    connect(&m_diskTimer, &QTimer::timeout, this, [this] {
        if (isVisible() && isActiveWindow()) {
            m_file->checkDisk();
        }
    });
    m_diskTimer.start();
    m_announceTimer.setSingleShot(true);
    connect(&m_announceTimer, &QTimer::timeout, this, [this] {
        emit commandsChanged();
        emit statusTextsChanged();
    });
    m_state = TextViewState::load(services.settings());
    applyOptions();
    showFileState();
    setFocusProxy(&pane());
}

TextEditView::~TextEditView()
{
    m_file->disconnect(this);
    m_file->document().disconnect(this);
    // The search of its window reaches into this view.
    delete m_findInFiles;
}

TextPane& TextEditView::pane() const
{
    return m_panel->pane();
}

void TextEditView::buildPane()
{
    pane().setSyntaxSource(m_syntax);
    connect(&pane(), &TextPane::selectionChanged, this, &TextEditView::announce);
    connect(&pane(), &TextPane::overwritingChanged, this, &TextEditView::announce);
    connect(&pane(), &TextPane::contextMenuRequested, this, [this](const QPoint& position) {
        static const QList<QStringList> groups{{ids::increaseIndent, ids::decreaseIndent},
                                               {ids::cut, ids::copy, ids::paste, ids::deleteSelection},
                                               {ids::selectAll},
                                               {ids::openFile, ids::openWith, ids::saveFile, ids::saveFileAs}};
        createContextMenu(this, *this, type(), groups, [this] { announce(); })->popup(position);
    });
    connect(m_panel, &TextSidePanel::pathEntered, this, [this](const QString& path) {
        openPath(path);
        pane().setFocus();
    });
    connect(m_panel, &TextSidePanel::openClicked, this, &TextEditView::browse);
    connect(m_panel, &TextSidePanel::openClipboardClicked, this, [this] { runFileCommand(ids::openClipboard); });
    connect(m_panel, &TextSidePanel::saveClicked, this, &TextEditView::save);
    connect(m_panel, &TextSidePanel::filesDropped, this, [this](const QStringList& paths) { openPath(paths.first()); });
    connect(m_panel, &TextSidePanel::formatMenuAboutToShow, this, [this](QMenu* menu) { fillFormatMenu(*menu); });
    connect(m_panel, &TextSidePanel::encodingMenuAboutToShow, this, [this](QMenu* menu) { fillEncodingMenu(*menu); });
    connect(&m_panel->overlay(), &PaneOverlay::cancelClicked, m_file, &TextFileSide::cancel);
}

SessionRecord TextEditView::sessionRecord() const
{
    SessionRecord record = SessionView::sessionRecord();
    record.paths = m_path.isEmpty() ? QStringList() : QStringList{m_path};
    m_settings.store(record.settings);
    return record;
}

void TextEditView::openRecord(const SessionRecord& record)
{
    m_settings = TextSessionSettings::fromMap(record.settings);
    m_path = record.paths.value(0);
    SessionView::openRecord(record);
    load();
}

QString TextEditView::title() const
{
    return m_path.isEmpty() ? SessionView::title() : QFileInfo(m_path).fileName();
}

QList<StatusText> TextEditView::statusTexts() const
{
    const QString time = m_loadSeconds < 0 ? QString()
                                           : tr("Load time: %1 seconds").arg(QLocale().toString(m_loadSeconds, 'f', 2));
    return {{pane().isOverwriting() ? tr("Overwrite") : tr("Insert"), 1}, {time, 6}};
}

void TextEditView::load()
{
    if (!FileFormatLibrary::instance().isLoaded()) {
        m_waitingForFormats = true;
        return;
    }
    const FileFormat format = textFormatFor(m_settings, {m_path}, 0);
    if (m_path.isEmpty()) {
        // A new text, saved under a name of its own.
        m_file->setText({}, {}, format);
        return;
    }
    addToFileHistory(services().settings(), m_path);
    m_panel->setHistory(loadFileHistory(services().settings()));
    m_loadTime.start();
    m_file->load({.path = m_path, .format = format, .encoding = m_settings.sides[0].encoding});
}

void TextEditView::showFileState()
{
    if (m_file->state() == TextFileSide::State::Failed) {
        m_panel->overlay().showMessage(
            m_file->error().kind == FileErrorKind::Cancelled
                ? tr("Reading the file was cancelled.")
                : tr("This file could not be read:\n%1\n\n%2").arg(m_file->path(), m_file->error().reason));
    } else if (m_file->state() == TextFileSide::State::Ready) {
        m_panel->overlay().hide();
    }
    m_refresher->setGrammar(m_file->format().text.grammar);
    pane().setReadOnly(!m_file->canBeEdited());
    m_findPanel->setReplaceAllowed(!pane().isReadOnly());
    m_panel->showFile();
    applyState();
}

void TextEditView::applyOptions()
{
    m_options = TextEditingOptions::load(services().settings());
    TextPaneSettings settings = pane().settings();
    settings.font = loadEditorFont(services().settings());
    pane().setSettings(settings);
    applyColors();
    applyState();
}

void TextEditView::applyColors()
{
    pane().setColors(loadTextColors(services().settings(), palette()));
}

void TextEditView::applyState()
{
    TextPaneSettings settings = pane().settings();
    const TextFormatSettings& format = m_file->format().text;
    settings.tabStop = std::max(1, format.tabStop);
    settings.insertSpaces = format.insertSpaces;
    settings.autoIndent = m_options.autoIndent;
    settings.backspaceUnindents = m_options.backspaceUnindents;
    settings.visibleWhitespace = m_state.visibleWhitespace;
    settings.lineNumbers = m_state.lineNumbers;
    settings.syntaxHighlighting = m_state.syntaxHighlighting;
    settings.wordWrap = m_state.wordWrap;
    pane().setSettings(settings);
    m_panel->setInfoVisible(m_state.fileInfo);
    announce();
}

void TextEditView::changeEvent(QEvent* event)
{
    SessionView::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && m_findPanel != nullptr) {
        applyColors();
    } else if (event->type() == QEvent::ActivationChange && isActiveWindow() && isVisible()) {
        m_file->checkDisk();
    }
}

void TextEditView::showEvent(QShowEvent* event)
{
    SessionView::showEvent(event);
    m_file->checkDisk();
}

void TextEditView::announce()
{
    m_announceTimer.start(0);
}

void TextEditView::goToLine(int line, int column)
{
    if (m_file->state() == TextFileSide::State::Ready && !m_waitingForFormats) {
        pane().goTo(line, column);
        pane().setFocus();
    } else {
        m_goTo = TextPosition{line, column};
    }
}

void TextEditView::afterSaving(const std::function<void()>& then)
{
    if (!m_file->isModified()) {
        then();
        return;
    }
    auto* box = new QMessageBox(QMessageBox::Warning, tr("Save Changes"),
                                tr("%1 has changes that are not saved. Save them?").arg(title()),
                                QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    box->setDefaultButton(QMessageBox::Save);
    connect(box, &QMessageBox::finished, this, [this, then](int answer) {
        if (answer == QMessageBox::Save) {
            m_file->save(this, m_file->path(), [this, then](bool ok) {
                if (ok) {
                    saved();
                    then();
                }
            });
        } else if (answer == QMessageBox::Discard) {
            then();
        } else {
            m_panel->showFile();
        }
    });
    box->open();
}

void TextEditView::saved()
{
    if (m_path != m_file->path()) {
        m_path = m_file->path();
        addToFileHistory(services().settings(), m_path);
        // The new name can ask for another format.
        m_file->setFormat(textFormatFor(m_settings, {m_path}, 0));
        showFileState();
        emit titleChanged();
    }
}

void TextEditView::save()
{
    m_file->save(this, m_file->path(), [this](bool ok) {
        if (ok) {
            saved();
        }
    });
}

CloseAnswer TextEditView::saveBeforeClose()
{
    QMetaObject::invokeMethod(
        this, [this] { m_file->save(this, m_file->path(), [this](bool ok) { emit closeDecided(ok); }); },
        Qt::QueuedConnection);
    return CloseAnswer::Later;
}

void TextEditView::openPath(const QString& path)
{
    const QString absolute = path.isEmpty() ? path : remote::absolutePath(path);
    afterSaving([this, absolute] {
        m_path = absolute;
        load();
        emit titleChanged();
    });
}

void TextEditView::browse()
{
    auto* dialog = new QFileDialog(this, tr("Open File"), m_path.isEmpty() ? QString() : remote::parentOf(remote::absolutePath(m_path)));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    connect(dialog, &QFileDialog::fileSelected, this, &TextEditView::openPath);
    dialog->open();
}

void TextEditView::onChangedOnDisk(bool deleted)
{
    if (deleted) {
        m_message->showLasting(tr("Another program deleted or moved this file: %1").arg(m_file->path()));
        return;
    }
    const QString question = m_file->isModified()
        ? tr("Another program changed this file:\n%1\n\nRead it again? Your own changes of it are lost then.")
        : tr("Another program changed this file:\n%1\n\nRead it again?");
    auto* box = new QMessageBox(QMessageBox::Question, tr("File Changed"), question.arg(m_file->path()),
                                QMessageBox::Yes | QMessageBox::No, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    box->setDefaultButton(m_file->isModified() ? QMessageBox::No : QMessageBox::Yes);
    connect(box, &QMessageBox::finished, this, [this, path = m_path](int answer) {
        if (answer == QMessageBox::Yes && path == m_path) {
            load();
        }
    });
    box->open();
}

void TextEditView::readAs(const TextSessionSettings& settings)
{
    const FileFormat format = textFormatFor(settings, {m_path}, 0);
    const bool readAgain = !m_path.isEmpty()
        && (settings.sides[0].encoding != m_settings.sides[0].encoding
            || !(format.encoding == m_file->format().encoding) || !(format.conversion == m_file->format().conversion));
    const auto apply = [this, settings, format, readAgain] {
        m_settings = settings;
        if (readAgain) {
            load();
        } else {
            m_file->setFormat(format);
            showFileState();
        }
    };
    if (readAgain) {
        afterSaving(apply);
    } else {
        apply();
    }
}

void TextEditView::fillFormatMenu(QMenu& menu)
{
    fillTextFormatMenu(menu, m_settings.sides[0].formatId, m_path, this, m_file->format().id, [this](const QString& id) {
        TextSessionSettings settings = m_settings;
        settings.sides[0].formatId = id;
        readAs(settings);
    });
}

void TextEditView::fillEncodingMenu(QMenu& menu)
{
    fillTextEncodingMenu(menu, m_settings.sides[0].encoding, [this](const QString& encoding) {
        TextSessionSettings settings = m_settings;
        settings.sides[0].encoding = encoding;
        readAs(settings);
    });
}

std::optional<CommandState> TextEditView::commandState(const QString& id) const
{
    if (const std::optional<CommandState> state = paneCommandState(pane(), id)) {
        return state;
    }
    if (id == ids::openFile || id == ids::find || id == ids::findNext || id == ids::findPrevious || id == ids::goTo
        || id == ids::displayFont || id == edit_command_ids::findInFiles || id == edit_command_ids::font) {
        return CommandState{};
    }
    if (id == ids::replace) {
        return CommandState{.enabled = !pane().isReadOnly()};
    }
    if (id == ids::openWith) {
        return CommandState{.enabled = !m_path.isEmpty()};
    }
    if (id == ids::saveFile) {
        return CommandState{.enabled = m_file->isModified() && !m_file->isSaving()};
    }
    if (id == ids::saveFileAs) {
        return CommandState{.enabled = m_file->state() == TextFileSide::State::Ready && !m_file->isSaving()};
    }
    if (const auto value = viewSwitchOf(id)) {
        return CommandState{.checked = m_state.**value};
    }
    return std::nullopt;
}

bool TextEditView::runFileCommand(const QString& id)
{
    if (id == ids::openFile) {
        browse();
    } else if (id == ids::openClipboard) {
        afterSaving([this] {
            m_path.clear();
            m_file->setText(clipboardText(), tr("Clipboard"), textFormatFor(m_settings, {}, 0));
            emit titleChanged();
        });
    } else if (id == ids::saveFile) {
        save();
    } else if (id == ids::saveFileAs) {
        m_file->saveAs(this, [this](bool ok) {
            if (ok) {
                saved();
            }
        });
    } else {
        return false;
    }
    return true;
}

bool TextEditView::runSearchCommand(const QString& id)
{
    if (id == ids::find || id == ids::replace) {
        m_findPanel->open(id == ids::replace, m_options.findCurrentWord);
    } else if (id == ids::findNext || id == ids::findPrevious) {
        if (!m_finder->canFind()) {
            m_findPanel->open(false, m_options.findCurrentWord);
        } else if (id == ids::findNext) {
            m_finder->findNext();
        } else {
            m_finder->findPrevious();
        }
    } else if (id == ids::goTo) {
        auto* dialog = new GoToDialog(pane(), this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->open();
    } else if (id == edit_command_ids::findInFiles) {
        findInFiles();
    } else {
        return false;
    }
    return true;
}

void TextEditView::findInFiles()
{
    if (!m_findInFiles) {
        m_findInFiles = new FindInFilesDialog(services().settings(), this);
        m_findInFiles->setAttribute(Qt::WA_DeleteOnClose);
        connect(m_findInFiles, &FindInFilesDialog::lineChosen, this,
                [this](const QString& path, int line, int column) {
                    if (path == m_path) {
                        goToLine(line, column);
                        return;
                    }
                    SessionRecord record = services().sessionStore().defaults(SessionType::TextEdit);
                    record.type = SessionType::TextEdit;
                    record.paths = {path};
                    if (auto* view = qobject_cast<TextEditView*>(
                            services().openSession(record, SessionOrigin::New, this))) {
                        view->goToLine(line, column);
                    }
                });
    }
    const QString word = m_finder->suggestedText(m_options.findCurrentWord);
    m_findInFiles->prepare(word, m_path.isEmpty() ? QString() : QFileInfo(m_path).absolutePath());
    m_findInFiles->show();
    m_findInFiles->raise();
    m_findInFiles->activateWindow();
}

bool TextEditView::runViewCommand(const QString& id, bool checked)
{
    // What another view of text switched in the meantime stays.
    TextViewState state = TextViewState::load(services().settings());
    if (const auto value = viewSwitchOf(id)) {
        state.**value = m_state.**value = checked;
    } else if (id == ids::displayFont || id == edit_command_ids::font) {
        auto* dialog = new QFontDialog(pane().settings().font, this);
        hideExactFonts(*dialog);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &QFontDialog::fontSelected, this, [this](const QFont& font) {
            saveEditorFont(services().settings(), font);
            TextViewOptionsNotifier::instance().notify();
        });
        dialog->open();
        return true;
    } else {
        return false;
    }
    state.save(services().settings());
    applyState();
    return true;
}

bool TextEditView::runCommand(const QString& id, bool checked)
{
    const bool done = runFileCommand(id) || runPaneCommand(pane(), id) || runSearchCommand(id)
        || runViewCommand(id, checked);
    if (done) {
        announce();
    }
    return done;
}

void TextEditView::fillCommandMenu(const QString& id, QMenu& menu)
{
    if (id == ids::openWith) {
        QAction* associated = menu.addAction(tr("&Associated Application"));
        connect(associated, &QAction::triggered, this,
                [this, path = m_path] { openWithApplication(path, this); });
        menu.addSeparator();
        QAction* patch = menu.addAction(tr("Text &Patch"));
        patch->setEnabled(SessionViewRegistry::instance().isAvailable(SessionType::TextPatch));
        connect(patch, &QAction::triggered, this, [this] {
            SessionRecord record;
            record.type = SessionType::TextPatch;
            record.paths = {m_path};
            services().openSession(record, SessionOrigin::New, this);
        });
    } else if (id == edit_command_ids::font) {
        const QFont font = pane().settings().font;
        menu.addAction(QStringLiteral("%1, %2").arg(font.family()).arg(font.pointSizeF()))->setEnabled(false);
        menu.addSeparator();
        connect(menu.addAction(tr("&Display Font...")), &QAction::triggered, this,
                [this] { runViewCommand(ids::displayFont, false); });
    }
}

} // namespace chrono_compare
