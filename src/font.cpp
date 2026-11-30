#include "font.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>

#include <algorithm>
#include <cstring>
#include <functional>

namespace {

class Bytes {
public:
    void u8(quint8 value) { m_data.append(char(value)); }
    void u16(quint16 value) {
        u8(value >> 8);
        u8(value & 0xff);
    }
    void u32(quint32 value) {
        u16(value >> 16);
        u16(value & 0xffff);
    }
    void i16(int value) { u16(quint16(qint16(value))); }
    void i64(qint64 value) {
        u32(quint32(value >> 32));
        u32(quint32(value));
    }
    void raw(const QByteArray &bytes) { m_data.append(bytes); }
    int size() const { return m_data.size(); }
    QByteArray take() { return m_data; }

private:
    QByteArray m_data;
};

quint32 checksum(const QByteArray &table) {
    QByteArray padded = table;
    while (padded.size() % 4)
        padded.append('\0');
    quint32 sum = 0;
    for (int i = 0; i < padded.size(); i += 4) {
        sum += (quint32(quint8(padded[i])) << 24) | (quint32(quint8(padded[i + 1])) << 16) |
               (quint32(quint8(padded[i + 2])) << 8) | quint32(quint8(padded[i + 3]));
    }
    return sum;
}

void patchU32(QByteArray &file, int offset, quint32 value) {
    file[offset] = char(value >> 24);
    file[offset + 1] = char((value >> 16) & 0xff);
    file[offset + 2] = char((value >> 8) & 0xff);
    file[offset + 3] = char(value & 0xff);
}

QByteArray utf16be(const QString &text) {
    QByteArray out;
    out.reserve(text.size() * 2);
    for (const QChar &c : text) {
        const ushort unit = c.unicode();
        out.append(char(unit >> 8));
        out.append(char(unit & 0xff));
    }
    return out;
}

struct Table {
    char tag[4];
    QByteArray data;
};

QByteArray assemble(QVector<Table> tables) {
    std::sort(tables.begin(), tables.end(), [](const Table &a, const Table &b) {
        return std::memcmp(a.tag, b.tag, 4) < 0;
    });
    const int count = tables.size();
    int power = 1, log = 0;
    while (power * 2 <= count) {
        power *= 2;
        ++log;
    }

    const int directory = 12 + 16 * count;
    QVector<int> offsets;
    int cursor = directory;
    for (const Table &table : tables) {
        offsets << cursor;
        cursor += (table.data.size() + 3) & ~3;
    }

    QByteArray file(cursor, '\0');
    auto write16 = [&](int at, quint16 value) {
        file[at] = char(value >> 8);
        file[at + 1] = char(value & 0xff);
    };
    auto write32 = [&](int at, quint32 value) { patchU32(file, at, value); };
    write32(0, 0x00010000);
    write16(4, count);
    write16(6, power * 16);
    write16(8, log);
    write16(10, count * 16 - power * 16);

    int headAt = -1;
    for (int i = 0; i < count; ++i) {
        const int record = 12 + 16 * i;
        std::memcpy(file.data() + record, tables[i].tag, 4);
        write32(record + 4, checksum(tables[i].data));
        write32(record + 8, offsets[i]);
        write32(record + 12, tables[i].data.size());
        std::memcpy(file.data() + offsets[i], tables[i].data.constData(), tables[i].data.size());
        if (std::memcmp(tables[i].tag, "head", 4) == 0)
            headAt = offsets[i];
    }

    // Spec: sum the font with checksumAdjustment still 0, store
    // 0xB1B0AFBA minus that sum, and leave the head directory checksum stale.
    const quint32 sum = checksum(file);
    if (headAt >= 0)
        patchU32(file, headAt + 8, 0xB1B0AFBA - sum);
    return file;
}

// One filled rectangle per horizontal run. A single font unit of overlap
// closes the hairline some rasterizers leave between squares that only share
// an edge. Outer contours run counter-clockwise: TrueType fills to the right.
QByteArray glyphFromPixels(const std::function<bool(int, int)> &on, int columns, int rows, int baseline,
                           int *contoursOut, int *pointsOut, int *xMin, int *yMin, int *xMax, int *yMax) {
    const int unit = 64;
    struct Point {
        int x, y;
    };
    QVector<QVector<Point>> contours;
    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < columns;) {
            if (!on(col, row)) {
                ++col;
                continue;
            }
            int end = col + 1;
            while (end < columns && on(end, row))
                ++end;
            const int x0 = col * unit;
            const int x1 = end * unit + 1;
            const int y0 = (baseline - row) * unit;
            const int y1 = y0 + unit + 1;
            contours.append({{x0, y0}, {x0, y1}, {x1, y1}, {x1, y0}});
            col = end;
        }
    }
    *contoursOut = contours.size();
    *pointsOut = contours.size() * 4;
    if (contours.isEmpty()) {
        *xMin = *yMin = *xMax = *yMax = 0;
        return {};
    }

    int minX = contours[0][0].x, minY = contours[0][0].y, maxX = minX, maxY = minY;
    for (const auto &contour : contours) {
        for (const Point &point : contour) {
            minX = qMin(minX, point.x);
            minY = qMin(minY, point.y);
            maxX = qMax(maxX, point.x);
            maxY = qMax(maxY, point.y);
        }
    }
    *xMin = minX;
    *yMin = minY;
    *xMax = maxX;
    *yMax = maxY;

    Bytes out;
    out.i16(contours.size());
    out.i16(minX);
    out.i16(minY);
    out.i16(maxX);
    out.i16(maxY);
    int last = -1;
    for (int i = 0; i < contours.size(); ++i) {
        last += contours[i].size();
        out.u16(last);
    }
    out.u16(0);
    for (int i = 0; i < *pointsOut; ++i)
        out.u8(0x01);
    int previousX = 0, previousY = 0;
    for (const auto &contour : contours) {
        for (const Point &point : contour) {
            out.i16(point.x - previousX);
            previousX = point.x;
        }
    }
    for (const auto &contour : contours) {
        for (const Point &point : contour) {
            out.i16(point.y - previousY);
            previousY = point.y;
        }
    }
    return out.take();
}

