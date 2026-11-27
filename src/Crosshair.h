#pragma once
#include <winsock2.h>
#include <windows.h>

#include <functional>

#include <QAbstractNativeEventFilter>
#include <QtWidgets>

#include "Theme.h"

// Параметры прицела
struct Crosshair {
    QString name = "Классика";
    int style = 0;  // 0 крест, 1 точка, 2 круг, 3 Т-образный
    int size = 10, thick = 2, gap = 4, opacity = 100, ox = 0, oy = 0;
    bool outline = true, dot = false;
    QColor color = QColor("#39FF88");

    QJsonObject toJson() const {
        return QJsonObject{{"name", name}, {"style", style}, {"size", size}, {"thick", thick}, {"gap", gap},
                           {"opacity", opacity}, {"ox", ox}, {"oy", oy}, {"outline", outline}, {"dot", dot},
                           {"color", color.name()}};
    }
    static Crosshair fromJson(const QJsonObject& o) {
        Crosshair c;
        c.name = o.value("name").toString(c.name);
        c.style = qBound(0, o.value("style").toInt(c.style), 3);
        c.size = qBound(0, o.value("size").toInt(c.size), 60);
        c.thick = qBound(1, o.value("thick").toInt(c.thick), 12);
        c.gap = qBound(0, o.value("gap").toInt(c.gap), 40);
        c.opacity = qBound(10, o.value("opacity").toInt(c.opacity), 100);
        c.ox = qBound(-200, o.value("ox").toInt(c.ox), 200);
        c.oy = qBound(-200, o.value("oy").toInt(c.oy), 200);
        c.outline = o.value("outline").toBool(c.outline);
        c.dot = o.value("dot").toBool(c.dot);
        QColor col(o.value("color").toString());
        if (col.isValid()) c.color = col;
        return c;
    }
};

// Готовые пресеты (общие стили; настоящих настроек конкретных игроков здесь нет)
inline QList<Crosshair> builtinCrosshairs() {
    auto mk = [](const QString& n, int st, int sz, int th, int gp, const char* col, bool dot) {
        Crosshair c;
        c.name = n; c.style = st; c.size = sz; c.thick = th; c.gap = gp; c.dot = dot;
        c.color = QColor(col);
        return c;
    };
    return {
        mk("Классика", 0, 10, 2, 4, "#39FF88", false),
        mk("Тонкий крест", 0, 12, 1, 3, "#FFFFFF", false),
        mk("Крест с точкой", 0, 8, 2, 5, "#00E5FF", true),
        mk("Агрессивный", 0, 7, 3, 2, "#FF2D55", false),
        mk("Точка", 1, 0, 2, 0, "#FF3B3B", false),
        mk("Мини-точка", 1, 0, 1, 0, "#FFFFFF", false),
        mk("Круг", 2, 14, 2, 0, "#C084FC", true),
        mk("Т-образный", 3, 9, 2, 4, "#FFE600", false),
    };
}

// Общая отрисовка для оверлея и предпросмотра
inline void drawCrosshair(QPainter& p, const QPointF& c, const Crosshair& x, qreal scale = 1.0) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setOpacity(x.opacity / 100.0);
    const int cx = qRound(c.x()), cy = qRound(c.y());
    const int sz = qRound(x.size * scale), th = qMax(1, qRound(x.thick * scale)), gp = qRound(x.gap * scale);
    const int h = th / 2;
    const QColor shadow(0, 0, 0, 220);

    QList<QRect> arms;
    if (x.style == 0 || x.style == 3) {
        arms << QRect(cx - gp - sz, cy - h, sz, th);           // лево
        arms << QRect(cx + gp, cy - h, sz, th);                // право
        arms << QRect(cx - h, cy + gp, th, sz);                // низ
        if (x.style == 0) arms << QRect(cx - h, cy - gp - sz, th, sz);  // верх (у «Т» его нет)
    }
    const int dotD = (x.style == 1) ? qMax(2, th * 2) : qMax(2, th + 1);
    const bool drawDot = (x.style == 1) || x.dot;

    if (x.style == 2) {
        if (x.outline) {
            p.setPen(QPen(shadow, th + 2));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(QPointF(cx, cy), sz, sz);
        }
        p.setPen(QPen(x.color, th));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(cx, cy), sz, sz);
    }
    if (x.outline) {
        for (const QRect& r : arms) p.fillRect(r.adjusted(-1, -1, 1, 1), shadow);
        if (drawDot) {
            p.setPen(Qt::NoPen);
            p.setBrush(shadow);
            p.drawEllipse(QPointF(cx, cy), dotD / 2.0 + 1, dotD / 2.0 + 1);
        }
    }
    for (const QRect& r : arms) p.fillRect(r, x.color);
    if (drawDot) {
        p.setPen(Qt::NoPen);
        p.setBrush(x.color);
        p.drawEllipse(QPointF(cx, cy), dotD / 2.0, dotD / 2.0);
    }
    p.restore();
}

