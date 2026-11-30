#include "backend.h"

#include "filepicker.h"
#include "portalfilepicker.h"

#include <QDir>
#include <QEventLoopLocker>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

Backend::Backend(FilePicker *picker, QObject *parent) : QObject(parent), m_picker(picker) {
    if (!m_picker)
        m_picker = new PortalFilePicker(this);
    connect(m_picker, &FilePicker::openSelected, this, [this](const QUrl &url) {
        const bool ok = openPath(url.toLocalFile());
        emit openFinished(ok);
    });
    connect(m_picker, &FilePicker::saveSelected, this, [this](const QUrl &url) { finishSave(url.toLocalFile()); });
    connect(m_picker, &FilePicker::exportSelected, this, [this](const QUrl &url) { finishExport(url.toLocalFile()); });
    connect(m_picker, &FilePicker::failed, this, &Backend::onPickerFailed);
    connect(m_picker, &FilePicker::cancelled, this, [this] {
        emit saveFinished(false);
        emit openFinished(false);
    });

    m_font = Font::starter();
    m_saved = m_font;
}

QString Backend::codeLabel() const {
    return QStringLiteral("U+%1").arg(m_code, 4, 16, QChar('0')).toUpper();
}

QString Backend::toolLabel() const {
    return m_drawing ? tr("Draw") : tr("Erase");
}

QString Backend::status() const {
    switch (m_note) {
    case Note::Saved:
        return tr("Saved %1").arg(m_noteArgument);
    case Note::Opened:
        return tr("Opened %1").arg(m_noteArgument);
    case Note::Exported:
        return tr("Exported %1").arg(m_noteArgument);
    case Note::Installed:
        return tr("Installed %1").arg(m_noteArgument);
    case Note::InstalledNoCache:
        return tr("Installed %1, but the font list could not be refreshed").arg(m_noteArgument);
    case Note::SaveFailed:
        return tr("Could not save the font: %1").arg(m_noteArgument);
    case Note::OpenFailed:
        return tr("Could not open the font: %1").arg(m_noteArgument);
    case Note::ExportFailed:
        return tr("Could not export the font: %1").arg(m_noteArgument);
    case Note::InstallFailed:
        return tr("Could not install the font: %1").arg(m_noteArgument);
    case Note::NotAFont:
        return tr("Not an Omafont file.");
    case Note::BadGrid:
        return tr("That grid does not fit.");
    case Note::BadExport:
        return tr("Name a .ttf or .bdf file.");
    case Note::PortalUnavailable:
        return tr("The XDG desktop portal file chooser is not available.");
    case Note::PortalListen:
        return tr("Could not listen for the portal file picker response.");
    case Note::PortalFailed:
        return tr("The portal file picker failed: %1").arg(m_noteArgument);
    case Note::None:
        break;
    }
    return {};
}

void Backend::setSample(const QString &sample) {
    if (sample == m_sample)
        return;
    m_sample = sample;
    emit sampleChanged();
}

QVariantList Backend::characters() const {
    QVariantList list;
    for (int code = Font::kFirstCode; code <= Font::kLastCode; ++code) {
        QVariantMap item;
        item.insert(QStringLiteral("code"), code);
        item.insert(QStringLiteral("label"), code == 32 ? QString() : QString(QChar(code)));
        list << item;
    }
    return list;
}

QVariantMap Backend::atlas() const {
    QVariantMap map;
    for (int code = Font::kFirstCode; code <= Font::kLastCode; ++code)
        map.insert(QString::number(code), m_font.rowsFor(code));
    return map;
}

QVariantList Backend::previewCodes() const {
    QVariantList list;
    const auto codes = m_sample.toUcs4();
    const int count = qMin(codes.size(), 240);
    for (int i = 0; i < count; ++i)
        list << int(codes.at(i));
    return list;
}

void Backend::primaryAction() {
    const bool on = m_font.pixel(m_code, m_cursorColumn, m_cursorRow);
    if (!m_strokeUsed)
        pushUndo();
    m_font.setPixel(m_code, m_cursorColumn, m_cursorRow, !on);
    m_strokeUsed = false;
    clearNote();
    emit glyphChanged();
    emit dirtyChanged();
}

void Backend::moveCursor(int dx, int dy, bool paint) {
    const int column = qBound(0, m_cursorColumn + dx, m_font.columns - 1);
    const int row = qBound(0, m_cursorRow + dy, m_font.rows - 1);
    if (column == m_cursorColumn && row == m_cursorRow)
        return;
    m_cursorColumn = column;
    m_cursorRow = row;
    emit cursorChanged();
    if (paint)
        paintAt(column, row, false);
    else
        m_strokeUsed = false;
}

void Backend::toggleTool() {
    m_drawing = !m_drawing;
    m_strokeUsed = false;
    emit toolChanged();
}

void Backend::eraseAtCursor() {
    if (!m_font.pixel(m_code, m_cursorColumn, m_cursorRow))
        return;
    pushUndo();
    m_font.setPixel(m_code, m_cursorColumn, m_cursorRow, false);
    clearNote();
    emit glyphChanged();
    emit dirtyChanged();
}

