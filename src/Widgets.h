#pragma once
#include <cmath>

#include <QtWidgets>

#include "Theme.h"

inline constexpr const char* kAppName = "2RX Optimizer";
inline constexpr const char* kAppVersion = "2.1.0";

// ---------- Логотип 2RX: скруглённый значок с «X» и стрелкой ускорения ----------
inline void drawLogo(QPainter& p, const QRectF& r) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.translate(r.topLeft());
    p.scale(r.width() / 100.0, r.height() / 100.0);
    QLinearGradient g(0, 0, 100, 100);
    g.setColorAt(0, QColor(167, 139, 250));
    g.setColorAt(1, QColor(109, 40, 217));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(QRectF(4, 4, 92, 92), 24, 24);
    p.setPen(QPen(Qt::white, 13, Qt::SolidLine, Qt::FlatCap));
    p.drawLine(QPointF(28, 28), QPointF(72, 72));
    p.drawLine(QPointF(72, 28), QPointF(28, 72));
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    QPolygonF arrow;
    arrow << QPointF(72, 18) << QPointF(84, 18) << QPointF(84, 30);
    p.drawPolygon(arrow);
    p.restore();
}

inline QIcon makeIcon() {
    QIcon ic;
    for (int sz : {16, 24, 32, 48, 64, 128, 256}) {
        QPixmap pm(sz, sz);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        drawLogo(p, QRectF(0, 0, sz, sz));
        ic.addPixmap(pm);
    }
    return ic;
}

class LogoMark : public QWidget {
public:
    explicit LogoMark(int size, QWidget* p = nullptr) : QWidget(p) { setFixedSize(size, size); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        drawLogo(p, QRectF(rect()));
    }
};

// ---------- Иконки (рисуются кодом, внешние файлы не нужны) ----------
enum class Ico { Dash, Bolt, Sliders, Chip, Cross, Gear, Wifi, Mouse, Power, Shield, Trash, Monitor };

