#pragma once
#include "Icons.h"
#include <QPainter>
#include <QPushButton>
#include <QStyleOptionButton>

class ModeTile : public QPushButton {
public:
    ModeTile(const QString& title, const QString& description, bool local)
        : QPushButton(title), description_(description), glyph_(syncIcon(local ? "local" : "network", QColor(Qt::white))) {
        setAccessibleDescription(description);
        setProperty("role", "mode");
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(180);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QStyleOptionButton option;
        initStyleOption(&option);
        option.text.clear();
        QPainter painter(this);
        style()->drawControl(QStyle::CE_PushButton, &option, &painter, this);
        painter.setRenderHint(QPainter::Antialiasing);

        const qreal center = width() / 2.0;
        const qreal y = height() / 2.0 - 32;
        QLinearGradient gradient(center - 23, y - 23, center + 23, y + 23);
        gradient.setColorAt(0, QColor("#af8afd"));
        gradient.setColorAt(1, QColor("#642ad3"));
        painter.setPen(Qt::NoPen);
        painter.setBrush(gradient);
        painter.drawRoundedRect(QRectF(center - 25, y - 25, 50, 50), 14, 14);
        glyph_.paint(&painter, QRect(qRound(center - 16), qRound(y - 16), 32, 32));

        QFont titleFont = font();
        titleFont.setPixelSize(20);
        titleFont.setBold(true);
        painter.setPen(QColor("#271744"));
        painter.setFont(titleFont);
        painter.drawText(QRectF(12, y + 34, width() - 24, 28), Qt::AlignCenter, text());

        QFont captionFont = font();
        captionFont.setPixelSize(13);
        captionFont.setBold(false);
        painter.setPen(QColor("#604e79"));
        painter.setFont(captionFont);
        painter.drawText(QRectF(10, y + 64, width() - 20, 27),
                         Qt::AlignCenter | Qt::TextWordWrap, description_);

        if (isChecked()) {
            const QPointF selected(width() - 24, 24);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor("#873ce8"));
            painter.drawEllipse(selected, 10, 10);
            painter.setPen(QPen(Qt::white, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            QPolygonF tick;
            tick << selected + QPointF(-4, 0) << selected + QPointF(-1, 3) << selected + QPointF(4, -3);
            painter.drawPolyline(tick);
        }
    }

private:
    QString description_;
    QIcon glyph_;
};

