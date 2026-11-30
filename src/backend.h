#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "font.h"

class FilePicker;

// The font being designed: which glyph, the cursor, and undo. QML reads
// properties; it never asks a getter, or a binding would keep a stale pixel.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY documentChanged)
    Q_PROPERTY(int columns READ columns NOTIFY documentChanged)
    Q_PROPERTY(int rows READ rows NOTIFY documentChanged)
    Q_PROPERTY(int baseline READ baseline NOTIFY documentChanged)
    Q_PROPERTY(int code READ code NOTIFY selectionChanged)
    Q_PROPERTY(QString character READ character NOTIFY selectionChanged)
    Q_PROPERTY(QString codeLabel READ codeLabel NOTIFY selectionChanged)
    Q_PROPERTY(QStringList glyphRows READ glyphRows NOTIFY glyphChanged)
    Q_PROPERTY(int cursorColumn READ cursorColumn NOTIFY cursorChanged)
    Q_PROPERTY(int cursorRow READ cursorRow NOTIFY cursorChanged)
    Q_PROPERTY(bool drawing READ drawing NOTIFY toolChanged)
    Q_PROPERTY(QString toolLabel READ toolLabel NOTIFY toolChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(QString path READ path NOTIFY pathChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool statusError READ statusError NOTIFY statusChanged)
    Q_PROPERTY(QString sample READ sample WRITE setSample NOTIFY sampleChanged)
    Q_PROPERTY(QVariantList characters READ characters CONSTANT)
    Q_PROPERTY(QVariantMap atlas READ atlas NOTIFY glyphChanged)
    Q_PROPERTY(int inkCount READ inkCount NOTIFY glyphChanged)
    Q_PROPERTY(QVariantList previewCodes READ previewCodes NOTIFY sampleChanged)

public:
    // A null picker uses the desktop portal. Tests pass a fake.
    explicit Backend(FilePicker *picker = nullptr, QObject *parent = nullptr);

    QString name() const { return m_font.name; }
    int columns() const { return m_font.columns; }
    int rows() const { return m_font.rows; }
    int baseline() const { return m_font.baseline; }
    int code() const { return m_code; }
    QString character() const { return QString(QChar(m_code)); }
    QString codeLabel() const;
    QStringList glyphRows() const { return m_font.rowsFor(m_code); }
    int cursorColumn() const { return m_cursorColumn; }
    int cursorRow() const { return m_cursorRow; }
    bool drawing() const { return m_drawing; }
    QString toolLabel() const;
    bool dirty() const { return m_font != m_saved; }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    QString path() const { return m_path; }
    QString status() const;
    bool statusError() const { return m_statusError; }
    QString sample() const { return m_sample; }
    void setSample(const QString &sample);
    QVariantList characters() const;
    QVariantMap atlas() const;
    int inkCount() const { return m_font.inkCount(); }
    QVariantList previewCodes() const;

    Q_INVOKABLE void primaryAction();
    Q_INVOKABLE void moveCursor(int dx, int dy, bool paint);
    Q_INVOKABLE void toggleTool();
    Q_INVOKABLE void eraseAtCursor();
    Q_INVOKABLE void beginStroke();
    Q_INVOKABLE void paintAt(int column, int row, bool opposite);
    Q_INVOKABLE void endStroke();
    Q_INVOKABLE void selectCode(int code);
    Q_INVOKABLE void selectDelta(int delta);
    Q_INVOKABLE void clearGlyph();
    Q_INVOKABLE void invertGlyph();
    Q_INVOKABLE void flipHorizontal();
    Q_INVOKABLE void flipVertical();
    Q_INVOKABLE void shiftGlyph(int dx, int dy);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void newFont();
    Q_INVOKABLE void pickOpen();
    Q_INVOKABLE void save();
    Q_INVOKABLE void saveAs();
    Q_INVOKABLE void exportFont();
    Q_INVOKABLE void installFont();
    Q_INVOKABLE void applyMetrics(const QString &name, int columns, int rows, int baseline);
    Q_INVOKABLE bool openPath(const QString &path);

public slots:
    void retranslate();

signals:
    void documentChanged();
    void glyphChanged();
    void selectionChanged();
    void cursorChanged();
    void toolChanged();
    void dirtyChanged();
    void historyChanged();
    void pathChanged();
    void statusChanged();
    void sampleChanged();
    void saveFinished(bool ok);
    void openFinished(bool ok);

private:
    enum class Note {
        None,
        Saved,
        Opened,
        Exported,
        Installed,
        InstalledNoCache,
        SaveFailed,
        OpenFailed,
        ExportFailed,
        InstallFailed,
        NotAFont,
        BadGrid,
        BadExport,
        PortalUnavailable,
        PortalListen,
        PortalFailed,
    };

    void note(Note kind, const QString &argument = {});
    void clearNote();
    void pushUndo();
    void changeFont(const Font &next);
    void finishSave(const QString &path);
    void finishExport(const QString &path);
    void clampCursor();
    QString folder() const;
    QUrl suggestedProject() const;
    QUrl suggestedExport() const;
    void onPickerFailed(const QString &reason, const QString &detail);

    FilePicker *m_picker = nullptr;
    Font m_font;
    Font m_saved;
    QString m_path;
    QString m_sample = QStringLiteral("The quick brown fox jumps over the lazy dog.");
    int m_code = 'A';
    int m_cursorColumn = 0;
    int m_cursorRow = 0;
    bool m_drawing = true;
    // A drag, or a run of Shift+arrow paints, shares one undo step.
    bool m_strokeUsed = false;
    QVector<Font> m_undo;
    QVector<Font> m_redo;
    Note m_note = Note::None;
    QString m_noteArgument;
    bool m_statusError = false;
};