// Прозрачное окно поверх всех приложений, через которое «проходят» клики.
// Это обычное окно: в игру оно не внедряется и память не читает.
class CrosshairOverlay : public QWidget {
public:
    CrosshairOverlay()
        : QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool |
                               Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus | Qt::NoDropShadowWindowHint) {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        QObject::connect(&keepTop_, &QTimer::timeout, this, [this] { raiseTop(); });
    }
    void setCrosshair(const Crosshair& c, QScreen* s) {
        x_ = c;
        screen_ = s;
        reposition();
        update();
    }
    void setActive(bool on) {
        if (on) {
            reposition();
            show();
            const HWND h = reinterpret_cast<HWND>(winId());
            LONG_PTR ex = GetWindowLongPtr(h, GWL_EXSTYLE);
            SetWindowLongPtr(h, GWL_EXSTYLE, ex | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT | WS_EX_LAYERED);
            raiseTop();
            keepTop_.start(1500);  // игры в окне без рамки иногда перекрывают оверлей
        } else {
            keepTop_.stop();
            hide();
        }
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        drawCrosshair(p, QPointF(width() / 2.0, height() / 2.0), x_);
    }

private:
    void raiseTop() {
        if (!isVisible()) return;
        SetWindowPos(reinterpret_cast<HWND>(winId()), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    void reposition() {
        QScreen* s = screen_ ? screen_ : QGuiApplication::primaryScreen();
        const int side = qMax(64, 2 * (x_.gap + x_.size + x_.thick + 8) + 8);
        setFixedSize(side, side);
        const QRect g = s->geometry();
        move(g.x() + g.width() / 2 - side / 2 + x_.ox, g.y() + g.height() / 2 - side / 2 + x_.oy);
    }
    Crosshair x_;
    QScreen* screen_ = nullptr;
    QTimer keepTop_;
};

// Предпросмотр в настройках
class CrosshairPreview : public QWidget {
public:
    explicit CrosshairPreview(QWidget* p = nullptr) : QWidget(p) { setMinimumSize(240, 240); }
    void set(const Crosshair& c) { x_ = c; update(); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#181822"));
        p.setPen(QColor(255, 255, 255, 16));
        for (int x = 0; x < width(); x += 20) p.drawLine(x, 0, x, height());
        for (int y = 0; y < height(); y += 20) p.drawLine(0, y, width(), y);
        p.setPen(QPen(QColor(pal().accent), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        drawCrosshair(p, QPointF(width() / 2.0, height() / 2.0), x_, 2.0);
    }

private:
    Crosshair x_;
};

// Глобальная горячая клавиша (работает, даже когда окно скрыто в трее)
class HotkeyFilter : public QAbstractNativeEventFilter {
public:
    std::function<void()> onHotkey;
    bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override {
        if (type == "windows_generic_MSG") {
            const MSG* m = static_cast<const MSG*>(message);
            if (m->message == WM_HOTKEY && m->wParam == 1) {
                if (onHotkey) onHotkey();
                return true;
            }
        }
        return false;
    }
};
