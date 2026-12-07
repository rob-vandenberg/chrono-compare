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

#include "folders/folder_compare_view.h"

#include "places/archive_passwords.h"

#include "folders/folder_contents.h"
#include "formats/file_format_library.h"
#include "folders/folder_log_panel.h"
#include "folders/folder_session_record.h"
#include "folders/folder_settings_tabs.h"
#include "folders/local_folder_source.h"
#include "folders/other_filter_dialog.h"
#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "remote/credentials.h"
#include "remote/trust.h"
#include "sessions/child_session_settings.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "textcompare/text_rules_comparer.h"

#include <QEvent>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSplitter>
#include <QStorageInfo>
#include <QVBoxLayout>
#include <QtConcurrentRun>

#include <pwd.h>
#include <unistd.h>

#include <mutex>

// --- Version ------------------------------------------------------------
// folder_compare_view.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Asks again for the password of an archive
// v0.1.23: Every size follows the scale
// v0.0.15: Rules-based comparison with the formats of the session
// v0.0.13: The summary counts only; nothing is made of each line
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

constexpr int summaryMilliseconds = 30;
constexpr int statusMilliseconds = 100;
constexpr const char* logShownKey = "folder-view/log-shown";

const SessionViewRegistrar<FolderCompareView> registrar(
    SessionType::FolderCompare, [](QWidget* parent) { return createFolderSettingsTabs(parent); });

// Asks the disk, so never on the GUI thread.
QString freeSpaceText(const QString& folder)
{
    const QStorageInfo storage(folder);
    if (!storage.isValid() || !storage.isReady()) {
        return {};
    }
    return FolderCompareView::tr("%1 free on %2").arg(shortSizeText(storage.bytesAvailable()), storage.rootPath());
}

QString userName()
{
    const QString user = qEnvironmentVariable("USER");
    return user.isEmpty() ? QString::number(getuid()) : user;
}

int milliseconds(const HandlingSettings& handling)
{
    const int unit = handling.refreshUnit == RefreshUnit::Seconds  ? 1
                   : handling.refreshUnit == RefreshUnit::Minutes ? 60
                                                                  : 3600;
    constexpr qint64 longest = 24LL * 3600 * 1000;
    return static_cast<int>(std::min<qint64>(longest, 1000LL * unit * handling.refreshInterval));
}

} // namespace

FolderCompareView::FolderCompareView(FrameServices& services, QWidget* parent)
    : FolderCompareView(SessionType::FolderCompare, services, parent)
{
}

FolderCompareView::FolderCompareView(SessionType type, FrameServices& services, QWidget* parent)
    : SessionView(type, services, parent)
    , m_comparison(type == SessionType::FolderMerge ? FolderComparison::Kind::Merge
                                                    : FolderComparison::Kind::Compare)
    , m_model(m_comparison)
    , m_selection(m_model)
    , m_display(new FolderDisplay(m_model, m_selection, services.settings()))
    , m_log(new FolderLogPanel)
    , m_filtersBar(new QWidget)
    , m_filtersLabel(new QLabel)
{
    setFolderPresetSettings(services.settings());
    auto* filtersLayout = new QHBoxLayout(m_filtersBar);
    setScaledMargins(filtersLayout, {6, 2, 6, 2});
    auto* filtersButton = new QPushButton(tr("&Other Filters..."));
    filtersLayout->addWidget(m_filtersLabel, 1);
    filtersLayout->addWidget(filtersButton);
    m_filtersBar->hide();
    auto* top = new QWidget;
    auto* topLayout = new QVBoxLayout(top);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(0);
    topLayout->addWidget(m_display, 1);
    topLayout->addWidget(m_filtersBar);
    auto* splitter = new QSplitter(Qt::Vertical);
    splitter->addWidget(top);
    splitter->addWidget(m_log);
    splitter->setStretchFactor(0, 1);
    splitter->setCollapsible(0, false);
    splitter->setSizes({scaledSize(1000), scaledSize(95)});
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(splitter);
    setFocusProxy(m_display);

    m_display->tree().setColumns(FolderColumns::load(services.settings()));
    m_log->setVisible(services.settings().value(QLatin1String(logShownKey), true).toBool());
    applyScheme();
    connect(filtersButton, &QPushButton::clicked, this, [this] { editSettings(otherFiltersTab()); });
    m_summaryTimer.setSingleShot(true);
    m_summaryTimer.setInterval(summaryMilliseconds);
    connect(&m_summaryTimer, &QTimer::timeout, this, &FolderCompareView::summarize);
    m_statusTimer.setSingleShot(true);
    m_statusTimer.setInterval(statusMilliseconds);
    connect(&m_statusTimer, &QTimer::timeout, this, &SessionView::statusTextsChanged);
    connect(&m_refreshTimer, &QTimer::timeout, &m_comparison, &FolderComparison::refreshAll);
    connectDisplay();
    connectComparison();
    registerCommands();
    m_log->add(tr("Username: %1").arg(userName()));
}

