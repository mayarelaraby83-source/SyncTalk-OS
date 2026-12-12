#pragma once
#include <QPainter>
#include "LocalChannel.h"
#include <QSettings>
#include <QPainterPath>
#include <QWidget>
#include <algorithm>
#include <deque>

class FlowChart : public QWidget {
public:
    explicit FlowChart(QWidget* parent = nullptr) : QWidget(parent) { setMinimumHeight(200); }

    void reset() {
        points_.clear();
        lastSent_ = lastReceived_ = 0;
        update();
    }

    void sample(int sent, int received) {
        points_.emplace_back(sent - lastSent_, received - lastReceived_);
        lastSent_ = sent;
        lastReceived_ = received;
        if (points_.size() > 24) points_.pop_front();
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF graph = QRectF(rect()).adjusted(40, 14, -16, -31);
        int peak = 4;
        for (auto [sent, received] : points_) peak = std::max({peak, sent, received});
        const int step = (peak + 3) / 4;
        for (int i = 0; i <= 4; ++i) {
            const qreal y = graph.bottom() - i * graph.height() / 4;
            p.setPen(QColor(QSettings().value("dark", false).toBool() ? "#45405d" : "#e3dff4"));
            p.drawLine(QPointF(graph.left(), y), QPointF(graph.right(), y));
            p.setPen(QColor(QSettings().value("dark", false).toBool() ? "#c8bde4" : "#655a83"));
            p.drawText(QRectF(0, y - 9, 32, 18), Qt::AlignRight | Qt::AlignVCenter, QString::number(i * step));
        }
        const auto drawSeries = [&](bool outgoing, const QColor& color) {
            QPainterPath line;
            const auto start = graph.left();
            const auto span = std::max<std::size_t>(1, points_.size());
            line.moveTo(start, graph.bottom());
            for (std::size_t i = 0; i < points_.size(); ++i) {
                const auto value = outgoing ? points_[i].first : points_[i].second;
                const auto x = start + (i + 1) * graph.width() / span;
                const auto y = graph.bottom() - value * graph.height() / (4 * step);
                line.lineTo(x, y);
            }
            if (points_.empty()) return;
            auto fill = line;
            fill.lineTo(line.currentPosition().x(), graph.bottom());
            fill.closeSubpath();
            QLinearGradient fade(graph.topLeft(), graph.bottomLeft());
            QColor tint = color;
            tint.setAlpha(75);
            fade.setColorAt(0, tint);
            tint.setAlpha(0);
            fade.setColorAt(1, tint);
            p.fillPath(fill, fade);
            p.setPen(QPen(color, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(line);
        };
        drawSeries(true, QColor("#8b39ef"));
        drawSeries(false, QColor("#2981e5"));
        p.setPen(QColor(QSettings().value("dark", false).toBool() ? "#c8bde4" : "#655a83"));
        p.drawText(QRectF(0, graph.bottom() + 8, width(), 20), Qt::AlignCenter,
                   tr("2-second samples · latest 48 seconds"));
    }
private:
    std::deque<std::pair<int, int>> points_;
    int lastSent_ = 0;
    int lastReceived_ = 0;
};

class RingView : public QWidget {
public:
    explicit RingView(bool incoming, QWidget* parent = nullptr) : QWidget(parent), incoming_(incoming) { setMinimumHeight(82); }
    void setSnapshot(std::optional<RingSnapshot> value) { snapshot_ = value; update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        const bool dark = QSettings().value("dark", false).toBool();
        const QColor accent(incoming_ ? "#168bb5" : "#8050d9");
        const QColor ink(dark ? "#eee9ff" : "#30254b");
        const qreal w = (width()-35.0)/8;
        for(int i=0;i<MAX_MESSAGES;++i) {
            QRectF box((i%8)*(w+5), (i/8)*34, w, 29);
            bool used = snapshot_ && (i-snapshot_->head+MAX_MESSAGES)%MAX_MESSAGES < snapshot_->used;
            p.setBrush(used ? accent : QColor(dark ? "#353047" : "#eeeaf8"));
            p.setPen(QPen(snapshot_ && i==snapshot_->head ? QColor("#16a085") : snapshot_ && i==snapshot_->tail ? QColor("#e69a35") : QColor(dark ? "#514962" : "#d8d0eb"), 1.5));
            p.drawRoundedRect(box,5,5); p.setPen(used ? QColor(Qt::white) : ink);
            p.drawText(box,Qt::AlignCenter,QString::number(i));
        }
        p.setPen(ink); p.drawText(QRectF(0,68,width(),14),Qt::AlignLeft, tr("Green: head  ·  Amber: tail"));
    }
private:
    bool incoming_; std::optional<RingSnapshot> snapshot_;
};

class WelcomeArt : public QWidget {
public:
    explicit WelcomeArt(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumSize(300, 300);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto scale = std::min(width() / 440.0, height() / 430.0);
        p.translate((width() - 440 * scale) / 2, (height() - 430 * scale) / 2);
        p.scale(scale, scale);

        QRadialGradient glow(QPointF(233, 240), 204);
        glow.setColorAt(0, QColor(107, 45, 242, 145));
        glow.setColorAt(0.7, QColor(87, 47, 204, 60));
        glow.setColorAt(1, Qt::transparent);
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(QPointF(233, 240), 204, 204);

        p.save();
        p.translate(220, 222);
        p.rotate(-24);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(171, 131, 249, 90), 1.5));
        p.drawEllipse(QRectF(-207, -115, 414, 230));
        p.drawEllipse(QRectF(-192, -103, 384, 206));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#65dbff"));
        p.drawEllipse(QPointF(-191, 5), 4, 4);
        p.setBrush(QColor("#c28bff"));
        p.drawEllipse(QPointF(173, 45), 5, 5);
        p.restore();

        p.save();
        p.translate(115, 120);
        p.rotate(-11);
        QLinearGradient rim(0, 0, 244, 211);
        rim.setColorAt(0, QColor("#56c6fa"));
        rim.setColorAt(1, QColor("#9d4efa"));
        p.setPen(QPen(rim, 3));
        p.setBrush(QColor("#151647"));
        p.drawRoundedRect(QRectF(0, 0, 245, 186), 17, 17);
        QLinearGradient screen(12, 12, 230, 174);
        screen.setColorAt(0, QColor("#253c83"));
        screen.setColorAt(1, QColor("#301751"));
        p.setPen(Qt::NoPen);
        p.setBrush(screen);
        p.drawRoundedRect(QRectF(12, 12, 221, 160), 10, 10);
        p.setBrush(rim);
        QPolygonF deck;
        deck << QPointF(0, 185) << QPointF(245, 185) << QPointF(275, 221) << QPointF(-26, 221);
        p.drawPolygon(deck);
        p.setBrush(QColor("#21194a"));
        p.drawRoundedRect(QRectF(80, 198, 84, 9), 4, 4);
        p.restore();

        bubble(p, QRectF(137, 148, 163, 86), QColor("#7b45ec"), QColor("#b062ff"), false);
        bubble(p, QRectF(257, 225, 132, 68), QColor("#3465cb"), QColor("#53bafa"), true);
        bubble(p, QRectF(64, 94, 76, 53), QColor("#412573"), QColor("#8657e7"), true);
    }
private:
    static void bubble(QPainter& p, const QRectF& box, const QColor& first, const QColor& second, bool dots) {
        QLinearGradient gradient(box.topLeft(), box.bottomRight());
        gradient.setColorAt(0, second);
        gradient.setColorAt(1, first);
        p.setBrush(gradient);
        p.setPen(QPen(QColor(226, 208, 255, 180), 1.2));
        p.drawRoundedRect(box, 16, 16);
        p.setPen(Qt::NoPen);
        QPolygonF tail;
        tail << QPointF(box.left() + 17, box.bottom() - 2)
             << QPointF(box.left() + 38, box.bottom() - 2)
             << QPointF(box.left() + 17, box.bottom() + 13);
        p.drawPolygon(tail);
        p.setBrush(QColor("#f3eaff"));
        if (dots) {
            for (int i = -1; i <= 1; ++i) p.drawEllipse(box.center() + QPointF(i * 14, 0), 3.5, 3.5);
        } else {
            p.drawRoundedRect(QRectF(box.left() + 24, box.center().y() - 12, box.width() - 49, 8), 4, 4);
            p.drawRoundedRect(QRectF(box.left() + 24, box.center().y() + 6, box.width() - 77, 8), 4, 4);
        }
    }
};
