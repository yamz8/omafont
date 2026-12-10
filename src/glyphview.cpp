#include "glyphview.h"

#include <QPainter>
#include <QQmlEngine>
#include <QQuickWindow>

GlyphView::GlyphView(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(false);
    setSmooth(false);
}

qreal GlyphView::step() const {
    const qreal ratio = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    return qMax(1, qRound(m_dot * ratio)) / ratio;
}

void GlyphView::itemChange(ItemChange change, const ItemChangeData &data) {
    QQuickPaintedItem::itemChange(change, data);
    if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
        refresh();
        update();
    }
}

void GlyphView::registerType() {
    qmlRegisterType<GlyphView>("Omafont", 1, 0, "GlyphView");
}

void GlyphView::setSource(Backend *source) {
    if (source == m_source)
        return;
    if (m_source)
        disconnect(m_source, nullptr, this, nullptr);
    m_source = source;
    if (m_source) {
        connect(m_source, &Backend::glyphChanged, this, &GlyphView::refresh);
        connect(m_source, &Backend::documentChanged, this, &GlyphView::refresh);
        connect(m_source, &QObject::destroyed, this, [this] {
            m_source = nullptr;
            refresh();
        });
    }
    emit sourceChanged();
    refresh();
}

void GlyphView::setCode(int code) {
    if (code == m_code)
        return;
    m_code = code;
    emit codeChanged();
    refresh();
}

void GlyphView::setDot(int dot) {
    dot = qMax(1, dot);
    if (dot == m_dot)
        return;
    m_dot = dot;
    emit dotChanged();
    refresh();
    update();
}

void GlyphView::setInk(const QColor &ink) {
    if (ink == m_ink)
        return;
    m_ink = ink;
    emit inkChanged();
    update();
}

void GlyphView::refresh() {
    const QStringList rows = m_source ? m_source->glyphRowsFor(m_code) : QStringList();
    const int columns = rows.isEmpty() ? 0 : rows.first().size();
    setImplicitSize(columns * step(), rows.size() * step());
    const bool changed = rows != m_rows;
    m_rows = rows;
    bool empty = true;
    for (const QString &row : rows)
        empty = empty && !row.contains(QLatin1Char('#'));
    if (empty != m_empty) {
        m_empty = empty;
        emit emptyChanged();
    }
    if (changed)
        update();
}

void GlyphView::paint(QPainter *painter) {
    painter->setRenderHint(QPainter::Antialiasing, false);
    const qreal dot = step();
    for (int row = 0; row < m_rows.size(); ++row) {
        const QString &line = m_rows.at(row);
        for (int column = 0; column < line.size();) {
            if (line.at(column) != QLatin1Char('#')) {
                ++column;
                continue;
            }
            int end = column + 1;
            while (end < line.size() && line.at(end) == QLatin1Char('#'))
                ++end;
            painter->fillRect(QRectF(column * dot, row * dot, (end - column) * dot, dot), m_ink);
            column = end;
        }
    }
}
