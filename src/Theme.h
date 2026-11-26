#pragma once
#include <QString>

// Палитра: светлая (фиолетово-белая) и тёмная (фиолетово-тёмная)
struct Palette {
    QString bg, card, text, sub, accent, accentHover, border, sidebar, sidebarText;
};

inline Palette& pal() {
    static Palette p;
    return p;
}

// Применяет палитру и возвращает готовую таблицу стилей
inline QString applyTheme(bool dark) {
    Palette& p = pal();
    if (dark)
        p = {"#120E1D", "#1D1630", "#EEE8FF", "#A99CCB", "#A78BFA", "#B79DFF", "#33274F", "#0D0A16", "#CFC4F0"};
    else
        p = {"#F5F1FF", "#FFFFFF", "#2A1A4E", "#7A6A9E", "#7C3AED", "#6D28D9", "#E3D8FB", "#EDE5FF", "#4C2D8F"};

    QString s = R"(
QWidget { color:@text; font-family:'Segoe UI'; font-size:13px; }
QMainWindow, #page { background:@bg; }
#sidebar { background:@sidebar; border-right:1px solid @border; }
QPushButton#nav { text-align:left; padding:11px 16px; border:none; border-radius:10px;
                  color:@sidebarText; background:transparent; font-size:14px; }
QPushButton#nav:hover { background:@border; }
QPushButton#nav:checked { background:@accent; color:white; }
#card { background:@card; border:1px solid @border; border-radius:14px; }
QLabel#big { font-size:26px; font-weight:600; }
QLabel#title { font-size:20px; font-weight:600; }
QLabel#sub { color:@sub; }
QPushButton#primary { background:@accent; color:white; border:none; border-radius:12px;
                      padding:14px 22px; font-size:15px; font-weight:600; }
QPushButton#primary:hover { background:@accentHover; }
QPushButton#ghost { background:transparent; border:1px solid @accent; color:@accent;
                    border-radius:10px; padding:9px 16px; }
QPushButton#ghost:hover { background:@border; }
QComboBox, QLineEdit, QPlainTextEdit, QTextBrowser { background:@card; border:1px solid @border;
                    border-radius:8px; padding:6px; selection-background-color:@accent; selection-color:white; }
QComboBox QAbstractItemView { background:@card; selection-background-color:@accent; selection-color:white; }
QCheckBox::indicator { width:18px; height:18px; border-radius:5px; border:1px solid @accent; background:@card; }
QCheckBox::indicator:checked { background:@accent; }
QScrollBar:vertical { background:transparent; width:10px; }
QScrollBar::handle:vertical { background:@border; border-radius:5px; min-height:24px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
)";
    // порядок важен: длинные токены раньше коротких
    s.replace("@accentHover", p.accentHover);
    s.replace("@accent", p.accent);
    s.replace("@sidebarText", p.sidebarText);
    s.replace("@sidebar", p.sidebar);
    s.replace("@bg", p.bg);
    s.replace("@card", p.card);
    s.replace("@text", p.text);
    s.replace("@sub", p.sub);
    s.replace("@border", p.border);
    return s;
}