QByteArray nameTable(const QString &family, const QString &postScript) {
    const QList<QPair<int, QString>> names = {
        {1, family},
        {2, QStringLiteral("Regular")},
        {3, QStringLiteral("Omafont: ") + family},
        {4, family},
        {6, postScript},
    };
    QByteArray strings;
    Bytes records;
    for (const auto &name : names) {
        const QByteArray encoded = utf16be(name.second);
        records.u16(3);
        records.u16(1);
        records.u16(0x0409);
        records.u16(name.first);
        records.u16(encoded.size());
        records.u16(strings.size());
        strings.append(encoded);
    }
    const QByteArray recordBytes = records.take();
    Bytes table;
    table.u16(0);
    table.u16(names.size());
    table.u16(6 + recordBytes.size());
    table.raw(recordBytes);
    table.raw(strings);
    return table.take();
}

bool notdefPixel(int columns, int rows, int col, int row) {
    int left = 1, right = columns - 2, top = 1, bottom = rows - 2;
    if (right <= left || bottom <= top) {
        left = 0;
        right = qMax(0, columns - 1);
        top = 0;
        bottom = qMax(0, rows - 1);
    }
    const bool inside = col >= left && col <= right && row >= top && row <= bottom;
    const bool edge = col == left || col == right || row == top || row == bottom;
    return inside && edge;
}

} // namespace

Font Font::blank() {
    return {};
}

Font Font::starter() {
    Font font;
    font.name = QStringLiteral("Oma Pixel");
    font.columns = 8;
    font.rows = 12;
    font.baseline = 8;
    QFile file(QStringLiteral(":/starter.font"));
    if (!file.open(QIODevice::ReadOnly))
        return font;
    const QString text = QString::fromUtf8(file.readAll());
    for (const QString &raw : text.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        const int space = line.indexOf(' ');
        if (space <= 0)
            continue;
        font.setRows(line.left(space).toInt(), line.mid(space + 1).split('|'));
    }
    return font;
}

