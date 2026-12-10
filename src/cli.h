#pragma once

#include <QString>
#include <QStringList>

bool isCliCommand(const QString &word);
// Whether these arguments open the editor. Everything else is answered on the
// terminal, so a mistyped command prints the usage instead of opening a window.
bool opensEditor(const QStringList &arguments);
int runCli(const QStringList &arguments);
QString cliSummary();