FolderCompareView::~FolderCompareView()
{
    // It would tell of its end to what is left of the view.
    delete m_settingsDialog;
    // The parts report to each other while they end.
    m_model.disconnect();
    m_selection.disconnect();
    m_comparison.disconnect();
}

void FolderCompareView::connectDisplay()
{
    FolderTreeView& tree = m_display->tree();
    connect(&tree, &FolderTreeView::activated, this, &FolderCompareView::activate);
    connect(&tree, &FolderTreeView::menuRequested, this, &FolderCompareView::showContextMenu);
    connect(&tree, &FolderTreeView::deleteRequested, this, [this] { runOperation(FileOperation::Delete); });
    connect(&tree, &FolderTreeView::upRequested, this, [this] { goUp(true, true); });
    connect(&tree, &FolderTreeView::picked, this, [this](const FolderNode* node, SideMark sides) {
        const std::function<void(Item)> then = std::exchange(m_whenPicked, nullptr);
        const Side side = sides.left && node->has(Side::Left) ? Side::Left : Side::Right;
        if (then && node->has(side)) {
            then({node, side});
        }
    });
    connect(&m_display->header(), &FolderHeader::sortRequested, this, &FolderCompareView::sortBy);
    connect(&m_display->header(), &FolderHeader::menuRequested, this, &FolderCompareView::showColumnsMenu);
    connect(&m_display->header(), &FolderHeader::columnsChanged, this, [this](const FolderColumns& columns) {
        m_display->tree().setColumns(columns);
        m_display->header().update();
        columns.save(services().settings());
    });
    connect(m_display, &FolderDisplay::pathsDropped, this, &FolderCompareView::dropPaths);
    connect(m_display, &FolderDisplay::itemsDropped, this, &FolderCompareView::dropItems);
    connect(&tree, &FolderTreeView::dragRequested, this, &FolderCompareView::dragSelection);
    for (const Side side : {Side::Left, Side::Right}) {
        FolderPathBar& bar = m_display->pathBar(side);
        connect(&bar, &FolderPathBar::pathEntered, this, [this] { pathsEntered(); });
        connect(&bar, &FolderPathBar::browseRequested, this, [this, side] { browse(side); });
        connect(&bar, &FolderPathBar::browseUsingProfileRequested, this, [this, side] { browseUsingProfile(side); });
        connect(&bar, &FolderPathBar::upRequested, this,
                [this, side] { goUp(side == Side::Left, side == Side::Right); });
        connect(&bar, &FolderPathBar::upBothRequested, this, [this] { goUp(true, true); });
        connect(&bar, &FolderPathBar::backRequested, this, [this] { goInHistory(-1); });
        connect(&bar, &FolderPathBar::forwardRequested, this, [this] { goInHistory(1); });
        connect(&bar, &FolderPathBar::backMenuRequested, this,
                [this](const QPoint& position) { showHistoryMenu(position, true); });
        connect(&bar, &FolderPathBar::forwardMenuRequested, this,
                [this](const QPoint& position) { showHistoryMenu(position, false); });
    }
}