inline void drawIcon(QPainter& p, Ico ic, const QRectF& r, const QColor& col, qreal w = 1.8) {
    const double PI = 3.14159265358979323846;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.translate(r.topLeft());
    p.scale(r.width() / 24.0, r.height() / 24.0);
    p.setPen(QPen(col, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    switch (ic) {
    case Ico::Dash:
        for (int x : {3, 14})
            for (int y : {3, 14}) p.drawRoundedRect(QRectF(x, y, 7, 7), 2, 2);
        break;
    case Ico::Bolt: {
        QPolygonF b;
        b << QPointF(13, 2.5) << QPointF(5, 13.5) << QPointF(11, 13.5) << QPointF(10, 21.5) << QPointF(19, 10) << QPointF(13, 10);
        p.drawPolygon(b);
        break;
    }
    case Ico::Sliders: {
        const double ys[3] = {6, 12, 18}, ks[3] = {9, 15, 8};
        for (int i = 0; i < 3; ++i) {
            p.drawLine(QPointF(4, ys[i]), QPointF(ks[i] - 3, ys[i]));
            p.drawLine(QPointF(ks[i] + 3, ys[i]), QPointF(20, ys[i]));
            p.drawEllipse(QPointF(ks[i], ys[i]), 2.2, 2.2);
        }
        break;
    }
    case Ico::Chip:
        p.drawRoundedRect(QRectF(6, 6, 12, 12), 2, 2);
        for (double t : {9.0, 12.0, 15.0}) {
            p.drawLine(QPointF(t, 3), QPointF(t, 6));
            p.drawLine(QPointF(t, 18), QPointF(t, 21));
            p.drawLine(QPointF(3, t), QPointF(6, t));
            p.drawLine(QPointF(18, t), QPointF(21, t));
        }
        break;
    case Ico::Cross:
        p.drawEllipse(QPointF(12, 12), 6.5, 6.5);
        p.drawLine(QPointF(12, 2), QPointF(12, 6));
        p.drawLine(QPointF(12, 18), QPointF(12, 22));
        p.drawLine(QPointF(2, 12), QPointF(6, 12));
        p.drawLine(QPointF(18, 12), QPointF(22, 12));
        p.drawPoint(QPointF(12, 12));
        break;
    case Ico::Gear:
        p.drawEllipse(QPointF(12, 12), 3.2, 3.2);
        p.drawEllipse(QPointF(12, 12), 7.2, 7.2);
        for (int i = 0; i < 8; ++i) {
            const double a = i * PI / 4.0;
            p.drawLine(QPointF(12 + 7.2 * std::cos(a), 12 + 7.2 * std::sin(a)),
                       QPointF(12 + 10.0 * std::cos(a), 12 + 10.0 * std::sin(a)));
        }
        break;
    case Ico::Wifi:
        for (double rad : {4.0, 8.0, 12.0}) p.drawArc(QRectF(12 - rad, 19 - rad, 2 * rad, 2 * rad), 45 * 16, 90 * 16);
        p.drawPoint(QPointF(12, 19));
        break;
    case Ico::Mouse:
        p.drawRoundedRect(QRectF(7, 3, 10, 18), 5, 5);
        p.drawLine(QPointF(12, 3), QPointF(12, 10));
        break;
    case Ico::Power:
        p.drawArc(QRectF(4, 5, 16, 16), 125 * 16, 290 * 16);
        p.drawLine(QPointF(12, 3), QPointF(12, 12));
        break;
    case Ico::Shield: {
        QPainterPath s;
        s.moveTo(12, 3);
        s.lineTo(20, 6);
        s.lineTo(20, 12);
        s.cubicTo(20, 17, 16, 20, 12, 21);
        s.cubicTo(8, 20, 4, 17, 4, 12);
        s.lineTo(4, 6);
        s.closeSubpath();
        p.drawPath(s);
        break;
    }
    case Ico::Trash:
        p.drawRoundedRect(QRectF(6, 8, 12, 13), 2, 2);
        p.drawLine(QPointF(4, 6), QPointF(20, 6));
        p.drawLine(QPointF(9, 6), QPointF(9, 3.5));
        p.drawLine(QPointF(9, 3.5), QPointF(15, 3.5));
        p.drawLine(QPointF(15, 3.5), QPointF(15, 6));
        p.drawLine(QPointF(10, 11), QPointF(10, 18));
        p.drawLine(QPointF(14, 11), QPointF(14, 18));
        break;
    case Ico::Monitor:
        p.drawRoundedRect(QRectF(3, 4, 18, 12), 2, 2);
        p.drawLine(QPointF(12, 16), QPointF(12, 20));
        p.drawLine(QPointF(8, 20), QPointF(16, 20));
        break;
    }
    p.restore();
}

// ---------- Подписи ----------
inline void tracking(QWidget* w, qreal px) {
    QFont f = w->font();
    f.setLetterSpacing(QFont::AbsoluteSpacing, px);
    w->setFont(f);
}
inline QLabel* tagLabel(const QString& t) {
    auto* l = new QLabel(t.toUpper());
    l->setObjectName("tag");
    tracking(l, 1.4);
    return l;
}
inline QLabel* titleLabel(const QString& t) {
    auto* l = new QLabel(t.toUpper());
    l->setObjectName("title");
    tracking(l, 1.6);
    return l;
}

// Цветная «плашка»-статус
inline void setChip(QLabel* l, const QString& text, const QColor& c) {
    l->setText(text.toUpper());
    l->setStyleSheet(QString("QLabel { padding:3px 9px; border-radius:10px; font-size:10px; font-weight:700;"
                             " color:%1; background:rgba(%2,%3,%4,38); }")
                         .arg(c.name()).arg(c.red()).arg(c.green()).arg(c.blue()));
}

// Подпись в одну строку, обрезаемая многоточием
class ElidedLabel : public QWidget {
public:
    explicit ElidedLabel(const QString& t, QWidget* p = nullptr) : QWidget(p), text_(t) {
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFixedHeight(QFontMetrics(font()).height() + 6);
        setToolTip(t);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setPen(QColor(pal().sub));
        p.drawText(rect(), Qt::AlignVCenter | Qt::AlignLeft, fontMetrics().elidedText(text_, Qt::ElideRight, width()));
    }

private:
    QString text_;
};

// ---------- Стеклянная карточка ----------
class HudCard : public QFrame {
public:
    explicit HudCard(QWidget* p = nullptr) : QFrame(p) {}

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath path;
        path.addRoundedRect(r, 16, 16);
        p.fillPath(path, QColor(pal().glass));
        QLinearGradient hl(r.topLeft(), r.bottomLeft());
        hl.setColorAt(0, QColor(255, 255, 255, 26));
        hl.setColorAt(0.45, QColor(255, 255, 255, 0));
        p.fillPath(path, hl);
        p.setPen(QPen(QColor(pal().glassBorder), 1));
        p.drawPath(path);
        QLinearGradient edge(r.left(), 0, r.right(), 0);
        QColor a(pal().accent);
        a.setAlpha(0);
        edge.setColorAt(0, a);
        a.setAlpha(150);
        edge.setColorAt(0.5, a);
        a.setAlpha(0);
        edge.setColorAt(1, a);
        p.setPen(QPen(QBrush(edge), 1.5));
        p.drawLine(QPointF(r.left() + 16, r.top() + 0.5), QPointF(r.right() - 16, r.top() + 0.5));
    }
};

// Квадратная плашка с иконкой
class IconBadge : public QWidget {
public:
    IconBadge(Ico ic, int size, QWidget* p = nullptr) : QWidget(p), ico_(ic) { setFixedSize(size, size); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QColor bg(pal().accent);
        bg.setAlpha(34);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(QRectF(rect()), 10, 10);
        const qreal m = width() * 0.26;
        drawIcon(p, ico_, QRectF(m, m, width() - 2 * m, height() - 2 * m), QColor(pal().accent), 1.7);
    }

private:
    Ico ico_;
};

// ---------- Переключатель ----------
class Switch : public QAbstractButton {
public:
    explicit Switch(QWidget* p = nullptr) : QAbstractButton(p) {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(46, 26);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setOpacity(isEnabled() ? 1.0 : 0.45);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        p.setPen(Qt::NoPen);
        p.setBrush(isChecked() ? QColor(pal().accent) : QColor(pal().border));
        p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
        const qreal d = r.height() - 6;
        const qreal x = isChecked() ? r.right() - 3 - d : r.left() + 3;
        p.setBrush(isChecked() ? QColor(pal().onAccent) : QColor(pal().sub));
        p.drawEllipse(QRectF(x, r.top() + 3, d, d));
    }
};

// ---------- Кнопка навигации с иконкой ----------
class NavButton : public QAbstractButton {
public:
    NavButton(Ico ic, const QString& text, QWidget* p = nullptr) : QAbstractButton(p), ico_(ic) {
        setText(text.toUpper());
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFixedHeight(44);
    }

protected:
    void enterEvent(QEnterEvent*) override { hover_ = true; update(); }
    void leaveEvent(QEvent*) override { hover_ = false; update(); }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(6, 2, -6, -2);
        const QColor acc(pal().accent);
        if (isChecked()) {
            QPainterPath pa;
            pa.addRoundedRect(r, 10, 10);
            QColor a = acc, b = acc;
            a.setAlpha(64);
            b.setAlpha(12);
            QLinearGradient g(r.topLeft(), r.topRight());
            g.setColorAt(0, a);
            g.setColorAt(1, b);
            p.fillPath(pa, g);
            p.setPen(Qt::NoPen);
            p.setBrush(acc);
            p.drawRoundedRect(QRectF(r.left(), r.top() + 11, 3, r.height() - 22), 1.5, 1.5);
        } else if (hover_) {
            QPainterPath pa;
            pa.addRoundedRect(r, 10, 10);
            p.fillPath(pa, QColor(255, 255, 255, 16));
        }
        const QColor c = isChecked() ? acc : QColor(pal().sidebarText);
        drawIcon(p, ico_, QRectF(r.left() + 16, r.center().y() - 10, 20, 20), c, 1.8);
        QFont f = font();
        f.setPointSizeF(9.5);
        f.setWeight(QFont::DemiBold);
        f.setLetterSpacing(QFont::AbsoluteSpacing, 0.9);
        p.setFont(f);
        p.setPen(c);
        p.drawText(QRectF(r.left() + 48, r.top(), r.width() - 52, r.height()), Qt::AlignVCenter | Qt::AlignLeft, text());
    }

private:
    Ico ico_;
    bool hover_ = false;
};

