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

#include "tablecompare/table_settings_tabs.h"

#include "files/text_encoding.h"
#include "formats/format_buttons.h"
#include "settings/path_edit.h"
#include "tablecompare/table_column_dialog.h"
#include "tablecompare/table_formats.h"
#include "tablecompare/table_pairs_editor.h"
#include "tablecompare/table_rows_editor.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

// --- Version ------------------------------------------------------------
// table_settings_tabs.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

// Without open files there is nothing to count; as many columns can be handled then.
constexpr int columnsWithoutFile = 26;

QLabel* labelFor(const QString& text, QWidget* buddy)
{
    auto* label = new QLabel(text);
    label->setBuddy(buddy);
    return label;
}

QString columnLabel(int index, const TableSamples::Column& column)
{
    const QString text = column.name.isEmpty() ? column.sample : column.name;
    return text.isEmpty() ? columnLetter(index) : QStringLiteral("%1: %2").arg(columnLetter(index), text);
}

QList<TablePair> sheetPlaces(const TableSamples& samples, const TableSessionSettings& settings)
{
    std::array<QStringList, 2> names;
    for (size_t side = 0; side < names.size(); ++side) {
        for (const TableSamples::Sheet& sheet : samples.sides[side]) {
            names[side].append(sheet.name);
        }
    }
    return alignByNames(names[0], names[1], settings.sheetAlignment, settings.customSheets);
}

} // namespace

// Specs ---------------------------------------------------------------------

TableSpecsTab::TableSpecsTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_paths{new PathEdit(PathEdit::Kind::File), new PathEdit(PathEdit::Kind::File)}
    , m_disableEditing{new QCheckBox(tr("Disable editing")), new QCheckBox(tr("Disable editing"))}
    , m_description(new QPlainTextEdit)
{
    auto* swap = new QPushButton(tr("&Swap Sides"));
    connect(swap, &QPushButton::clicked, this, [this] {
        const QString left = m_paths[0]->path();
        m_paths[0]->setPath(m_paths[1]->path());
        m_paths[1]->setPath(left);
    });
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(labelFor(tr("&Left file:"), m_paths[0]));
    layout->addWidget(m_paths[0]);
    auto* between = new QHBoxLayout;
    between->addWidget(m_disableEditing[0]);
    between->addStretch(1);
    between->addWidget(swap);
    layout->addLayout(between);
    layout->addWidget(labelFor(tr("&Right file:"), m_paths[1]));
    layout->addWidget(m_paths[1]);
    layout->addWidget(m_disableEditing[1]);
    layout->addWidget(labelFor(tr("D&escription:"), m_description));
    m_description->setTabChangesFocus(true);
    layout->addWidget(m_description, 1);
}

void TableSpecsTab::load(const SessionRecord& record)
{
    const TableSessionSettings settings = TableSessionSettings::fromMap(record.settings);
    for (size_t side = 0; side < m_paths.size(); ++side) {
        m_paths[side]->setPath(record.paths.value(qsizetype(side)));
        m_disableEditing[side]->setChecked(settings.sides[side].disableEditing);
    }
    m_description->setPlainText(record.description);
}

void TableSpecsTab::store(SessionRecord& record) const
{
    TableSessionSettings settings = TableSessionSettings::fromMap(record.settings);
    record.paths.resize(2);
    for (size_t side = 0; side < m_paths.size(); ++side) {
        record.paths[qsizetype(side)] = m_paths[side]->path();
        settings.sides[side].disableEditing = m_disableEditing[side]->isChecked();
    }
    record.description = m_description->toPlainText();
    settings.store(record.settings);
}

// Format --------------------------------------------------------------------

TableFormatTab::TableFormatTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_formats{new QComboBox, new QComboBox}
    , m_same(new QCheckBox(tr("&Same as left file format")))
    , m_encodings{new QComboBox, new QComboBox}
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(labelFor(tr("&Left file format:"), m_formats[0]));
    layout->addWidget(m_formats[0]);
    layout->addWidget(labelFor(tr("&Right file format:"), m_formats[1]));
    layout->addWidget(m_formats[1]);
    layout->addWidget(m_same);
    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    layout->addWidget(line);
    layout->addWidget(labelFor(tr("L&eft encoding override:"), m_encodings[0]));
    layout->addWidget(m_encodings[0]);
    layout->addWidget(labelFor(tr("Ri&ght encoding override:"), m_encodings[1]));
    layout->addWidget(m_encodings[1]);
    layout->addStretch(1);
    connect(m_same, &QCheckBox::toggled, this, [this](bool same) {
        m_formats[1]->setEnabled(!same);
        if (same) {
            m_formats[1]->setCurrentIndex(m_formats[0]->currentIndex());
        }
    });
    connect(m_formats[0], &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_same->isChecked()) {
            m_formats[1]->setCurrentIndex(index);
        }
    });
    for (QComboBox* box : m_encodings) {
        box->addItem(tr("None"), QString());
    }
    // Which encodings there are is asked of the computer.
    QtConcurrent::run(&usualEncodings).then(this, [this](const QStringList& encodings) {
        for (QComboBox* box : m_encodings) {
            for (const QString& name : encodings) {
                if (box->findData(name) < 0) {
                    box->addItem(name, name);
                }
            }
        }
    });
}

