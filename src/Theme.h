#pragma once
#include <QString>

// Палитра: светлая (фиолетово-белая) и тёмная (фиолетово-тёмная)
struct Palette {
    QString bg, card, text, sub, accent, accentHover, border, sidebar, sidebarText, onAccent;
};

inline Palette& pal() {
    static Palette p;
    return p;
}

// Применяет палитру и возвращает готовую таблицу стилей
inline QString applyTheme(bool dark) {
    Palette& p = pal();
    if (dark)
        p = {"#0D0A17", "#151024", "#ECE6FF", "#9A8DBF", "#A78BFA", "#BBA4FF", "#2B2145", "#0A0712", "#BDB1E0", "#140E26"};
    else
        p = {"#F4F0FD", "#FFFFFF", "#241743", "#7A6C9C", "#7C3AED", "#6D28D9", "#DDD1F7", "#ECE5FC", "#4A2F8C", "#FFFFFF"};

    QString s = R"(
QWidget { color:@text; font-family:'Segoe UI'; font-size:13px; }
QMainWindow, #page { background:@bg; }
QScrollArea { background:transparent; border:none; }
#sidebar { background:@sidebar; border-right:1px solid @border; }

QPushButton#nav { text-align:left; padding:13px 18px; border:none; border-left:3px solid transparent;
                  border-radius:0; color:@sidebarText; background:transparent; font-size:12px; font-weight:600; }
QPushButton#nav:hover { background:@border; }
QPushButton#nav:checked { background:@border; border-left:3px solid @accent; color:@accent; }

QLabel#big   { font-family:'Bahnschrift','Segoe UI'; font-size:32px; font-weight:600; }
QLabel#title { font-family:'Bahnschrift','Segoe UI'; font-size:21px; font-weight:600; }
QLabel#brand { font-family:'Bahnschrift','Segoe UI'; font-size:19px; font-weight:700; color:@accent; }
QLabel#sub   { color:@sub; }
QLabel#tag   { color:@sub; font-size:11px; font-weight:600; }

QPushButton#primary { background:@accent; color:@onAccent; border:none; border-radius:4px; padding:17px 22px;
                      font-family:'Bahnschrift','Segoe UI'; font-size:15px; font-weight:600; }
QPushButton#primary:hover { background:@accentHover; }
QPushButton#ghost { background:transparent; border:1px solid @accent; color:@accent; border-radius:4px; padding:9px 16px; font-weight:600; }
QPushButton#ghost:hover { background:@border; }

QComboBox, QLineEdit, QPlainTextEdit, QTextBrowser { background:@card; border:1px solid @border; border-radius:4px;
                    padding:6px; selection-background-color:@accent; selection-color:@onAccent; }
QComboBox QAbstractItemView { background:@card; selection-background-color:@accent; selection-color:@onAccent; }

QListWidget { background:@card; border:1px solid @border; border-radius:4px; padding:4px; outline:0; }
QListWidget::item { padding:9px 10px; border-radius:3px; }
QListWidget::item:hover:!selected { background:@border; }
QListWidget::item:selected { background:@accent; color:@onAccent; }

QCheckBox::indicator { width:16px; height:16px; border-radius:3px; border:1px solid @accent; background:@card; }
QCheckBox::indicator:checked { background:@accent; }

QSlider::groove:horizontal { height:4px; background:@border; border-radius:2px; }
QSlider::sub-page:horizontal { background:@accent; border-radius:2px; }
QSlider::handle:horizontal { background:@accent; width:14px; height:14px; margin:-5px 0; border-radius:7px; }

QScrollBar:vertical { background:transparent; width:10px; }
QScrollBar::handle:vertical { background:@border; border-radius:5px; min-height:24px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
)";
    s.replace("@accentHover", p.accentHover);
    s.replace("@onAccent", p.onAccent);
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
