#include "cli.h"

#include "font.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <cstdio>

namespace {
void printOut(const QString &text) {
    fprintf(stdout, "%s\n", qPrintable(text));
}
void printErr(const QString &text) {
    fprintf(stderr, "%s\n", qPrintable(text));
}
void printJson(const QJsonObject &object) {
    fprintf(stdout, "%s", QJsonDocument(object).toJson().constData());
}
int fail(const QString &message) {
    printErr(message);
    return 1;
}

bool loadProject(const QString &path, Font *font) {
    QString error;
    if (font->load(path, &error))
        return true;
    printErr(path + QStringLiteral(": ") + error);
    return false;
}
} // namespace

QString cliSummary() {
    return QStringLiteral(
        "Editor:\n"
        "  open [file]              Open the editor, optionally on a project\n"
        "  [file]                   Open that project\n\n"
        "Commands that need no display:\n"
        "  new <file.omafont>       Start a project from the built-in face\n"
        "  check <file.omafont>     Validate a project\n"
        "  export <file> <output>   Write a .ttf or .bdf font\n"
        "  skill [install]          Print the agent skill, or install it");
}

bool isCliCommand(const QString &word) {
    return QStringList{QStringLiteral("new"), QStringLiteral("check"), QStringLiteral("export"), QStringLiteral("skill"),
                       QStringLiteral("help")}
        .contains(word);
}

bool opensEditor(const QStringList &arguments) {
    const QString first = arguments.value(1);
    if (first.isEmpty())
        return true;
    if (first == QLatin1String("open"))
        return !arguments.contains(QStringLiteral("--help")) && !arguments.contains(QStringLiteral("-h"));
    if (first.startsWith(QLatin1Char('-')) || isCliCommand(first))
        return false;
    // A project to open, even one that is not there yet: the window says so.
    return first.contains(QLatin1Char('.')) || first.contains(QLatin1Char('/')) || QFileInfo::exists(first);
}