void TableFormatTab::load(const SessionRecord& record)
{
    const TableSessionSettings settings = TableSessionSettings::fromMap(record.settings);
    for (size_t side = 0; side < m_formats.size(); ++side) {
        QComboBox* box = m_formats[side];
        box->clear();
        box->addItem(detectedTableFormat(record.paths.value(qsizetype(side))), QString());
        for (const FileFormat& format : tableFormats()) {
            box->addItem(format.name, format.id);
        }
        box->setCurrentIndex(std::max(0, box->findData(settings.formatId(int(side)))));

        QComboBox* encodings = m_encodings[side];
        const QString wanted = settings.sides[side].encoding;
        if (encodings->findData(wanted) < 0) {
            encodings->addItem(wanted, wanted);
        }
        encodings->setCurrentIndex(encodings->findData(wanted));
    }
    m_same->setChecked(settings.rightFormatSameAsLeft);
    m_formats[1]->setEnabled(!settings.rightFormatSameAsLeft);
}

void TableFormatTab::store(SessionRecord& record) const
{
    TableSessionSettings settings = TableSessionSettings::fromMap(record.settings);
    settings.rightFormatSameAsLeft = m_same->isChecked();
    for (size_t side = 0; side < m_formats.size(); ++side) {
        settings.sides[side].formatId = m_formats[side]->currentData().toString();
        settings.sides[side].encoding = m_encodings[side]->currentData().toString();
    }
    settings.store(record.settings);
}

// Sheets --------------------------------------------------------------------

TableSheetsTab::TableSheetsTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_pairs(new TablePairsEditor({tr("Left file"), tr("Right file")}))
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_pairs);
}

void TableSheetsTab::load(const SessionRecord& record)
{
    const TableSessionSettings settings = TableSessionSettings::fromMap(record.settings);
    const TableSamples samples = TableSamples::published(record.paths);
    TablePairsEditor::Items items;
    for (size_t side = 0; side < items.names.size(); ++side) {
        for (const TableSamples::Sheet& sheet : samples.sides[side]) {
            items.names[side].append(sheet.name);
            const QString number = QString::number(items.names[side].size());
            items.labels[side].append(sheet.name.isEmpty() ? number
                                                           : QStringLiteral("%1: %2").arg(number, sheet.name));
        }
        // Without open files the places the person gave stay as they are.
        for (const TablePair& pair : settings.customSheets) {
            const int place = side == 0 ? pair.left : pair.right;
            while (samples.sides[side].isEmpty() && items.names[side].size() <= place) {
                items.names[side].append(QString());
                items.labels[side].append(QString::number(items.names[side].size()));
            }
        }
    }
    m_pairs->setItems(items, settings.sheetAlignment, settings.customSheets);
}

void TableSheetsTab::store(SessionRecord& record) const
{
    TableSessionSettings settings = TableSessionSettings::fromMap(record.settings);
    settings.sheetAlignment = m_pairs->alignment();
    settings.customSheets =
        settings.sheetAlignment == TableNameAlignment::Custom ? m_pairs->custom() : QList<TablePair>();
    settings.customSheets.removeAll(TablePair());
    settings.store(record.settings);
}

// The settings of one sheet --------------------------------------------------

TablePerSheetTab::TablePerSheetTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_sheetRow(new QWidget)
    , m_sheet(new QComboBox)
{
    auto* layout = new QHBoxLayout(m_sheetRow);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(labelFor(tr("S&heet:"), m_sheet));
    layout->addWidget(m_sheet, 1);
    connect(m_sheet, &QComboBox::activated, this, [this](int index) {
        if (index != m_shown) {
            takeSheet();
            m_shown = index;
            showSheet();
        }
    });
}

