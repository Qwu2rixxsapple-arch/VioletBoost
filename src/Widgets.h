#pragma once
#include <QtWidgets>

#include "Theme.h"

inline constexpr const char* kAppName = "2RX Optimizer";
inline constexpr const char* kAppVersion = "2.0.0";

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

// ---------- Фон страницы: градиент и мягкие фиолетовые «свечения» ----------
class PageBg : public QWidget {
public:
    explicit PageBg(QWidget* p = nullptr) : QWidget(p) {}

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        QLinearGradient g(0, 0, width(), height());
        g.setColorAt(0, QColor(pal().bg));
        g.setColorAt(1, QColor(pal().bg2));
        p.fillRect(rect(), g);
        QColor glow(pal().glow);
        QRadialGradient r1(QPointF(width() * 0.88, -height() * 0.05), width() * 0.55);
        r1.setColorAt(0, glow);
        glow.setAlpha(0);
        r1.setColorAt(1, glow);
        p.fillRect(rect(), r1);
        QColor glow2(pal().glow);
        glow2.setAlpha(glow2.alpha() * 2 / 3);
        QRadialGradient r2(QPointF(0, height()), width() * 0.45);
        r2.setColorAt(0, glow2);
        glow2.setAlpha(0);
        r2.setColorAt(1, glow2);
        p.fillRect(rect(), r2);
    }
};

// ---------- Стеклянная карточка ----------
class HudCard : public QFrame {
    Q_OBJECT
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
        QLinearGradient hl(r.topLeft(), r.bottomLeft());  // блик сверху
        hl.setColorAt(0, QColor(255, 255, 255, pal().dark ? 26 : 90));
        hl.setColorAt(0.45, QColor(255, 255, 255, 0));
        p.fillPath(path, hl);
        p.setPen(QPen(QColor(pal().glassBorder), 1));
        p.drawPath(path);
        QLinearGradient edge(r.left(), 0, r.right(), 0);  // светящаяся линия сверху
        QColor a(pal().accent);
        a.setAlpha(0);
        edge.setColorAt(0, a);
        a.setAlpha(pal().dark ? 150 : 110);
        edge.setColorAt(0.5, a);
        a.setAlpha(0);
        edge.setColorAt(1, a);
        p.setPen(QPen(QBrush(edge), 1.5));
        p.drawLine(QPointF(r.left() + 16, r.top() + 0.5), QPointF(r.right() - 16, r.top() + 0.5));
    }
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