void FolderCompareView::pathsEntered()
{
    setBaseFolders({cleanFolder(m_display->pathBar(Side::Left).path()),
                    cleanFolder(m_display->pathBar(Side::Right).path())});
    m_display->setFocus();
}

void FolderCompareView::connectComparison()
{
    connect(&m_model, &FolderRowModel::changed, this, &FolderCompareView::onRowsChanged);
    connect(&m_selection, &FolderSelection::changed, this, [this] {
        if (!m_summaryTimer.isActive()) {
            m_summaryTimer.start();
        }
    });
    connect(&m_comparison, &FolderComparison::message, m_log, &FolderLogPanel::add);
    connect(&m_comparison, &FolderComparison::scanningChanged, this, [this](bool scanning) {
        if (!scanning) {
            askFreeSpace();
        }
        emit commandsChanged();
        emit statusTextsChanged();
    });
    connect(&m_comparison, &FolderComparison::comparisonsLeftChanged, this, [this](int count) {
        if (count > 0 && !m_contentTimer.isValid()) {
            m_contentTimer.start();
            emit commandsChanged();
        } else if (count == 0 && m_contentTimer.isValid()) {
            if (m_comparesContents && !m_comparison.isScanning()) {
                m_log->add(tr("Background content comparison completed in %1 seconds")
                               .arg(QLocale().toString(static_cast<double>(m_contentTimer.elapsed()) / 1000, 'f', 2)));
                m_comparesContents = false;
            }
            m_contentTimer.invalidate();
            emit commandsChanged();
        }
        // The number changes with every file.
        if (!m_statusTimer.isActive()) {
            m_statusTimer.start();
        }
    });
}

void FolderCompareView::applyScheme()
{
    const FolderColorScheme scheme = FolderColorScheme::load(services().settings(), palette());
    m_display->tree().setScheme(scheme);
    m_log->setScheme(scheme);
    const QString stored = services().settings().value(QStringLiteral("folder-colors/font")).toString();
    QFont font;
    if (!stored.isEmpty()) {
        font.fromString(stored);
        font = scaledFont(font);
    }
    m_display->tree().setFont(font);
    m_display->header().setFont(font);
    m_log->setFont(font);
}

void FolderCompareView::changeEvent(QEvent* event)
{
    SessionView::changeEvent(event);
    // Another theme.
    if (event->type() == QEvent::PaletteChange) {
        applyScheme();
    }
}

SessionRecord FolderCompareView::sessionRecord() const
{
    SessionRecord record = SessionView::sessionRecord();
    storeFolderSettings(m_settings, record);
    return record;
}

void FolderCompareView::openRecord(const SessionRecord& record)
{
    m_settings = folderSettingsOf(record);
    for (const Side side : {Side::Left, Side::Right}) {
        m_settings.sides[index(side)].folder = cleanFolder(m_settings.sides[index(side)].folder);
    }
    m_settings.sides[index(Side::Center)].folder = cleanFolder(m_settings.sides[index(Side::Center)].folder);
    m_settings.output.folder = cleanFolder(m_settings.output.folder);
    SessionView::openRecord(record);
    showSettings();
    loadBaseFolders();
    if (baseFolders() == BaseFolders{}) {
        m_display->pathBar(Side::Left).focusPath();
    }
}

void FolderCompareView::applyRecord(const SessionRecord& record)
{
    FolderSettings settings = folderSettingsOf(record);
    settings.view.suppressFilters = m_settings.view.suppressFilters;
    SessionView::applyRecord(record);
    applySettings(settings);
    fillFilterEdit();
    emit titleChanged();
}