int TablePerSheetTab::sheet() const
{
    return m_shown;
}

void TablePerSheetTab::loadSheets(const SessionRecord& record)
{
    m_settings = TableSessionSettings::fromMap(record.settings);
    m_samples = TableSamples::published(record.paths);
    m_places = sheetPlaces(m_samples, m_settings);
    m_sheet->clear();
    for (int i = 0; i < m_places.size(); ++i) {
        const QString left = m_samples.sides[0].value(m_places.at(i).left).name;
        const QString right = m_samples.sides[1].value(m_places.at(i).right).name;
        const QString name = left == right ? left : QStringLiteral("%1/%2").arg(left, right);
        m_sheet->addItem(name.isEmpty() ? QString::number(i + 1) : QStringLiteral("%1: %2").arg(i + 1).arg(name));
    }
    if (m_places.isEmpty()) {
        m_places = {{0, 0}};
        m_sheet->addItem(QStringLiteral("1"));
    }
    m_shown = 0;
    m_sheetRow->setVisible(m_sheet->count() > 1);
    showSheet();
}

TableSamples::Sheet TablePerSheetTab::sampleOf(int side) const
{
    const TablePair place = m_places.value(m_shown, {0, 0});
    return m_samples.sides[size_t(side)].value(side == 0 ? place.left : place.right);
}

// Columns -------------------------------------------------------------------

TableColumnsTab::TableColumnsTab(QWidget* parent)
    : TablePerSheetTab(parent)
    , m_pairs(new TablePairsEditor({tr("Left file"), tr("Right file"), tr("Handling")}))
    , m_edit(newFormatButton("edit", tr("Edit")))
{
    auto* editDefault = new QPushButton(tr("Edit &Default..."));
    m_pairs->buttons()->insertWidget(0, m_edit);
    m_pairs->buttons()->addWidget(editDefault);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(sheetRow());
    layout->addWidget(m_pairs, 1);
    connect(m_edit, &QToolButton::clicked, this, [this] { editColumn(m_pairs->currentRow()); });
    connect(m_pairs, &TablePairsEditor::rowActivated, this, &TableColumnsTab::editColumn);
    connect(m_pairs, &TablePairsEditor::changed, this, &TableColumnsTab::showHandling);
    connect(editDefault, &QPushButton::clicked, this, &TableColumnsTab::editDefault);
}

void TableColumnsTab::load(const SessionRecord& record)
{
    loadSheets(record);
}

void TableColumnsTab::showSheet()
{
    const TableSheetSettings settings = m_settings.sheet(sheet());
    TablePairsEditor::Items items;
    items.hasNames = sampleOf(0).hasNames && sampleOf(1).hasNames;
    const bool hasFiles = !sampleOf(0).columns.isEmpty() || !sampleOf(1).columns.isEmpty();
    int withoutFile = columnsWithoutFile;
    for (const TablePair& pair : settings.customColumns) {
        withoutFile = std::max({withoutFile, pair.left + 1, pair.right + 1});
    }
    for (int side = 0; side < 2; ++side) {
        const TableSamples::Sheet sample = sampleOf(side);
        for (int i = 0; i < (hasFiles ? int(sample.columns.size()) : withoutFile); ++i) {
            items.names[size_t(side)].append(sample.columns.value(i).name);
            items.labels[size_t(side)].append(columnLabel(i, sample.columns.value(i)));
        }
    }
    m_pairs->setItems(items, settings.columnAlignment, settings.customColumns);
    showHandling();
}

void TableColumnsTab::showHandling()
{
    const TableSheetSettings settings = m_settings.sheet(sheet());
    QStringList texts;
    for (const TablePair& pair : m_pairs->pairs()) {
        texts.append(pair == TablePair() ? QString() : tableColumnSummary(settings.columns.value(tableColumnKey(pair))));
    }
    m_pairs->setDetails(texts);
}

void TableColumnsTab::takeSheet()
{
    TableSheetSettings& settings = m_settings.sheets[sheet()];
    settings.columnAlignment = m_pairs->alignment();
    settings.customColumns =
        settings.columnAlignment == TableNameAlignment::Custom ? m_pairs->custom() : QList<TablePair>();
    settings.customColumns.removeAll(TablePair());
}

