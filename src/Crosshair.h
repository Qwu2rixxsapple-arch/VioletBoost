#pragma once
#include <winsock2.h>
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <functional>

#include <QAbstractNativeEventFilter>
#include <QtWidgets>

#include "Theme.h"

// Один слой прицела. Любой прицел — это набор слоёв.
struct XElem {
    int type = 0;  // 0 линия, 1 круг, 2 треугольник, 3 шеврон, 4 дуга
    int len = 10, thick = 2, gap = 4;
    int rot = 0, copies = 4, span = 360, arc = 60;
    int ox = 0, oy = 0, opacity = 100, outW = 1;
    bool fill = true, flip = false, outline = true, visible = true;
    QColor color = QColor("#39FF88"), outColor = QColor(0, 0, 0);

    QJsonObject toJson() const {
        return QJsonObject{{"type", type}, {"len", len}, {"thick", thick}, {"gap", gap}, {"rot", rot},
                           {"copies", copies}, {"span", span}, {"arc", arc}, {"ox", ox}, {"oy", oy},
                           {"opacity", opacity}, {"outW", outW}, {"fill", fill}, {"flip", flip},
                           {"outline", outline}, {"visible", visible}, {"color", color.name()},
                           {"outColor", outColor.name()}};
    }
    static XElem fromJson(const QJsonObject& o) {
        XElem e;
        e.type = qBound(0, o.value("type").toInt(e.type), 4);
        e.len = qBound(0, o.value("len").toInt(e.len), 100);
        e.thick = qBound(1, o.value("thick").toInt(e.thick), 30);
        e.gap = qBound(0, o.value("gap").toInt(e.gap), 100);
        e.rot = ((o.value("rot").toInt(e.rot) % 360) + 360) % 360;
        e.copies = qBound(1, o.value("copies").toInt(e.copies), 24);
        e.span = qBound(10, o.value("span").toInt(e.span), 360);
        e.arc = qBound(5, o.value("arc").toInt(e.arc), 360);
        e.ox = qBound(-150, o.value("ox").toInt(e.ox), 150);
        e.oy = qBound(-150, o.value("oy").toInt(e.oy), 150);
        e.opacity = qBound(5, o.value("opacity").toInt(e.opacity), 100);
        e.outW = qBound(0, o.value("outW").toInt(e.outW), 6);
        e.fill = o.value("fill").toBool(e.fill);
        e.flip = o.value("flip").toBool(e.flip);
        e.outline = o.value("outline").toBool(e.outline);
        e.visible = o.value("visible").toBool(e.visible);
        QColor c(o.value("color").toString());
        if (c.isValid()) e.color = c;
        QColor oc(o.value("outColor").toString());
        if (oc.isValid()) e.outColor = oc;
        return e;
    }
};

struct Crosshair {
    QString name = "Новый прицел";
    int scale = 100, opacity = 100, ox = 0, oy = 0;
    QList<XElem> elems;

    QJsonObject toJson() const {
        QJsonArray a;
        for (const XElem& e : elems) a.append(e.toJson());
        return QJsonObject{{"name", name}, {"scale", scale}, {"opacity", opacity}, {"ox", ox}, {"oy", oy}, {"elems", a}};
    }
    static Crosshair fromJson(const QJsonObject& o) {
        Crosshair c;
        c.name = o.value("name").toString(c.name);
        c.scale = qBound(30, o.value("scale").toInt(c.scale), 400);
        c.opacity = qBound(10, o.value("opacity").toInt(c.opacity), 100);
        c.ox = qBound(-300, o.value("ox").toInt(c.ox), 300);
        c.oy = qBound(-300, o.value("oy").toInt(c.oy), 300);
        for (const QJsonValue& v : o.value("elems").toArray()) {
            if (c.elems.size() >= 24) break;
            c.elems.append(XElem::fromJson(v.toObject()));
        }
        return c;
    }