void Backend::beginStroke() {
    m_strokeUsed = false;
}

void Backend::paintAt(int column, int row, bool opposite) {
    if (column < 0 || column >= m_font.columns || row < 0 || row >= m_font.rows)
        return;
    const bool on = opposite ? !m_drawing : m_drawing;
    if (m_font.pixel(m_code, column, row) == on) {
        m_cursorColumn = column;
        m_cursorRow = row;
        emit cursorChanged();
        return;
    }
    // One undo step for a drag, or for a run of Shift+arrow paints, not one per pixel.
    if (!m_strokeUsed)
        pushUndo();
    m_strokeUsed = true;
    m_font.setPixel(m_code, column, row, on);
    m_cursorColumn = column;
    m_cursorRow = row;
    clearNote();
    emit glyphChanged();
    emit cursorChanged();
    emit dirtyChanged();
}

void Backend::endStroke() {
    m_strokeUsed = false;
}

void Backend::selectCode(int code) {
    if (!m_font.inRange(code) || code == m_code)
        return;
    m_code = code;
    m_strokeUsed = false;
    emit selectionChanged();
    emit glyphChanged();
}

void Backend::selectDelta(int delta) {
    int code = m_code + delta;
    if (code < Font::kFirstCode)
        code = Font::kLastCode;
    if (code > Font::kLastCode)
        code = Font::kFirstCode;
    selectCode(code);
}

void Backend::clearGlyph() {
    if (!m_font.hasInk(m_code))
        return;
    pushUndo();
    m_font.clearGlyph(m_code);
    clearNote();
    emit glyphChanged();
    emit dirtyChanged();
}

void Backend::invertGlyph() {
    pushUndo();
    m_font.invertGlyph(m_code);
    clearNote();
    emit glyphChanged();
    emit dirtyChanged();
}

void Backend::flipHorizontal() {
    if (!m_font.hasInk(m_code))
        return;
    pushUndo();
    m_font.flipHorizontal(m_code);
    clearNote();
    emit glyphChanged();
    emit dirtyChanged();
}

void Backend::flipVertical() {
    if (!m_font.hasInk(m_code))
        return;
    pushUndo();
    m_font.flipVertical(m_code);
    clearNote();
    emit glyphChanged();
    emit dirtyChanged();
}

void Backend::shiftGlyph(int dx, int dy) {
    if (!m_font.hasInk(m_code))
        return;
    pushUndo();
    m_font.shiftGlyph(m_code, dx, dy);
    clearNote();
    emit glyphChanged();
    emit dirtyChanged();
}

void Backend::undo() {
    if (m_undo.isEmpty())
        return;
    m_redo.append(m_font);
    m_font = m_undo.takeLast();
    clampCursor();
    m_strokeUsed = false;
    emit documentChanged();
    emit glyphChanged();
    emit historyChanged();
    emit dirtyChanged();
}

void Backend::redo() {
    if (m_redo.isEmpty())
        return;
    m_undo.append(m_font);
    m_font = m_redo.takeLast();
    clampCursor();
    m_strokeUsed = false;
    emit documentChanged();
    emit glyphChanged();
    emit historyChanged();
    emit dirtyChanged();
}

void Backend::newFont() {
    m_font = Font::blank();
    m_font.name = tr("Untitled");
    m_saved = m_font;
    m_path.clear();
    m_undo.clear();
    m_redo.clear();
    m_code = 'A';
    m_cursorColumn = 0;
    m_cursorRow = 0;
    m_strokeUsed = false;
    clearNote();
    emit documentChanged();
    emit glyphChanged();
    emit selectionChanged();
    emit cursorChanged();
    emit historyChanged();
    emit pathChanged();
    emit dirtyChanged();
}

void Backend::pickOpen() {
    m_picker->openProject(QUrl::fromLocalFile(folder()));
}

void Backend::save() {
    if (m_path.isEmpty()) {
        saveAs();
        return;
    }
    finishSave(m_path);
}

void Backend::saveAs() {
    m_picker->saveProject(suggestedProject());
}

void Backend::exportFont() {
    m_picker->exportFont(suggestedExport());
}

void Backend::installFont() {
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/fonts");
    if (!QDir().mkpath(directory)) {
        note(Note::InstallFailed, directory);
        return;
    }
    const QString path = directory + QLatin1Char('/') + m_font.postScriptName() + QStringLiteral(".ttf");
    QString error;
    if (!m_font.exportTo(path, &error)) {
        note(Note::InstallFailed, error);
        return;
    }
    // fc-cache can take a moment. Hold the event loop so quitting during it
    // still lets the font list catch up, and never wait on the GUI thread.
    auto *process = new QProcess(this);
    auto *locker = new QEventLoopLocker;
    auto *settled = new bool(false);
    const QString fileName = QFileInfo(path).fileName();
    auto finish = [this, process, locker, settled, fileName](bool refreshed) {
        if (*settled)
            return;
        *settled = true;
        delete locker;
        delete settled;
        note(refreshed ? Note::Installed : Note::InstalledNoCache, fileName);
        process->deleteLater();
    };
    // FailedToStart does not also emit finished. A crash emits both, so the flag matters.
    connect(process, &QProcess::finished, this, [finish](int code) { finish(code == 0); });
    connect(process, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(false);
    });
    process->start(QStringLiteral("fc-cache"), {QStringLiteral("-f"), directory});
}

