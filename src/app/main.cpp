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

#include "app_setup.h"
#include "places/archive_child.h"
#include "sessions/file_manager_menu.h"
#include "sessions/program.h"
#include "sessions/reaching_window.h"
#include "sessions/settings_folder.h"
#include "settings/appearance.h"
#include "mediaplay/sound_child.h"
#include "tablecompare/xls_child.h"

#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QSettings>
#include <QTranslator>

#include <unistd.h>

// --- Version ------------------------------------------------------------
// main.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Reads archives as a child of its own
// v0.2.30: Decodes sound as a child of itself
// v0.2.29: Reads .xls files as a child of its own
// v0.1.20: Network places, reached outside the thread that draws
// v0.0.19: The right-click menu of the file manager
// v0.0.9: Runs once; the program opens the first window
// v0.0.5: The window manager opens the first window
// v0.0.1: Initial release

namespace {

using namespace chrono_compare;

// US English needs no translation (D-007).
void installTranslation(QTranslator& translator, const QString& language)
{
    if (translator.load(QStringLiteral(":/i18n/chrono-compare_%1").arg(language))) {
        QCoreApplication::installTranslator(&translator);
    }
}

int tellAndEnd(const QString& problem)
{
    QMessageBox::warning(nullptr, QCoreApplication::applicationName(), problem);
    return 1;
}

// Remembers the first one without a window, so that the next menu shows it at once. The answer is the problem.
QString selectFirst(int& argc, char* argv[])
{
    QCoreApplication application(argc, argv);
    setApplicationNames();
    const QSettings settings;
    QTranslator translator;
    installTranslation(translator, Appearance::languageOf(settings));
    const std::optional<FileManagerMenu> menu =
        FileManagerMenu::fromArguments(QCoreApplication::arguments().mid(1));
    return menu ? menu->selectFirst(FirstSelectionStore::standard(RunningProgram::loginFolder())) : QString();
}

bool asksToSelectFirst(int argc, char* argv[])
{
    QStringList arguments;
    for (int i = 1; i < argc; ++i) {
        arguments.append(QString::fromLocal8Bit(argv[i]));
    }
    const std::optional<FileManagerMenu> menu = FileManagerMenu::fromArguments(arguments);
    return menu && menu->selectsFirst();
}

} // namespace

int main(int argc, char* argv[])
{
    if (const std::optional<int> ended = runXlsChild(argc, argv)) {
        return *ended;
    }
    if (const std::optional<int> ended = runSoundChild(argc, argv)) {
        return *ended;
    }
    if (const std::optional<int> ended = places::runArchiveChild(argc, argv)) {
        return *ended;
    }
    // Before Qt takes it for the first window.
    const QByteArray activationToken = qgetenv("XDG_ACTIVATION_TOKEN");
    QString problem;
    const bool selectsFirst = asksToSelectFirst(argc, argv);
    if (selectsFirst) {
        problem = selectFirst(argc, argv);
        if (problem.isEmpty()) {
            return 0;
        }
    }
    QApplication application(argc, argv);
    setUpApplication();
    ProgramStart start{.arguments = QApplication::arguments().mid(1),
                       .folder = QDir::currentPath(),
                       .activationToken = activationToken};
    if (std::optional<FileManagerMenu> menu = FileManagerMenu::fromArguments(start.arguments)) {
        QSettings settings;
        const Appearance appearance(settings);
        QTranslator translator;
        installTranslation(translator, appearance.language());
        if (!selectsFirst) {
            problem = menu->takeFirst(FirstSelectionStore::standard(RunningProgram::loginFolder()));
        }
        if (!selectsFirst && problem.isEmpty()) {
            // The windows of this moment are not the program's last.
            QApplication::setQuitOnLastWindowClosed(false);
            const std::optional<QString> told = runWithReachingWindow(
                menu->places(), [&menu, &start] { return menu->completePair(start, pathThroughKioFuse); });
            if (!told) {
                // Canceled: what still waits for a server is not waited for.
                ::_exit(1);
            }
            QApplication::setQuitOnLastWindowClosed(true);
            problem = *told;
        }
        if (!problem.isEmpty()) {
            return tellAndEnd(problem);
        }
    }
    RunningProgram running(RunningProgram::standardSocketPath(settingsFolder()));
    if (running.begin(start) == RunningProgram::Role::HandedOver) {
        return 0;
    }
    Program program{settingsFolder()};
    QTranslator translator;
    installTranslation(translator, program.appearance().language());
    QObject::connect(&running, &RunningProgram::started, &program, &Program::startAgain);
    program.start(start);
    return QApplication::exec();
}