// ---------- Кнопки окна ----------
class WinButton : public QAbstractButton {
public:
    enum Kind { Min, Max, Restore, Close };
    explicit WinButton(Kind k, QWidget* p = nullptr) : QAbstractButton(p), kind_(k) {
        setFixedSize(42, 32);
        setFocusPolicy(Qt::NoFocus);
    }
    void setKind(Kind k) { kind_ = k; update(); }

protected:
    void enterEvent(QEnterEvent*) override { hover_ = true; update(); }
    void leaveEvent(QEvent*) override { hover_ = false; update(); }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (hover_) {
            p.setPen(Qt::NoPen);
            p.setBrush(kind_ == Close ? QColor(239, 68, 68, 210) : QColor(255, 255, 255, 28));
            p.drawRoundedRect(QRectF(rect()).adjusted(3, 3, -3, -3), 8, 8);
        }
        QPen pen(QColor(pal().text), 1.4);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
        const QPointF c = QRectF(rect()).center();
        switch (kind_) {
        case Min: p.drawLine(c + QPointF(-5, 0), c + QPointF(5, 0)); break;
        case Max: p.drawRoundedRect(QRectF(c.x() - 5, c.y() - 5, 10, 10), 1.5, 1.5); break;
        case Restore:
            p.drawRoundedRect(QRectF(c.x() - 5, c.y() - 3, 8, 8), 1.5, 1.5);
            p.drawLine(c + QPointF(-2, -5), c + QPointF(5, -5));
            p.drawLine(c + QPointF(5, -5), c + QPointF(5, 3));
            break;
        case Close:
            p.drawLine(c + QPointF(-5, -5), c + QPointF(5, 5));
            p.drawLine(c + QPointF(5, -5), c + QPointF(-5, 5));
            break;
        }
    }