    // Код для обмена прицелами
    QString toCode() const {
        const QByteArray raw = QJsonDocument(toJson()).toJson(QJsonDocument::Compact);
        return "2RX1:" + QString::fromLatin1(qCompress(raw, 9).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    }
    static bool fromCode(const QString& code, Crosshair& out) {
        const QString t = code.trimmed();
        if (!t.startsWith("2RX1:")) return false;
        const QByteArray raw = qUncompress(QByteArray::fromBase64(t.mid(5).toLatin1(), QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
        const QJsonDocument d = QJsonDocument::fromJson(raw);
        if (!d.isObject()) return false;
        out = fromJson(d.object());
        return !out.elems.isEmpty();
    }

    // Радиус, в который помещается весь прицел (для размера окна оверлея и предпросмотра)
    double boundRadius() const {
        double m = 4;
        for (const XElem& e : elems) {
            if (!e.visible) continue;
            m = std::max(m, std::hypot(double(e.ox), double(e.oy)) + e.gap + e.len + e.thick + e.outW + 3);
        }
        return m * scale / 100.0;
    }
};

// ---------- Готовые пресеты (общие стили; настоящих настроек конкретных игроков здесь нет) ----------
inline XElem xLine(int len, int thick, int gap, const char* col, int rot = 0, int copies = 4, int span = 360) {
    XElem e;
    e.type = 0; e.len = len; e.thick = thick; e.gap = gap; e.rot = rot; e.copies = copies; e.span = span;
    e.color = QColor(col);
    return e;
}
inline XElem xCircle(int diameter, int thick, bool fill, const char* col, int gap = 0, int copies = 1) {
    XElem e;
    e.type = 1; e.len = diameter; e.thick = thick; e.fill = fill; e.gap = gap; e.copies = copies;
    e.color = QColor(col);
    return e;
}

inline QList<Crosshair> builtinCrosshairs() {
    auto mk = [](const QString& n, const QList<XElem>& el) {
        Crosshair c;
        c.name = n;
        c.elems = el;
        return c;
    };
    XElem chev;
    chev.type = 3; chev.len = 9; chev.thick = 2; chev.gap = 4; chev.copies = 1; chev.rot = 0; chev.color = QColor("#22D3EE");
    XElem tri;
    tri.type = 2; tri.len = 7; tri.thick = 6; tri.gap = 5; tri.copies = 4; tri.color = QColor("#FACC15");
    XElem arcs;
    arcs.type = 4; arcs.len = 12; arcs.thick = 2; arcs.gap = 0; arcs.arc = 50; arcs.copies = 4; arcs.rot = 45; arcs.color = QColor("#A78BFA");
    return {
        mk("Классика", {xLine(10, 2, 4, "#39FF88")}),
        mk("Тонкий крест", {xLine(12, 1, 3, "#FFFFFF")}),
        mk("Крест с точкой", {xLine(8, 2, 5, "#00E5FF"), xCircle(3, 1, true, "#00E5FF")}),
        mk("Т-образный", {xLine(9, 2, 4, "#FFE600", 180, 3, 180)}),
        mk("Точка", {xCircle(4, 1, true, "#FF3B3B")}),
        mk("Мини-точка", {xCircle(2, 1, true, "#FFFFFF")}),
        mk("Круг с точкой", {xCircle(30, 2, false, "#C084FC"), xCircle(2, 1, true, "#C084FC")}),
        mk("Агрессивный", {xLine(7, 3, 2, "#FF2D55")}),
        mk("X-образный", {xLine(9, 2, 3, "#F97316", 45, 4)}),
        mk("Четыре точки", {xCircle(3, 1, true, "#FFFFFF", 10, 4)}),
        mk("Шеврон", {chev}),
        mk("Треугольники", {tri}),
        mk("Дуги", {arcs}),
    };
}

// ---------- Отрисовка ----------
inline void drawOneElem(QPainter& p, const XElem& e, qreal len, qreal th, qreal gp, qreal ow) {
    const QColor shadow = e.outColor;
    const bool hasOut = ow > 0.01;
    const qreal hollowW = th >= 4 ? 1.6 : 1.0;
    switch (e.type) {
    case 0: {  // линия / прямоугольник
        const qreal sx = (qRound(th) % 2) ? 0.5 : 0.0;  // нечётная толщина ложится на пиксели чётко
        const QRectF r(-th / 2.0 + sx, -(gp + len), th, len);
        if (e.fill) {
            if (hasOut) p.fillRect(r.adjusted(-ow, -ow, ow, ow), shadow);
            p.fillRect(r, e.color);
        } else {
            p.setBrush(Qt::NoBrush);
            if (hasOut) {
                p.setPen(QPen(shadow, hollowW + 2 * ow, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
                p.drawRect(r);
            }
            p.setPen(QPen(e.color, hollowW, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
            p.drawRect(r);
        }
        break;
    }
    case 1: {  // круг / кольцо
        const QPointF cc(0, -gp);
        const qreal rad = len / 2.0;
        if (e.fill) {
            p.setPen(Qt::NoPen);
            if (hasOut) {
                p.setBrush(shadow);
                p.drawEllipse(cc, rad + ow, rad + ow);
            }
            p.setBrush(e.color);
            p.drawEllipse(cc, rad, rad);
        } else {
            p.setBrush(Qt::NoBrush);
            if (hasOut) {
                p.setPen(QPen(shadow, th + 2 * ow));
                p.drawEllipse(cc, rad, rad);
            }
            p.setPen(QPen(e.color, th));
            p.drawEllipse(cc, rad, rad);
        }
        break;
    }
    case 2: {  // треугольник
        QPolygonF tri;
        if (!e.flip) tri << QPointF(0, -(gp + len)) << QPointF(-th / 2.0, -gp) << QPointF(th / 2.0, -gp);
        else tri << QPointF(0, -gp) << QPointF(-th / 2.0, -(gp + len)) << QPointF(th / 2.0, -(gp + len));
        if (e.fill) {
            if (hasOut) {
                p.setPen(QPen(shadow, 2 * ow, Qt::SolidLine, Qt::RoundCap, Qt::MiterJoin));
                p.setBrush(shadow);
                p.drawPolygon(tri);
            }
            p.setPen(Qt::NoPen);
            p.setBrush(e.color);
            p.drawPolygon(tri);
        } else {
            p.setBrush(Qt::NoBrush);
            if (hasOut) {
                p.setPen(QPen(shadow, hollowW + 2 * ow, Qt::SolidLine, Qt::RoundCap, Qt::MiterJoin));
                p.drawPolygon(tri);
            }
            p.setPen(QPen(e.color, hollowW, Qt::SolidLine, Qt::RoundCap, Qt::MiterJoin));
            p.drawPolygon(tri);
        }
        break;
    }
    case 3: {  // шеврон
        QPainterPath path;
        path.moveTo(-len * 0.7, -gp + len * 0.7);
        path.lineTo(0, -gp);
        path.lineTo(len * 0.7, -gp + len * 0.7);
        p.setBrush(Qt::NoBrush);
        if (hasOut) {
            p.setPen(QPen(shadow, th + 2 * ow, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
            p.drawPath(path);
        }
        p.setPen(QPen(e.color, th, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
        p.drawPath(path);
        break;
    }
    case 4: {  // дуга
        const qreal rad = qMax<qreal>(1.0, len + gp);
        const QRectF rc(-rad, -rad, 2 * rad, 2 * rad);
        const int start = int((90.0 - e.arc / 2.0) * 16.0), spanA = int(e.arc * 16.0);
        p.setBrush(Qt::NoBrush);
        if (hasOut) {
            p.setPen(QPen(shadow, th + 2 * ow, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(rc, start, spanA);
        }
        p.setPen(QPen(e.color, th, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(rc, start, spanA);
        break;
    }
    }
}

inline void drawCrosshair(QPainter& p, const QPointF& c, const Crosshair& x, qreal zoom = 1.0) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    const qreal k = zoom * x.scale / 100.0;
    const qreal gop = x.opacity / 100.0;
    for (const XElem& e : x.elems) {
        if (!e.visible) continue;
        const int n = qMax(1, e.copies);
        const qreal len = e.len * k, th = qMax<qreal>(1.0, e.thick * k), gp = e.gap * k;
        const qreal ow = e.outline ? e.outW * k : 0.0;
        for (int i = 0; i < n; ++i) {
            qreal ang = e.rot;
            if (n > 1) ang = (e.span >= 360) ? e.rot + i * 360.0 / n : e.rot - e.span / 2.0 + i * e.span / double(n - 1);
            p.save();
            p.translate(QPointF(qRound(c.x()) + e.ox * k, qRound(c.y()) + e.oy * k));
            p.rotate(ang);
            p.setOpacity(gop * e.opacity / 100.0);
            drawOneElem(p, e, len, th, gp, ow);
            p.restore();
        }
    }
    p.restore();
}

// ---------- Оверлей: прозрачное окно поверх всех приложений, клики проходят насквозь ----------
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
        drawCrosshair(p, QPointF(width() / 2.0, height() / 2.0), x_, 1.0);
    }

private:
    void raiseTop() {
        if (!isVisible()) return;
        SetWindowPos(reinterpret_cast<HWND>(winId()), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    void reposition() {
        QScreen* s = screen_ ? screen_ : QGuiApplication::primaryScreen();
        const int side = qBound(64, int(2 * x_.boundRadius()) + 8, 700);
        setFixedSize(side, side);
        const QRect g = s->geometry();
        move(g.x() + g.width() / 2 - side / 2 + x_.ox, g.y() + g.height() / 2 - side / 2 + x_.oy);
    }
    Crosshair x_;
    QScreen* screen_ = nullptr;
    QTimer keepTop_;
};

// ---------- Предпросмотр ----------
class CrosshairPreview : public QWidget {
public:
    explicit CrosshairPreview(QWidget* p = nullptr) : QWidget(p) { setFixedSize(300, 300); }
    void set(const Crosshair& c) {
        x_ = c;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(rect()), 14, 14);
        p.setClipPath(clip);
        QLinearGradient g(0, 0, width(), height());
        g.setColorAt(0, QColor("#1B1B2A"));
        g.setColorAt(1, QColor("#10101A"));
        p.fillRect(rect(), g);
        p.setPen(QColor(255, 255, 255, 14));
        for (int x = 0; x < width(); x += 20) p.drawLine(x, 0, x, height());
        for (int y = 0; y < height(); y += 20) p.drawLine(0, y, width(), y);
        const double r = x_.elems.isEmpty() ? 10.0 : x_.boundRadius();
        const double zoom = qBound(1.0, 0.92 * (width() / 2.0) / r, 6.0);
        drawCrosshair(p, QPointF(width() / 2.0, height() / 2.0), x_, zoom);
        p.setClipping(false);
        p.setPen(QPen(QColor(pal().glassBorder), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);
        p.setPen(QColor(255, 255, 255, 120));
        QFont f = font();
        f.setPointSizeF(8);
        p.setFont(f);
        p.drawText(QRect(10, height() - 22, width() - 20, 16), Qt::AlignRight | Qt::AlignVCenter, QString("увеличение ×%1").arg(zoom, 0, 'f', 1));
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