void Backend::applyMetrics(const QString &name, int columns, int rows, int baseline) {
    Font next = m_font;
    const QString trimmed = name.trimmed();
    if (!trimmed.isEmpty())
        next.name = trimmed;
    next.resize(columns, rows, baseline);
    if (next == m_font)
        return;
    changeFont(next);
}

bool Backend::openPath(const QString &path) {
    if (path.isEmpty())
        return false;
    Font loaded;
    QString error;
    if (!loaded.load(path, &error)) {
        if (error == QLatin1String(Font::notAFontFile))
            note(Note::NotAFont);
        else if (error == QLatin1String(Font::badGrid))
            note(Note::BadGrid);
        else
            note(Note::OpenFailed, error);
        return false;
    }
    m_font = loaded;
    m_saved = loaded;
    m_path = path;
    m_undo.clear();
    m_redo.clear();
    m_code = 'A';
    clampCursor();
    m_strokeUsed = false;
    note(Note::Opened, QFileInfo(path).fileName());
    emit documentChanged();
    emit glyphChanged();
    emit selectionChanged();
    emit cursorChanged();
    emit historyChanged();
    emit pathChanged();
    emit dirtyChanged();
    return true;
}

void Backend::retranslate() {
    emit statusChanged();
    emit toolChanged();
}

void Backend::note(Note kind, const QString &argument) {
    m_note = kind;
    m_noteArgument = argument;
    m_statusError = kind == Note::SaveFailed || kind == Note::OpenFailed || kind == Note::ExportFailed ||
                    kind == Note::InstallFailed || kind == Note::NotAFont || kind == Note::BadGrid ||
                    kind == Note::BadExport || kind == Note::PortalUnavailable || kind == Note::PortalListen ||
                    kind == Note::PortalFailed;
    emit statusChanged();
}

void Backend::clearNote() {
    if (m_note == Note::None)
        return;
    m_note = Note::None;
    m_noteArgument.clear();
    m_statusError = false;
    emit statusChanged();
}

void Backend::pushUndo() {
    m_undo.append(m_font);
    if (m_undo.size() > 100)
        m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged();
}

void Backend::changeFont(const Font &next) {
    pushUndo();
    m_font = next;
    clampCursor();
    clearNote();
    emit documentChanged();
    emit glyphChanged();
    emit dirtyChanged();
}

void Backend::finishSave(const QString &path) {
    QString target = path;
    if (target.isEmpty()) {
        emit saveFinished(false);
        return;
    }
    if (QFileInfo(target).suffix().isEmpty())
        target += QStringLiteral(".omafont");
    QString error;
    if (!m_font.save(target, &error)) {
        note(Note::SaveFailed, error);
        emit saveFinished(false);
        return;
    }
    m_path = target;
    m_saved = m_font;
    note(Note::Saved, QFileInfo(target).fileName());
    emit pathChanged();
    emit dirtyChanged();
    emit saveFinished(true);
}

void Backend::finishExport(const QString &path) {
    QString target = path;
    if (target.isEmpty())
        return;
    if (QFileInfo(target).suffix().isEmpty())
        target += QStringLiteral(".ttf");
    QString error;
    if (!m_font.exportTo(target, &error)) {
        if (error == QLatin1String("Name a .ttf or .bdf file."))
            note(Note::BadExport);
        else
            note(Note::ExportFailed, error);
        return;
    }
    note(Note::Exported, QFileInfo(target).fileName());
}

void Backend::clampCursor() {
    m_cursorColumn = qBound(0, m_cursorColumn, qMax(0, m_font.columns - 1));
    m_cursorRow = qBound(0, m_cursorRow, qMax(0, m_font.rows - 1));
}

QString Backend::folder() const {
    if (!m_path.isEmpty())
        return QFileInfo(m_path).absolutePath();
    return QDir::homePath();
}

QUrl Backend::suggestedProject() const {
    const QString base = m_path.isEmpty() ? folder() + QLatin1Char('/') + m_font.postScriptName() + QStringLiteral(".omafont")
                                          : m_path;
    return QUrl::fromLocalFile(base);
}

QUrl Backend::suggestedExport() const {
    return QUrl::fromLocalFile(folder() + QLatin1Char('/') + m_font.postScriptName() + QStringLiteral(".ttf"));
}

void Backend::onPickerFailed(const QString &reason, const QString &detail) {
    if (reason == QLatin1String(FilePicker::unavailable))
        note(Note::PortalUnavailable);
    else if (reason == QLatin1String(FilePicker::listenFailed))
        note(Note::PortalListen);
    else
        note(Note::PortalFailed, detail);
    emit saveFinished(false);
    emit openFinished(false);
}
