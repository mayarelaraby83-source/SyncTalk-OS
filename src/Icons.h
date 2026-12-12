#pragma once
#include <QIcon>
#include <QPainter>
#include <QSvgRenderer>

inline QIcon syncIcon(const QString& name, const QColor& tint = {}) {
    QSvgRenderer svg(QStringLiteral(":/assets/") + name + ".svg");
    QPixmap pixmap(96, 96);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    svg.render(&painter);
    if (tint.isValid()) {
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(pixmap.rect(), tint);
    }
    painter.end();
    return QIcon(pixmap);
}
