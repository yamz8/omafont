#pragma once

#include <QString>
#include <QStringList>

bool isCliCommand(const QString &word);
int runCli(const QStringList &arguments);
QString cliSummary();