namespace {
int help(const QStringList &arguments) {
    const QString topic = arguments.value(2);
    if (isCliCommand(topic) && topic != QLatin1String("help"))
        return runCli({arguments.value(0), topic, QStringLiteral("--help")});
    printOut(QStringLiteral("Usage: omafont <command> [options]\n\n") + cliSummary());
    return 0;
}

int create(const QStringList &arguments) {
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Start a pixel-font project from the built-in face."));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("new"), QStringLiteral("Start a project"));
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Project file to create"), QStringLiteral("<file.omafont>"));
    parser.addOption({QStringLiteral("json"), QStringLiteral("Print the result as JSON")});
    parser.process(arguments);
    const QString path = parser.positionalArguments().value(1);
    if (path.isEmpty())
        return fail(QStringLiteral("Name the project file to create."));
    if (QFileInfo::exists(path))
        return fail(path + QStringLiteral(" already exists."));
    const Font font = Font::starter();
    QString error;
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (!font.save(path, &error))
        return fail(path + QStringLiteral(": ") + error);
    if (parser.isSet(QStringLiteral("json")))
        printJson({{QStringLiteral("project"), QFileInfo(path).absoluteFilePath()},
                   {QStringLiteral("name"), font.name},
                   {QStringLiteral("glyphs"), font.inkCount()}});
    else
        printOut(QStringLiteral("Created ") + path);
    return 0;
}

int check(const QStringList &arguments) {
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Validate an Omafont project."));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("check"), QStringLiteral("Validate a project"));
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Project file"), QStringLiteral("<file.omafont>"));
    parser.addOption({QStringLiteral("json"), QStringLiteral("Print the result as JSON")});
    parser.process(arguments);
    const QString path = parser.positionalArguments().value(1);
    if (path.isEmpty())
        return fail(QStringLiteral("Name an Omafont project."));
    Font font;
    if (!loadProject(path, &font))
        return 1;
    if (parser.isSet(QStringLiteral("json")))
        printJson({{QStringLiteral("ok"), true},
                   {QStringLiteral("name"), font.name},
                   {QStringLiteral("columns"), font.columns},
                   {QStringLiteral("rows"), font.rows},
                   {QStringLiteral("baseline"), font.baseline},
                   {QStringLiteral("glyphs"), font.inkCount()}});
    else
        printOut(QStringLiteral("%1: %2, %3×%4, baseline %5, %6 glyphs")
                     .arg(path, font.name)
                     .arg(font.columns)
                     .arg(font.rows)
                     .arg(font.baseline)
                     .arg(font.inkCount()));
    return 0;
}

int exportFont(const QStringList &arguments) {
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Export a project as TrueType or BDF, chosen by the file extension."));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("export"), QStringLiteral("Export a font"));
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Project file"), QStringLiteral("<file.omafont>"));
    parser.addPositionalArgument(QStringLiteral("output"), QStringLiteral("File ending in .ttf or .bdf"), QStringLiteral("<output>"));
    parser.addOption({QStringLiteral("json"), QStringLiteral("Print the result as JSON")});
    parser.process(arguments);
    const QString path = parser.positionalArguments().value(1);
    const QString output = parser.positionalArguments().value(2);
    if (path.isEmpty() || output.isEmpty())
        return fail(QStringLiteral("Name a project and an output file ending in .ttf or .bdf."));
    Font font;
    if (!loadProject(path, &font))
        return 1;
    QDir().mkpath(QFileInfo(output).absolutePath());
    QString error;
    if (!font.exportTo(output, &error))
        return fail(error);
    const QString format = QFileInfo(output).suffix().toLower();
    if (parser.isSet(QStringLiteral("json")))
        printJson({{QStringLiteral("output"), QFileInfo(output).absoluteFilePath()},
                   {QStringLiteral("format"), format},
                   {QStringLiteral("name"), font.name},
                   {QStringLiteral("glyphs"), font.inkCount()}});
    else
        printOut(QStringLiteral("Exported ") + output);
    return 0;
}

int skill(const QStringList &arguments) {
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Print the agent skill, or install it with: omafont skill install."));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("skill"), QStringLiteral("Print or install the agent skill"));
    parser.addPositionalArgument(QStringLiteral("install"), QStringLiteral("Copy into ~/.agents/skills/omafont"), QStringLiteral("[install]"));
    parser.process(arguments);
    QFile bundled(QStringLiteral(":/skill.md"));
    if (!bundled.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("The skill is not bundled."));
    const QByteArray text = bundled.readAll();
    if (parser.positionalArguments().value(1).isEmpty()) {
        fputs(text.constData(), stdout);
        return 0;
    }
    if (parser.positionalArguments().value(1) != QLatin1String("install"))
        return fail(QStringLiteral("Use omafont skill to print the skill, or omafont skill install."));
    const QDir home = QDir::home();
    const QString directory = home.filePath(QStringLiteral(".agents/skills/omafont"));
    QSaveFile file(directory + QStringLiteral("/SKILL.md"));
    if (!QDir().mkpath(directory) || !file.open(QIODevice::WriteOnly) || file.write(text) < 0 || !file.commit())
        return fail(QStringLiteral("Could not write ") + file.fileName());
    printOut(QStringLiteral("Installed ") + file.fileName());
    if (!home.exists(QStringLiteral(".claude")))
        return 0;
    const QString link = home.filePath(QStringLiteral(".claude/skills/omafont"));
    const QFileInfo existing(link);
    if (existing.isSymLink())
        QFile::remove(link);
    else if (existing.exists())
        return fail(link + QStringLiteral(" exists and is not a link; leaving it alone."));
    if (!home.mkpath(QStringLiteral(".claude/skills")) || !QFile::link(QStringLiteral("../../.agents/skills/omafont"), link))
        return fail(QStringLiteral("Could not link ") + link);
    printOut(QStringLiteral("Linked ") + link);
    return 0;
}
} // namespace

int runCli(const QStringList &arguments) {
    const QString command = arguments.value(1);
    if (command == QLatin1String("--version") || command == QLatin1String("-v")) {
        printOut(QStringLiteral("omafont ") + QCoreApplication::applicationVersion());
        return 0;
    }
    if (command == QLatin1String("--help") || command == QLatin1String("-h") || command == QLatin1String("help") || command.isEmpty())
        return help(arguments);
    if (command == QLatin1String("new"))
        return create(arguments);
    if (command == QLatin1String("check"))
        return check(arguments);
    if (command == QLatin1String("export"))
        return exportFont(arguments);
    if (command == QLatin1String("skill"))
        return skill(arguments);
    if (command == QLatin1String("open"))
        return help(arguments);
    printErr(QStringLiteral("Unknown command: %1\n\nUsage: omafont <command> [options]\n\n").arg(command) + cliSummary());
    return 1;
}