BaseFolders FolderCompareView::baseFolders() const
{
    return {m_settings.sides[index(Side::Left)].folder, m_settings.sides[index(Side::Right)].folder,
            m_settings.sides[index(Side::Center)].folder, m_settings.output.folder};
}

void FolderCompareView::setBaseFolders(const BaseFolders& folders)
{
    m_settings.sides[index(Side::Left)].folder = folders.left;
    m_settings.sides[index(Side::Right)].folder = folders.right;
    m_settings.sides[index(Side::Center)].folder = folders.center;
    m_settings.output.folder = folders.output;
    loadBaseFolders();
    emit titleChanged();
}

void FolderCompareView::loadBaseFolders()
{
    const BaseFolders folders = baseFolders();
    m_display->pathBar(Side::Left).setPath(folders.left);
    m_display->pathBar(Side::Right).setPath(folders.right);
    onBaseFoldersShown();
    if (folders != BaseFolders{}) {
        m_history.add(folders);
    }
    m_display->pathBar(Side::Right).setHistoryState(m_history.canGoBack(), m_history.canGoForward());
    startComparison();
}

std::shared_ptr<const RulesComparer> FolderCompareView::makeRules() const
{
    FileFormatFinderSource formats = [] { return FileFormatLibrary::instance().finderWhenLoaded(); };
    if (!m_settings.formatOverrides.isEmpty()) {
        // Made once, when it is first asked for, on the thread that compares.
        struct Own
        {
            std::once_flag once;
            std::shared_ptr<const FileFormatFinder> finder;
        };
        formats = [own = std::make_shared<Own>(), overrides = m_settings.formatOverrides] {
            std::call_once(own->once, [&] {
                FileFormatLibrary::instance().finderWhenLoaded();
                own->finder = std::make_shared<FileFormatFinder>(FileFormatLibrary::instance().allFormats(), overrides);
            });
            return own->finder;
        };
    }
    return makeTextRulesComparer(formats, TextSessionSettings::fromMap(m_rulesSettings));
}

void FolderCompareView::updateRules()
{
    SessionRecord child;
    child.type = SessionType::TextCompare;
    const QVariantMap rules =
        withChildSettings(SessionView::sessionRecord(), child, services().sessionStore().defaults(child.type))
            .settings;
    if (m_rules != nullptr && m_rulesOverrides == m_settings.formatOverrides && m_rulesSettings == rules) {
        return;
    }
    m_rulesOverrides = m_settings.formatOverrides;
    m_rulesSettings = rules;
    m_rules = makeRules();
    m_comparison.setRulesComparer(m_rules);
}

void FolderCompareView::startComparison()
{
    updateRules();
    places::passwords::forgetRefusals();
    remote::credentials::forgetRefusals();
    remote::trust::forgetRefusals();
    const BaseFolders folders = baseFolders();
    m_sources = {};
    if (!folders.left.isEmpty()) {
        m_sources[index(Side::Left)] = std::make_shared<LocalFolderSource>(folders.left);
    }
    if (!folders.right.isEmpty()) {
        m_sources[index(Side::Right)] = std::make_shared<LocalFolderSource>(folders.right);
    }
    if (!folders.center.isEmpty() && type() == SessionType::FolderMerge) {
        m_sources[index(Side::Center)] = std::make_shared<LocalFolderSource>(folders.center);
    }
    m_message.clear();
    m_selectFirst = true;
    m_selection.clear();
    m_model.collapseAll();
    if (m_settings.handling.expandWhenLoading) {
        m_model.setAutoOpen(m_settings.handling.expandOnlyWithDifferences ? FolderRowModel::AutoOpen::WithDifferences
                                                                          : FolderRowModel::AutoOpen::All);
    }
    m_comparesContents = m_settings.comparison.compareContents;
    if (folders != BaseFolders{}) {
        m_log->add(tr("Load comparison: %1 <-> %2").arg(folders.left, folders.right));
    }
    m_comparison.start(m_sources[index(Side::Left)], m_sources[index(Side::Right)], m_sources[index(Side::Center)],
                       comparisonSettings());
    askFreeSpace();
    emit commandsChanged();
}

