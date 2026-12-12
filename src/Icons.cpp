#include "Icons.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include <functional>

namespace {

// Draws in a 64x64 coordinate system onto a 96x96 pixmap (smooth when scaled down).
QIcon make(const QColor &c, const std::function<void(QPainter &, const QColor &)> &draw)
{
    QPixmap pm(96, 96);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(1.5, 1.5);
    draw(p, c);
    p.end();
    return QIcon(pm);
}

QPen stroke(const QColor &c, qreal w)
{
    return QPen(c, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
}

QPainterPath folderPath()
{
    QPainterPath path;
    path.moveTo(6, 14);
    path.lineTo(26, 14);
    path.lineTo(33, 22);
    path.lineTo(58, 22);
    path.lineTo(58, 52);
    path.lineTo(6, 52);
    path.closeSubpath();
    return path;
}

QPainterPath pagePath()
{
    QPainterPath pg;
    pg.moveTo(14, 6);
    pg.lineTo(38, 6);
    pg.lineTo(52, 20);
    pg.lineTo(52, 58);
    pg.lineTo(14, 58);
    pg.closeSubpath();
    return pg;
}

void plus(QPainter &p, const QColor &c, QPointF center, qreal r)
{
    p.setPen(stroke(c, 5));
    p.drawLine(QPointF(center.x() - r, center.y()), QPointF(center.x() + r, center.y()));
    p.drawLine(QPointF(center.x(), center.y() - r), QPointF(center.x(), center.y() + r));
}

} // namespace

namespace Icons {

QIcon folder(const QColor &color)
{
    return make(color, [](QPainter &p, const QColor &c) {
        p.setPen(stroke(c, 6));
        p.setBrush(c);
        p.drawPath(folderPath());
        p.setPen(stroke(c.lighter(140), 3));
        p.drawLine(QPointF(13, 31), QPointF(51, 31));
    });
}

QIcon file(const QColor &color)
{
    return make(color, [](QPainter &p, const QColor &c) {
        QColor fill = c;
        fill.setAlpha(45);
        p.setPen(stroke(c, 4));
        p.setBrush(fill);
        p.drawPath(pagePath());
        p.setBrush(Qt::NoBrush);
        QPainterPath fold;
        fold.moveTo(38, 6);
        fold.lineTo(38, 20);
        fold.lineTo(52, 20);
        p.drawPath(fold);
        p.drawLine(QPointF(22, 34), QPointF(44, 34));
        p.drawLine(QPointF(22, 42), QPointF(44, 42));
        p.drawLine(QPointF(22, 50), QPointF(36, 50));
    });
}

QIcon sidebar(const QColor &color)
{
    return make(color, [](QPainter &p, const QColor &c) {
        QColor panel = c;
        panel.setAlpha(110);
        p.setPen(Qt::NoPen);
        p.setBrush(panel);
        p.drawRoundedRect(QRectF(10, 14, 14, 36), 4, 4);
        p.setBrush(Qt::NoBrush);
        p.setPen(stroke(c, 5));
        p.drawRoundedRect(QRectF(8, 12, 48, 40), 8, 8);
        p.drawLine(QPointF(25, 12), QPointF(25, 52));
    });
}

QIcon newNote(const QColor &color)
{
    return make(color, [](QPainter &p, const QColor &c) {
        p.setPen(stroke(c, 4.5));
        p.setBrush(Qt::NoBrush);
        p.drawPath(pagePath());
        plus(p, c, QPointF(33, 38), 9);
    });
}

QIcon newFolder(const QColor &color)
{
    return make(color, [](QPainter &p, const QColor &c) {
        p.setPen(stroke(c, 4.5));
        p.setBrush(Qt::NoBrush);
        p.drawPath(folderPath());
        plus(p, c, QPointF(32, 37), 9);
    });
}

QIcon search(const QColor &color)
{
    return make(color, [](QPainter &p, const QColor &c) {
        p.setPen(stroke(c, 5.5));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(27, 27), 16, 16);
        p.drawLine(QPointF(39, 39), QPointF(54, 54));
    });
}

QIcon pin(const QColor &color)
{
    return make(color, [](QPainter &p, const QColor &c) {
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawEllipse(QPointF(32, 20), 13, 13);
        QPainterPath body;
        body.moveTo(24, 28);
        body.lineTo(40, 28);
        body.lineTo(46, 42);
        body.lineTo(18, 42);
        body.closeSubpath();
        p.drawPath(body);
        p.setPen(stroke(c, 5));
        p.drawLine(QPointF(32, 42), QPointF(32, 58));
    });
}

} // namespace Icons