private:
    Kind kind_;
    bool hover_ = false;
};

// ---------- Индикатор-полоса ----------
class MeterBar : public QWidget {
public:
    explicit MeterBar(QWidget* p = nullptr) : QWidget(p) { setFixedHeight(14); }
    void setValue(double v) { v_ = qBound(0.0, v, 100.0); update(); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(0, 2, 0, -2);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 22));
        p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
        const qreal w = qMax<qreal>(r.height(), r.width() * v_ / 100.0);
        QLinearGradient g(r.left(), 0, r.left() + w, 0);
        g.setColorAt(0, QColor(pal().accent));
        g.setColorAt(1, QColor("#E879F9"));
        p.setBrush(g);
        p.drawRoundedRect(QRectF(r.left(), r.top(), w, r.height()), r.height() / 2, r.height() / 2);
    }

private:
    double v_ = 0;
};

// ---------- График: плавная линия с заливкой ----------
class GraphWidget : public QWidget {
public:
    explicit GraphWidget(bool autoScale = false, double minMax = 1024, QWidget* p = nullptr)
        : QWidget(p), auto_(autoScale), minMax_(minMax) {
        setMinimumHeight(60);
    }
    void setFill(bool f) { fill_ = f; update(); }
    void push(double v, double v2 = -1) {
        d1_.append(v);
        if (d1_.size() > 60) d1_.removeFirst();
        if (v2 >= 0) {
            d2_.append(v2);
            if (d2_.size() > 60) d2_.removeFirst();
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect().adjusted(2, 8, -6, -2);
        p.setPen(QPen(QColor(255, 255, 255, 14), 1, Qt::DotLine));
        for (int i = 0; i <= 2; ++i) {
            const qreal y = r.top() + r.height() * i / 2.0;
            p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
        }
        double mx = 100;
        if (auto_) {
            mx = minMax_;
            for (double v : d1_) mx = qMax(mx, v);
            for (double v : d2_) mx = qMax(mx, v);
            mx *= 1.15;
        }
        auto draw = [&](const QVector<double>& d, QColor c, bool fill) {
            if (d.size() < 2) return;
            QVector<QPointF> pts;
            for (int i = 0; i < d.size(); ++i) {
                const qreal x = r.right() - r.width() * (d.size() - 1 - i) / 59.0;
                const qreal y = r.bottom() - r.height() * qBound(0.0, d[i] / mx, 1.0);
                pts << QPointF(x, y);
            }
            QPainterPath path;
            path.moveTo(pts[0]);
            for (int i = 1; i + 1 < pts.size(); ++i) path.quadTo(pts[i], (pts[i] + pts[i + 1]) / 2.0);
            path.lineTo(pts.last());
            if (fill) {
                QPainterPath area = path;
                area.lineTo(pts.last().x(), r.bottom());
                area.lineTo(pts.first().x(), r.bottom());
                area.closeSubpath();
                QLinearGradient g(0, r.top(), 0, r.bottom());
                QColor c1 = c, c2 = c;
                c1.setAlpha(95);
                c2.setAlpha(4);
                g.setColorAt(0, c1);
                g.setColorAt(1, c2);
                p.fillPath(area, g);
            }
            p.setPen(QPen(c, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(path);
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawEllipse(pts.last(), 3, 3);
        };
        draw(d1_, QColor(pal().accent), fill_);
        draw(d2_, QColor("#E879F9"), false);
    }

private:
    bool auto_;
    bool fill_ = true;
    double minMax_;
    QVector<double> d1_, d2_;
};

// ---------- Столбики пинга (потеря пакета = -1) ----------
class BarsWidget : public QWidget {
public:
    explicit BarsWidget(QWidget* p = nullptr) : QWidget(p) { setMinimumHeight(60); }
    void push(double v) {
        vals_.append(v);
        while (vals_.size() > 30) vals_.removeFirst();
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const int n = 30;
        const qreal gap = 4, bw = (width() - gap * (n - 1)) / n;
        double mx = 100;
        for (double v : vals_) mx = qMax(mx, v * 1.15);
        const qreal h = height() - 4;
        for (int i = 0; i < vals_.size(); ++i) {
            const double v = vals_[i];
            const qreal x = (n - vals_.size() + i) * (bw + gap);
            if (v < 0) {
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(248, 113, 113, 200));
                p.drawRoundedRect(QRectF(x, height() - 6, bw, 3), 1.5, 1.5);
                continue;
            }
            const qreal bh = qMax<qreal>(3, h * v / mx);
            QColor c = v < 40 ? QColor("#34D399") : v < 80 ? QColor("#6EE7B7") : v < 150 ? QColor("#FBBF24") : QColor("#F87171");
            QLinearGradient g(0, height() - bh, 0, height());
            QColor c2 = c;
            c2.setAlpha(90);
            g.setColorAt(0, c);
            g.setColorAt(1, c2);
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            p.drawRoundedRect(QRectF(x, height() - 2 - bh, bw, bh), 2, 2);
        }
    }

private:
    QVector<double> vals_;
};

// ---------- Своя рамка окна: тень, скругление, градиентный фон, изменение размера ----------
class ShellWidget : public QWidget {
public:
    static constexpr int kRing = 9;
    int sidebarW = 230;

    explicit ShellWidget(QWidget* p = nullptr) : QWidget(p) {
        setMouseTracking(true);
        applyMargins();
    }
    void setMaximizedState(bool m) {
        maximized_ = m;
        applyMargins();
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const int m = ring();
        const qreal rad = maximized_ ? 0 : 16;
        if (!maximized_) {  // мягкая тень по краю
            for (int i = 0; i < m; ++i) {
                const double t = (i + 1.0) / m;
                p.setPen(QPen(QColor(0, 0, 0, int(80 * t * t)), 1));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(QRectF(rect()).adjusted(i + 0.5, i + 0.5, -i - 0.5, -i - 0.5), rad + (m - i) * 0.7, rad + (m - i) * 0.7);
            }
        }
        const QRectF r = QRectF(rect()).adjusted(m, m, -m, -m);
        QPainterPath path;
        path.addRoundedRect(r, rad, rad);
        p.setClipPath(path);
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0, QColor(pal().bg));
        g.setColorAt(1, QColor(pal().bg2));
        p.fillRect(r, g);
        QColor glow(pal().glow);
        QRadialGradient r1(QPointF(r.right() - r.width() * 0.12, r.top() - r.height() * 0.05), r.width() * 0.55);
        r1.setColorAt(0, glow);
        glow.setAlpha(0);
        r1.setColorAt(1, glow);
        p.fillRect(r, r1);
        QColor glow2(pal().glow);
        glow2.setAlpha(glow2.alpha() / 2);
        QRadialGradient r2(QPointF(r.left() + sidebarW, r.bottom()), r.width() * 0.4);
        r2.setColorAt(0, glow2);
        glow2.setAlpha(0);
        r2.setColorAt(1, glow2);
        p.fillRect(r, r2);
        QColor sb(pal().sidebar);
        sb.setAlpha(225);
        p.fillRect(QRectF(r.left(), r.top(), sidebarW, r.height()), sb);
        p.setPen(QPen(QColor(255, 255, 255, 18), 1));
        p.drawLine(QPointF(r.left() + sidebarW, r.top()), QPointF(r.left() + sidebarW, r.bottom()));
        p.setClipping(false);
        p.setPen(QPen(QColor(pal().glassBorder), 1));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }
    void mouseMoveEvent(QMouseEvent* e) override { setCursor(shapeFor(edgesAt(e->position().toPoint()))); }
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() != Qt::LeftButton) return;
        const Qt::Edges ed = edgesAt(e->position().toPoint());
        if (ed != Qt::Edges() && window() && window()->windowHandle()) window()->windowHandle()->startSystemResize(ed);
    }

