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

#include "frame/session_view.h"
#include "picturecompare/picture_pane.h"
#include "picturecompare/picture_session.h"
#include "picturecompare/picture_view_options.h"
#include "picturecompare/picture_viewport.h"

#include <functional>

// --- Version ------------------------------------------------------------
// picture_compare_view.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

class QFrame;
class QLabel;
class QSplitter;

namespace chrono_compare {

class MessageStrip;
class PaneOverlay;
class PictureControls;
class PictureMetadataTree;
class PictureSidePanel;

// A Picture Compare: two pictures, their difference, and their metadata.
class PictureCompareView : public SessionView
{
    Q_OBJECT

public:
    explicit PictureCompareView(FrameServices& services, QWidget* parent = nullptr);

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    void applyRecord(const SessionRecord& record) override;
    QList<StatusText> statusTexts() const override;

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;

    PictureSession& session() { return m_session; }
    PictureViewport& pictureViewport() { return m_viewport; }
    PictureControls& controls() const { return *m_controls; }
    PictureMetadataTree& metadataTree() const { return *m_metadata; }
    PicturePane& pane(PictureSide side) const { return side == PictureSide::Left ? *m_leftPane : *m_rightPane; }
    PicturePane& differencePane() const { return *m_differencePane; }
    PictureSidePanel& panel(PictureSide side) const { return side == PictureSide::Left ? *m_left : *m_right; }
    PicturePane* fullScreenPane() const { return m_fullScreen; }
    QString paneMessage(PictureSide side) const;

protected:
    bool event(QEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;

private:
    using Run = std::function<void(bool checked)>;
    void buildWidgets();
    void connectPane(PicturePane& pane);
    void connectSession();
    void buildCommands();
    void buildSessionCommands();
    void buildFileCommands();
    void buildModeCommands();
    void buildDisplayCommands();
    void add(const QString& id, Run run, std::function<CommandState()> state = {});
    void addSetting(const QString& id, bool PictureSettings::*setting);
    void addOption(const QString& id, bool PictureViewOptions::*option);

    // Files (picture_compare_view_files.cpp)
    void openPath(PictureSide side, const QString& path);
    void openPaths(PictureSide side, const QStringList& paths);
    void browse(PictureSide side);
    void openClipboard(PictureSide side);
    void reportResult();
    void goToFiles(bool forward);
    void askAboutChange(PictureSide side);
    void compareUsing(SessionType type);
    void compareParents();
    void rememberPaths();
    void applyFormat(std::optional<PictureSide> side, const QString& id);

    PictureSide currentSide() const { return m_currentSide; }
    void change(const std::function<void(PictureSettings&)>& edit);
    void turn(void (PictureTurn::*how)());
    void toggleBlend();
    void showOverlays();
    void showPlace(std::optional<QPoint> place);
    void showInfo();
    void showFullScreen();
    void setOptions(const PictureViewOptions& options);
    void applyOptions();
    void applyColors();
    void chooseFont();
    void copySelection();
    void showPaneMenu(const QPoint& position);
    void fillFormats(QMenu& menu);

    PictureSession m_session;
    PictureViewport m_viewport;
    PictureViewport m_fullScreenViewport;
    PictureViewOptions m_options;
    PictureSide m_currentSide = PictureSide::Left;
    PicturePane* m_currentPane = nullptr;

    struct CommandEntry
    {
        Run run;
        std::function<CommandState()> state;
    };
    QHash<QString, CommandEntry> m_commands;

    PictureSidePanel* m_left;
    PictureSidePanel* m_right;
    PicturePane* m_leftPane;
    PicturePane* m_rightPane;
    PicturePane* m_differencePane;
    PaneOverlay* m_overlays[2];
    PictureControls* m_controls;
    PictureMetadataTree* m_metadata;
    MessageStrip* m_message;
    QFrame* m_busyPanel;
    QPointer<PicturePane> m_fullScreen;
};

} // namespace chrono_compare
