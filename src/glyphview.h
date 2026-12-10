#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QStringList>

#include "backend.h"

// One glyph of the font being designed, painted as square dots. The glyph
// list and the specimen show about seventy of these, and every one used to be
// rebuilt from a copy of the whole font on each painted pixel. This item asks
// the backend for its own glyph and repaints only when that glyph changed.
// Column 0 is always on the left, even when the window reads right to left.
class GlyphView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Backend *source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(int code READ code WRITE setCode NOTIFY codeChanged)
    Q_PROPERTY(int dot READ dot WRITE setDot NOTIFY dotChanged)
    Q_PROPERTY(QColor ink READ ink WRITE setInk NOTIFY inkChanged)
    Q_PROPERTY(bool empty READ empty NOTIFY emptyChanged)

public:
    explicit GlyphView(QQuickItem *parent = nullptr);

    // Makes GlyphView available to QML as `import Omafont`. The app and the
    // tests both load Main.qml, so both call this first.
    static void registerType();

    Backend *source() const { return m_source; }
    void setSource(Backend *source);
    int code() const { return m_code; }
    void setCode(int code);
    int dot() const { return m_dot; }
    void setDot(int dot);
    QColor ink() const { return m_ink; }
    void setInk(const QColor &ink);
    bool empty() const { return m_empty; }

    void paint(QPainter *painter) override;

protected:
    void itemChange(ItemChange change, const ItemChangeData &data) override;

signals:
    void sourceChanged();
    void codeChanged();
    void dotChanged();
    void inkChanged();
    void emptyChanged();

private:
    void refresh();
    // The dot in whole device pixels, as logical units. On a display scaled
    // 1.5 a 3 px dot is 4.5 device pixels, and strokes come out 4 and 5 wide.
    qreal step() const;

    Backend *m_source = nullptr;
    int m_code = 0;
    int m_dot = 2;
    QColor m_ink = Qt::white;
    QStringList m_rows;
    bool m_empty = true;
};