bool Font::pixel(int code, int col, int row) const {
    if (!inRange(code) || col < 0 || col >= columns || row < 0 || row >= rows)
        return false;
    const auto it = glyphs.constFind(code);
    if (it == glyphs.cend() || row >= it->size())
        return false;
    return (it->at(row) >> col) & 1u;
}

void Font::setPixel(int code, int col, int row, bool on) {
    if (!inRange(code) || col < 0 || col >= columns || row < 0 || row >= rows)
        return;
    QVector<quint32> &glyph = glyphs[code];
    if (glyph.size() != rows)
        glyph = QVector<quint32>(rows, 0);
    if (on)
        glyph[row] |= 1u << col;
    else
        glyph[row] &= ~(1u << col);
    if (!hasInk(code))
        glyphs.remove(code);
}

bool Font::hasInk(int code) const {
    const auto it = glyphs.constFind(code);
    if (it == glyphs.cend())
        return false;
    for (quint32 row : *it)
        if (row)
            return true;
    return false;
}

int Font::inkCount() const {
    int count = 0;
    for (int code = kFirstCode; code <= kLastCode; ++code)
        count += hasInk(code);
    return count;
}

QStringList Font::rowsFor(int code) const {
    QStringList rows;
    rows.reserve(this->rows);
    for (int row = 0; row < this->rows; ++row) {
        QString line(columns, QChar('.'));
        for (int col = 0; col < columns; ++col)
            if (pixel(code, col, row))
                line[col] = QChar('#');
        rows << line;
    }
    return rows;
}

bool Font::setRows(int code, const QStringList &rows) {
    if (!inRange(code) || rows.size() != this->rows)
        return false;
    for (const QString &row : rows)
        if (row.size() != columns || row.contains(QRegularExpression(QStringLiteral("[^.#]"))))
            return false;
    clearGlyph(code);
    for (int row = 0; row < this->rows; ++row)
        for (int col = 0; col < columns; ++col)
            if (rows[row][col] == '#')
                setPixel(code, col, row, true);
    return true;
}

void Font::clearGlyph(int code) {
    glyphs.remove(code);
}

void Font::invertGlyph(int code) {
    if (!inRange(code))
        return;
    const quint32 mask = columns >= 32 ? ~0u : (1u << columns) - 1u;
    QVector<quint32> next(rows, 0);
    for (int row = 0; row < rows; ++row)
        next[row] = (~(glyphs.value(code).value(row))) & mask;
    if (std::any_of(next.cbegin(), next.cend(), [](quint32 bits) { return bits != 0; }))
        glyphs.insert(code, next);
    else
        glyphs.remove(code);
}

void Font::flipHorizontal(int code) {
    if (!hasInk(code))
        return;
    QVector<quint32> next(rows, 0);
    for (int row = 0; row < rows; ++row)
        for (int col = 0; col < columns; ++col)
            if (pixel(code, col, row))
                next[row] |= 1u << (columns - 1 - col);
    glyphs.insert(code, next);
}

void Font::flipVertical(int code) {
    if (!hasInk(code))
        return;
    QVector<quint32> next(rows, 0);
    for (int row = 0; row < rows; ++row)
        next[rows - 1 - row] = glyphs.value(code).value(row);
    glyphs.insert(code, next);
}

void Font::shiftGlyph(int code, int dx, int dy) {
    if (!inRange(code) || (dx == 0 && dy == 0))
        return;
    QVector<quint32> next(rows, 0);
    for (int row = 0; row < rows; ++row) {
        const int target = row + dy;
        if (target < 0 || target >= rows)
            continue;
        for (int col = 0; col < columns; ++col) {
            const int targetCol = col + dx;
            if (targetCol < 0 || targetCol >= columns)
                continue;
            if (pixel(code, col, row))
                next[target] |= 1u << targetCol;
        }
    }
    if (std::any_of(next.cbegin(), next.cend(), [](quint32 bits) { return bits != 0; }))
        glyphs.insert(code, next);
    else
        glyphs.remove(code);
}