void TableColumnsTab::store(SessionRecord& record) const
{
    const_cast<TableColumnsTab*>(this)->takeSheet();
    // Only what this tab is about.
    TableSessionSettings settings = TableSessionSettings::fromMap(record.settings);
    settings.defaultColumn = m_settings.defaultColumn;
    for (auto own = m_settings.sheets.constBegin(); own != m_settings.sheets.constEnd(); ++own) {
        TableSheetSettings& sheet = settings.sheets[own.key()];
        sheet.columnAlignment = own->columnAlignment;
        sheet.customColumns = own->customColumns;
        sheet.columns = own->columns;
    }
    settings.store(record.settings);
}

void TableColumnsTab::editColumn(int row)
{
    if (row < 0 || m_pairs->pairs().at(row) == TablePair()) {
        return;
    }
    const QString key = tableColumnKey(m_pairs->pairs().at(row));
    const TableColumnHandling handling = m_settings.sheet(sheet()).columns.value(key);
    auto* dialog = new TableColumnDialog(handling, m_settings.defaultColumn, false, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog, key] {
        TableSheetSettings& settings = m_settings.sheets[sheet()];
        if (const TableColumnHandling edited = dialog->handling(); edited.useDefault && !edited.key) {
            settings.columns.remove(key);
        } else {
            settings.columns.insert(key, edited);
        }
        showHandling();
    });
    dialog->open();
}

void TableColumnsTab::editDefault()
{
    auto* dialog = new TableColumnDialog(m_settings.defaultColumn, {}, true, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        m_settings.defaultColumn = dialog->handling();
        m_settings.defaultColumn.key = false;
        m_settings.defaultColumn.useDefault = true;
    });
    dialog->open();
}

// Rows ----------------------------------------------------------------------

TableRowsTab::TableRowsTab(QWidget* parent)
    : TablePerSheetTab(parent)
    , m_useDefault(new QCheckBox(tr("Use &default")))
    , m_rows(new TableRowsEditor)
{
    auto* editDefault = new QPushButton(tr("&Edit Default..."));
    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    buttons->addWidget(editDefault);
    auto* note = new QLabel(tr("These settings hold when no column is a key."));
    note->setWordWrap(true);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(sheetRow());
    layout->addWidget(note);
    layout->addWidget(m_useDefault);
    layout->addWidget(m_rows);
    layout->addStretch(1);
    layout->addLayout(buttons);
    connect(m_useDefault, &QCheckBox::toggled, this, [this](bool useDefault) {
        m_rows->setEnabled(!useDefault);
        if (useDefault) {
            m_rows->setRows(m_settings.defaultRows);
        }
    });
    connect(editDefault, &QPushButton::clicked, this, &TableRowsTab::editDefault);
}

void TableRowsTab::load(const SessionRecord& record)
{
    loadSheets(record);
}

void TableRowsTab::showSheet()
{
    const TableSheetSettings settings = m_settings.sheet(sheet());
    m_useDefault->setChecked(settings.useDefaultRows);
    m_rows->setEnabled(!settings.useDefaultRows);
    m_rows->setRows(settings.useDefaultRows ? m_settings.defaultRows : settings.rows);
}

void TableRowsTab::takeSheet()
{
    TableSheetSettings& settings = m_settings.sheets[sheet()];
    settings.useDefaultRows = m_useDefault->isChecked();
    settings.rows = settings.useDefaultRows ? TableRowAlignment() : m_rows->rows();
}

void TableRowsTab::store(SessionRecord& record) const
{
    const_cast<TableRowsTab*>(this)->takeSheet();
    TableSessionSettings settings = TableSessionSettings::fromMap(record.settings);
    settings.defaultRows = m_settings.defaultRows;
    for (auto own = m_settings.sheets.constBegin(); own != m_settings.sheets.constEnd(); ++own) {
        TableSheetSettings& sheet = settings.sheets[own.key()];
        sheet.useDefaultRows = own->useDefaultRows;
        sheet.rows = own->rows;
    }
    settings.store(record.settings);
}

void TableRowsTab::editDefault()
{
    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Default Row Alignment"));
    auto* editor = new TableRowsEditor;
    editor->setRows(m_settings.defaultRows);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    auto* layout = new QVBoxLayout(dialog);
    layout->addWidget(editor);
    layout->addWidget(buttons);
    connect(dialog, &QDialog::accepted, this, [this, editor] {
        m_settings.defaultRows = editor->rows();
        if (m_useDefault->isChecked()) {
            m_rows->setRows(m_settings.defaultRows);
        }
    });
    dialog->open();
}

QList<SessionSettingsTab*> createTableSettingsTabs()
{
    return {new TableSpecsTab, new TableFormatTab, new TableSheetsTab, new TableColumnsTab, new TableRowsTab};
}

} // namespace chrono_compare
