#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

// A monospaced pixel font for printable ASCII. Columns and rows are the cell
// every glyph shares, including the gap the designer leaves empty. baseline is
// the row whose bottom edge is the baseline, counting from the top.
class Font {
public:
    static constexpr int kFirstCode = 32;
    static constexpr int kLastCode = 126;
    static constexpr int kMinColumns = 4;
    static constexpr int kMaxColumns = 24;
    static constexpr int kMinRows = 6;
    static constexpr int kMaxRows = 24;

    QString name = QStringLiteral("Untitled");
    int columns = 8;
    int rows = 12;
    int baseline = 8;
    // Bit 0 of a row is the leftmost column. Missing codes are empty.
    QHash<int, QVector<quint32>> glyphs;

    static Font blank();
    static Font starter();

    bool inRange(int code) const { return code >= kFirstCode && code <= kLastCode; }
    bool pixel(int code, int col, int row) const;
    void setPixel(int code, int col, int row, bool on);
    bool hasInk(int code) const;
    int inkCount() const;
    QStringList rowsFor(int code) const;
    // Replaces one glyph. A wrong size is ignored, so a bad file cannot resize the cell.
    bool setRows(int code, const QStringList &rows);
    void clearGlyph(int code);
    void invertGlyph(int code);
    void flipHorizontal(int code);
    void flipVertical(int code);
    void shiftGlyph(int code, int dx, int dy);
    // Keeps the top-left of every glyph and crops or pads the rest.
    void resize(int columns, int rows, int baseline);

    QString postScriptName() const;
    QByteArray toJson() const;
    bool fromJson(const QByteArray &data, QString *error);
    bool save(const QString &path, QString *error) const;
    bool load(const QString &path, QString *error);

    QByteArray toTrueType() const;
    QByteArray toBdf() const;
    bool exportTo(const QString &path, QString *error) const;

    bool operator==(const Font &other) const;
    bool operator!=(const Font &other) const { return !(*this == other); }

    static constexpr const char *notAFontFile = "Not an Omafont file.";
    static constexpr const char *badGrid = "That grid does not fit.";
};