// Puts what is not in the trees as the settings say.
void FolderCompareView::showSettings()
{
    m_display->header().setSort(m_settings.view.sort);
    fillFilterEdit();
    updateOtherFiltersBar();
    if (const int interval = milliseconds(m_settings.handling); interval > 0) {
        m_refreshTimer.start(interval);
    } else {
        m_refreshTimer.stop();
    }
    emit commandsChanged();
}

void FolderCompareView::applySettings(const FolderSettings& settings)
{
    const BaseFolders before = baseFolders();
    const bool otherFormats = settings.formatOverrides != m_settings.formatOverrides;
    if (settings.comparison.compareContents && !m_settings.comparison.compareContents) {
        m_comparesContents = true;
    }
    m_settings = settings;
    for (const Side side : {Side::Left, Side::Right}) {
        m_settings.sides[index(side)].folder = cleanFolder(m_settings.sides[index(side)].folder);
    }
    showSettings();
    if (baseFolders() != before) {
        setBaseFolders(baseFolders());
        return;
    }
    if (otherFormats) {
        // What was found by the other formats does not hold any more.
        startComparison();
        return;
    }
    m_comparison.setSettings(comparisonSettings());
    m_model.invalidate();
}

void FolderCompareView::updateOtherFiltersBar()
{
    QStringList texts;
    for (const OtherFilter& filter : std::as_const(m_settings.otherFilters)) {
        texts.append(describeOtherFilter(filter));
    }
    m_filtersLabel->setText(texts.join(QStringLiteral("; ")));
    m_filtersBar->setVisible(!texts.isEmpty());
}

void FolderCompareView::onRowsChanged()
{
    if (m_selectFirst && m_model.count() > 0) {
        m_selectFirst = false;
        m_selection.select(0, SideMark::all());
    }
}

// A file operation that still runs is ended first; what it was doing is left whole.
CloseAnswer FolderCompareView::queryClose()
{
    FileOperationRequests* requests = FileOperationRequests::instance();
    if (requests == nullptr || !requests->isRunning(this)) {
        return SessionView::queryClose();
    }
    const auto answer = QMessageBox::question(this, tr("File Operation"),
                                              tr("A file operation is still running. Cancel it and close?"),
                                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return CloseAnswer::Stay;
    }
    if (!requests->isRunning(this)) {
        return CloseAnswer::Close;
    }
    m_closesAfterOperation = true;
    requests->cancel(this);
    return CloseAnswer::Later;
}

void FolderCompareView::onOperationFinished(const QSet<QString>& changedFolders)
{
    refreshFolders(changedFolders);
    askFreeSpace();
    if (std::exchange(m_closesAfterOperation, false)) {
        // Not from within the operation's own last words.
        QTimer::singleShot(0, this, [this] { emit closeDecided(true); });
    }
}

void FolderCompareView::refreshFolders(const QSet<QString>& changedFolders)
{
    QSet<const FolderNode*> nodes;
    for (const Side side : allSides) {
        const QString base = m_settings.sides[index(side)].folder;
        if (base.isEmpty() || m_comparison.root() == nullptr) {
            continue;
        }
        const QString inside = base.endsWith(QLatin1Char('/')) ? base : base + QLatin1Char('/');
        for (const QString& folder : changedFolders) {
            if (folder != base && !folder.startsWith(inside)) {
                continue;
            }
            const FolderNode* nearest = m_comparison.root();
            findFolderNode(m_comparison, side, folder.mid(inside.size()), &nearest);
            nodes.insert(nearest);
        }
    }
    // A scan only answers later, so the lines stay while this runs.
    for (const FolderNode* node : std::as_const(nodes)) {
        m_comparison.refreshFolder(node);
    }
}