void Font::resize(int newColumns, int newRows, int newBaseline) {
    newColumns = qBound(kMinColumns, newColumns, kMaxColumns);
    newRows = qBound(kMinRows, newRows, kMaxRows);
    newBaseline = qBound(0, newBaseline, newRows - 1);
    const quint32 mask = newColumns >= 32 ? ~0u : (1u << newColumns) - 1u;
    QHash<int, QVector<quint32>> next;
    for (auto it = glyphs.cbegin(); it != glyphs.cend(); ++it) {
        QVector<quint32> rows(newRows, 0);
        bool ink = false;
        for (int row = 0; row < qMin(this->rows, newRows); ++row) {
            rows[row] = it->value(row) & mask;
            ink = ink || rows[row];
        }
        if (ink)
            next.insert(it.key(), rows);
    }
    columns = newColumns;
    rows = newRows;
    baseline = newBaseline;
    glyphs = next;
}

QString Font::postScriptName() const {
    QString out;
    for (const QChar &c : name)
        if (c.isLetterOrNumber())
            out += c;
    return out.isEmpty() ? QStringLiteral("Omafont") : out.left(63);
}

QByteArray Font::toJson() const {
    QJsonObject glyphs;
    for (int code = kFirstCode; code <= kLastCode; ++code)
        if (hasInk(code))
            glyphs.insert(QString::number(code), QJsonArray::fromStringList(rowsFor(code)));
    const QJsonObject root{{QStringLiteral("format"), QStringLiteral("omafont")},
                           {QStringLiteral("version"), 1},
                           {QStringLiteral("name"), name},
                           {QStringLiteral("columns"), columns},
                           {QStringLiteral("rows"), rows},
                           {QStringLiteral("baseline"), baseline},
                           {QStringLiteral("glyphs"), glyphs}};
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

bool Font::fromJson(const QByteArray &data, QString *error) {
    QJsonParseError parseError;
    const QJsonObject root = QJsonDocument::fromJson(data, &parseError).object();
    if (parseError.error != QJsonParseError::NoError || root.value(QStringLiteral("format")).toString() != QLatin1String("omafont") ||
        root.value(QStringLiteral("version")).toInt() != 1) {
        if (error)
            *error = QString::fromUtf8(notAFontFile);
        return false;
    }
    const int newColumns = root.value(QStringLiteral("columns")).toInt();
    const int newRows = root.value(QStringLiteral("rows")).toInt();
    const int newBaseline = root.value(QStringLiteral("baseline")).toInt();
    if (newColumns < kMinColumns || newColumns > kMaxColumns || newRows < kMinRows || newRows > kMaxRows ||
        newBaseline < 0 || newBaseline >= newRows) {
        if (error)
            *error = QString::fromUtf8(badGrid);
        return false;
    }
    Font loaded;
    loaded.name = root.value(QStringLiteral("name")).toString().trimmed();
    if (loaded.name.isEmpty())
        loaded.name = QStringLiteral("Untitled");
    loaded.columns = newColumns;
    loaded.rows = newRows;
    loaded.baseline = newBaseline;
    const QJsonObject glyphs = root.value(QStringLiteral("glyphs")).toObject();
    for (auto it = glyphs.begin(); it != glyphs.end(); ++it) {
        bool ok = false;
        const int code = it.key().toInt(&ok);
        QStringList rows;
        for (const QJsonValue &row : it->toArray())
            rows << row.toString();
        if (!ok || !loaded.setRows(code, rows)) {
            if (error)
                *error = QString::fromUtf8(notAFontFile);
            return false;
        }
    }
    *this = loaded;
    return true;
}

bool Font::save(const QString &path, QString *error) const {
    QSaveFile file(path);
    // A folder that cannot hold a temp file fails the save, rather than
    // truncating the project and rewriting it in place.
    file.setDirectWriteFallback(false);
    const QByteArray data = toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

bool Font::load(const QString &path, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return fromJson(file.readAll(), error);
}

QByteArray Font::toTrueType() const {
    const int unit = 64;
    const int glyphCount = kLastCode - kFirstCode + 2;
    QVector<QByteArray> glyphs(glyphCount);
    int maxContours = 1, maxPoints = 4;
    int fontMinX = 0, fontMinY = 0, fontMaxX = 0, fontMaxY = 0;
    bool any = false;

    auto consider = [&](const QByteArray &glyph, int contours, int points, int xMin, int yMin, int xMax, int yMax,
                        bool empty) {
        if (empty)
            return;
        maxContours = qMax(maxContours, contours);
        maxPoints = qMax(maxPoints, points);
        if (!any) {
            fontMinX = xMin;
            fontMinY = yMin;
            fontMaxX = xMax;
            fontMaxY = yMax;
            any = true;
        } else {
            fontMinX = qMin(fontMinX, xMin);
            fontMinY = qMin(fontMinY, yMin);
            fontMaxX = qMax(fontMaxX, xMax);
            fontMaxY = qMax(fontMaxY, yMax);
        }
        Q_UNUSED(glyph);
    };

    int contours = 0, points = 0, xMin = 0, yMin = 0, xMax = 0, yMax = 0;
    glyphs[0] = glyphFromPixels([&](int col, int row) { return notdefPixel(columns, rows, col, row); }, columns, rows,
                                baseline, &contours, &points, &xMin, &yMin, &xMax, &yMax);
    consider(glyphs[0], contours, points, xMin, yMin, xMax, yMax, glyphs[0].isEmpty());
    for (int code = kFirstCode; code <= kLastCode; ++code) {
        const int index = code - kFirstCode + 1;
        glyphs[index] = glyphFromPixels([&](int col, int row) { return pixel(code, col, row); }, columns, rows, baseline,
                                        &contours, &points, &xMin, &yMin, &xMax, &yMax);
        consider(glyphs[index], contours, points, xMin, yMin, xMax, yMax, glyphs[index].isEmpty());
    }
    if (!any) {
        fontMaxX = columns * unit;
        fontMaxY = (baseline + 1) * unit;
        fontMinY = (baseline - (rows - 1)) * unit;
    }

    Bytes glyf;
    QVector<quint32> locations;
    locations.reserve(glyphCount + 1);
    for (const QByteArray &glyph : glyphs) {
        locations << glyf.size();
        glyf.raw(glyph);
    }
    locations << glyf.size();
    Bytes loca;
    for (quint32 location : locations)
        loca.u32(location);

    const int advance = columns * unit;
    const int ascender = qMax(fontMaxY, (baseline + 1) * unit);
    const int descender = qMin(fontMinY, (baseline - (rows - 1)) * unit);
    int minRight = advance;
    for (int i = 0; i < glyphCount; ++i) {
        int right = advance;
        if (!glyphs[i].isEmpty()) {
            const int glyphMaxX = (quint8(glyphs[i][6]) << 8) | quint8(glyphs[i][7]);
            // xMax is a signed int16 at bytes 6 and 7 of the glyph header.
            const int signedMax = qint16(glyphMaxX);
            right = advance - signedMax;
        }
        minRight = qMin(minRight, right);
    }

    Bytes head;
    head.u16(1);
    head.u16(0);
    head.u32(0x00010000);
    head.u32(0);
    head.u32(0x5F0F3CF5);
    head.u16(0x0003);
    head.u16(rows * unit);
    const qint64 macTime = QDateTime::currentSecsSinceEpoch() + 2082844800LL;
    head.i64(macTime);
    head.i64(macTime);
    head.i16(fontMinX);
    head.i16(descender < fontMinY ? descender : fontMinY);
    head.i16(qMax(fontMaxX, advance));
    head.i16(ascender);
    head.u16(0);
    head.u16(8);
    head.i16(2);
    head.i16(1);
    head.i16(0);

    Bytes hhea;
    hhea.u16(1);
    hhea.u16(0);
    hhea.i16(ascender);
    hhea.i16(descender);
    hhea.i16(0);
    hhea.u16(advance);
    hhea.i16(0);
    hhea.i16(minRight);
    hhea.i16(qMax(fontMaxX, 0));
    hhea.i16(1);
    hhea.i16(0);
    hhea.i16(0);
    for (int i = 0; i < 4; ++i)
        hhea.i16(0);
    hhea.i16(0);
    hhea.u16(glyphCount);

    Bytes maxp;
    maxp.u32(0x00010000);
    maxp.u16(glyphCount);
    maxp.u16(maxPoints);
    maxp.u16(maxContours);
    maxp.u16(0);
    maxp.u16(0);
    maxp.u16(2);
    maxp.u16(0);
    maxp.u16(0);
    maxp.u16(0);
    maxp.u16(0);
    maxp.u16(0);
    maxp.u16(0);
    maxp.u16(0);
    maxp.u16(0);

    Bytes hmtx;
    for (int i = 0; i < glyphCount; ++i) {
        hmtx.u16(advance);
        hmtx.i16(0);
    }

    Bytes os2;
    os2.u16(4);
    os2.i16(advance);
    os2.u16(400);
    os2.u16(5);
    os2.u16(0);
    os2.i16(unit * 4);
    os2.i16(unit * 4);
    os2.i16(0);
    os2.i16(unit);
    os2.i16(unit * 4);
    os2.i16(unit * 4);
    os2.i16(0);
    os2.i16(unit * 6);
    os2.i16(unit);
    os2.i16(unit * 4);
    os2.i16(0);
    os2.u8(2);
    os2.u8(0);
    os2.u8(0);
    os2.u8(9);
    for (int i = 0; i < 6; ++i)
        os2.u8(0);
    os2.u32(1);
    os2.u32(0);
    os2.u32(0);
    os2.u32(0);
    os2.raw(QByteArrayLiteral("OMAF"));
    os2.u16(0x00C0);
    os2.u16(kFirstCode);
    os2.u16(kLastCode);
    os2.i16(ascender);
    os2.i16(descender);
    os2.i16(0);
    os2.u16(qMax(ascender, 0));
    os2.u16(qMax(-descender, 0));
    os2.u32(1);
    os2.u32(0);
    os2.i16(6 * unit);
    os2.i16(8 * unit);
    os2.u16(0);
    os2.u16(32);
    os2.u16(0);

    Bytes cmapSub;
    cmapSub.u16(4);
    cmapSub.u16(32);
    cmapSub.u16(0);
    cmapSub.u16(4);
    cmapSub.u16(4);
    cmapSub.u16(1);
    cmapSub.u16(0);
    cmapSub.u16(kLastCode);
    cmapSub.u16(0xFFFF);
    cmapSub.u16(0);
    cmapSub.u16(kFirstCode);
    cmapSub.u16(0xFFFF);
    cmapSub.i16(1 - kFirstCode);
    cmapSub.i16(1);
    cmapSub.u16(0);
    cmapSub.u16(0);
    const QByteArray sub = cmapSub.take();
    Bytes cmap;
    cmap.u16(0);
    cmap.u16(2);
    cmap.u16(0);
    cmap.u16(3);
    cmap.u32(20);
    cmap.u16(3);
    cmap.u16(1);
    cmap.u32(20);
    cmap.raw(sub);

    Bytes post;
    post.u32(0x00030000);
    post.u32(0);
    post.i16(-unit);
    post.i16(unit);
    post.u32(1);
    post.u32(0);
    post.u32(0);
    post.u32(0);
    post.u32(0);

    const QString family = name.left(64);
    return assemble({{{'O', 'S', '/', '2'}, os2.take()},
                     {{'c', 'm', 'a', 'p'}, cmap.take()},
                     {{'g', 'l', 'y', 'f'}, glyf.take()},
                     {{'h', 'e', 'a', 'd'}, head.take()},
                     {{'h', 'h', 'e', 'a'}, hhea.take()},
                     {{'h', 'm', 't', 'x'}, hmtx.take()},
                     {{'l', 'o', 'c', 'a'}, loca.take()},
                     {{'m', 'a', 'x', 'p'}, maxp.take()},
                     {{'n', 'a', 'm', 'e'}, nameTable(family, postScriptName())},
                     {{'p', 'o', 's', 't'}, post.take()}});
}

QByteArray Font::toBdf() const {
    const int descent = rows - 1 - baseline;
    const int ascent = baseline + 1;
    QString out;
    out += QStringLiteral("STARTFONT 2.1\n");
    out += QStringLiteral("FONT %1\n").arg(postScriptName());
    out += QStringLiteral("SIZE %1 72 72\n").arg(rows);
    out += QStringLiteral("FONTBOUNDINGBOX %1 %2 0 %3\n").arg(columns).arg(rows).arg(-descent);
    out += QStringLiteral("STARTPROPERTIES 8\n");
    out += QStringLiteral("FONT_ASCENT %1\n").arg(ascent);
    out += QStringLiteral("FONT_DESCENT %1\n").arg(descent);
    QString family = name;
    family.replace(QLatin1Char('"'), QLatin1Char('\''));
    out += QStringLiteral("FAMILY_NAME \"%1\"\n").arg(family);
    out += QStringLiteral("WEIGHT_NAME \"Medium\"\n");
    out += QStringLiteral("SLANT \"R\"\n");
    out += QStringLiteral("SPACING \"M\"\n");
    out += QStringLiteral("CHARSET_REGISTRY \"ISO8859\"\n");
    out += QStringLiteral("CHARSET_ENCODING \"1\"\n");
    out += QStringLiteral("ENDPROPERTIES\n");
    out += QStringLiteral("CHARS %1\n").arg(kLastCode - kFirstCode + 1);
    const int swidth = columns * 1000 / rows;
    const int bytesPerRow = (columns + 7) / 8;
    for (int code = kFirstCode; code <= kLastCode; ++code) {
        QString glyphName = QStringLiteral("uni%1").arg(code, 4, 16, QChar('0')).toUpper();
        if (code == 32)
            glyphName = QStringLiteral("space");
        else if (QChar(code).isLetterOrNumber())
            glyphName = QChar(code);
        out += QStringLiteral("STARTCHAR %1\n").arg(glyphName);
        out += QStringLiteral("ENCODING %1\n").arg(code);
        out += QStringLiteral("SWIDTH %1 0\n").arg(swidth);
        out += QStringLiteral("DWIDTH %1 0\n").arg(columns);
        out += QStringLiteral("BBX %1 %2 0 %3\n").arg(columns).arg(rows).arg(-descent);
        out += QStringLiteral("BITMAP\n");
        for (int row = 0; row < rows; ++row) {
            QString hex;
            for (int byte = 0; byte < bytesPerRow; ++byte) {
                int value = 0;
                for (int bit = 0; bit < 8; ++bit) {
                    const int col = byte * 8 + bit;
                    if (col < columns && pixel(code, col, row))
                        value |= 1 << (7 - bit);
                }
                hex += QStringLiteral("%1").arg(value, 2, 16, QChar('0')).toUpper();
            }
            out += hex + QLatin1Char('\n');
        }
        out += QStringLiteral("ENDCHAR\n");
    }
    out += QStringLiteral("ENDFONT\n");
    return out.toUtf8();
}

bool Font::exportTo(const QString &path, QString *error) const {
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix != QLatin1String("ttf") && suffix != QLatin1String("bdf")) {
        if (error)
            *error = QStringLiteral("Name a .ttf or .bdf file.");
        return false;
    }
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    const QByteArray data = suffix == QLatin1String("bdf") ? toBdf() : toTrueType();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

bool Font::operator==(const Font &other) const {
    return name == other.name && columns == other.columns && rows == other.rows && baseline == other.baseline &&
           glyphs == other.glyphs;
}