private:
    int ring() const { return maximized_ ? 0 : kRing; }
    void applyMargins() { setContentsMargins(ring(), ring(), ring(), ring()); }
    Qt::Edges edgesAt(const QPoint& pt) const {
        Qt::Edges e;
        if (maximized_) return e;
        if (pt.x() < kRing) e |= Qt::LeftEdge;
        if (pt.x() >= width() - kRing) e |= Qt::RightEdge;
        if (pt.y() < kRing) e |= Qt::TopEdge;
        if (pt.y() >= height() - kRing) e |= Qt::BottomEdge;
        return e;
    }
    static Qt::CursorShape shapeFor(Qt::Edges e) {
        if (e == (Qt::LeftEdge | Qt::TopEdge) || e == (Qt::RightEdge | Qt::BottomEdge)) return Qt::SizeFDiagCursor;
        if (e == (Qt::RightEdge | Qt::TopEdge) || e == (Qt::LeftEdge | Qt::BottomEdge)) return Qt::SizeBDiagCursor;
        if (e.testFlag(Qt::LeftEdge) || e.testFlag(Qt::RightEdge)) return Qt::SizeHorCursor;
        if (e.testFlag(Qt::TopEdge) || e.testFlag(Qt::BottomEdge)) return Qt::SizeVerCursor;
        return Qt::ArrowCursor;
    }
    bool maximized_ = false;
};