void FolderCompareView::summarize()
{
    SelectionSummary summary;
    summary.allIgnored = true;
    for (const FolderRow& row : m_model.rows()) {
        const FolderNode& node = *row.node;
        const bool isFile = !node.isFolder;
        if (isFile && node.has(Side::Left)) {
            ++summary.shownLeftFiles;
            summary.shownLeftBytes += node.entry(Side::Left)->size;
        }
        if (isFile && node.has(Side::Right)) {
            ++summary.shownRightFiles;
            summary.shownRightBytes += node.entry(Side::Right)->size;
        }
        const SideMark sides = m_selection.sidesOf(row);
        if (!sides.any()) {
            continue;
        }
        if (summary.rows == 0) {
            summary.firstIsOpen = row.isOpen;
        }
        ++summary.rows;
        ++(isFile ? summary.files : summary.folders);
        summary.allIgnored = summary.allIgnored && node.isIgnored;
        summary.anyPair = summary.anyPair || (node.has(Side::Left) && node.has(Side::Right));
        if (sides.left) {
            ++summary.left;
            summary.leftFiles += isFile ? 1 : 0;
            summary.leftFileBytes += isFile ? node.entry(Side::Left)->size : 0;
        }
        summary.center += sides.center ? 1 : 0;
        if (sides.right) {
            ++summary.right;
            summary.rightFiles += isFile ? 1 : 0;
            summary.rightFileBytes += isFile ? node.entry(Side::Right)->size : 0;
        }
    }
    summary.sides = summary.left + summary.right + summary.center;
    summary.allIgnored = summary.allIgnored && summary.rows > 0;
    m_summary = summary;
    onSummarized();
    emit statusTextsChanged();
    emit commandsChanged();
}

void FolderCompareView::showMessage(const QString& text)
{
    m_message = text;
    emit statusTextsChanged();
}

QList<StatusText> FolderCompareView::statusTexts() const
{
    const auto filesText = [this](int selected, qint64 selectedBytes, int shown, qint64 shownBytes) {
        if (selected > 0) {
            return tr("%1 file(s) selected, %2").arg(QLocale().toString(selected), shortSizeText(selectedBytes));
        }
        return tr("%1 file(s), %2").arg(QLocale().toString(shown), shortSizeText(shownBytes));
    };
    QString work = m_message;
    if (work.isEmpty() && m_comparison.isScanning()) {
        work = tr("Scanning...");
    } else if (work.isEmpty() && m_comparison.comparisonsLeft() > 0) {
        work = tr("%n file(s) to compare", nullptr, m_comparison.comparisonsLeft());
    }
    return {{filesText(m_summary.leftFiles, m_summary.leftFileBytes, m_summary.shownLeftFiles,
                       m_summary.shownLeftBytes),
             245},
            {work, 114},
            {m_freeSpace[index(Side::Left)], 278},
            {filesText(m_summary.rightFiles, m_summary.rightFileBytes, m_summary.shownRightFiles,
                       m_summary.shownRightBytes),
             245},
            {QString(), 114},
            {m_freeSpace[index(Side::Right)], 250}};
}

void FolderCompareView::askFreeSpace()
{
    for (const Side side : {Side::Left, Side::Right}) {
        const QString folder = m_settings.sides[index(side)].folder;
        if (folder.isEmpty()) {
            m_freeSpace[index(side)].clear();
            continue;
        }
        auto* watcher = new QFutureWatcher<QString>(this);
        connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, side, folder] {
            if (folder == m_settings.sides[index(side)].folder) {
                m_freeSpace[index(side)] = watcher->result();
                emit statusTextsChanged();
            }
            watcher->deleteLater();
        });
        watcher->setFuture(QtConcurrent::run(freeSpaceText, folder));
    }
}

} // namespace chrono_compare
