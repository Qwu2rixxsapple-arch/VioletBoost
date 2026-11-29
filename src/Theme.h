#pragma once
#include <QString>

// Палитра 2RX Optimizer: тёмная (фиолетово-тёмная) и светлая (фиолетово-белая).
// «Стекло» имитируется полупрозрачными поверхностями поверх градиентного фона.
struct Palette {
    QString bg, bg2, card, glass, glassBorder, glow, text, sub, accent, accentHover, border, sidebar, sidebarText, onAccent;
    bool dark = true;
};

inline Palette& pal() {
    static Palette p;
    return p;
}

inline QString applyTheme(bool dark) {
    Palette& p = pal();
    p.dark = dark;
    if (dark) {
        p.bg = "#0B0816"; p.bg2 = "#171031"; p.card = "#171127";
        p.glass = "#14FFFFFF"; p.glassBorder = "#2EB79DFF"; p.glow = "#55A78BFA";
        p.text = "#EEE8FF"; p.sub = "#A396C9"; p.accent = "#A78BFA"; p.accentHover = "#BBA4FF";
        p.border = "#2B2145"; p.sidebar = "#09060F"; p.sidebarText = "#BDB1E0"; p.onAccent = "#140E26";
    } else {
        p.bg = "#F1EBFF"; p.bg2 = "#FFFFFF"; p.card = "#FFFFFF";
        p.glass = "#B8FFFFFF"; p.glassBorder = "#55A78BFA"; p.glow = "#44A78BFA";
        p.text = "#241743"; p.sub = "#7A6C9C"; p.accent = "#7C3AED"; p.accentHover = "#6D28D9";
        p.border = "#DDD1F7"; p.sidebar = "#EDE5FF"; p.sidebarText = "#4A2F8C"; p.onAccent = "#FFFFFF";
    }

    QString s = R"(
QWidget { color:@text; font-family:'Segoe UI'; font-size:13px; }
QMainWindow { background:@bg; }
QScrollArea { background:transparent; border:none; }
QScrollArea > QWidget > QWidget { background:transparent; }
#sidebar { background:@sidebar; border-right:1px solid @border; }

QPushButton#nav { text-align:left; padding:13px 18px; border:none; border-left:3px solid transparent;
                  border-radius:0; color:@sidebarText; background:transparent; font-size:12px; font-weight:600; }
QPushButton#nav:hover { background:@border; }
QPushButton#nav:checked { background:@border; border-left:3px solid @accent; color:@accent; }

QLabel#big   { font-family:'Bahnschrift','Segoe UI'; font-size:32px; font-weight:600; }
QLabel#title { font-family:'Bahnschrift','Segoe UI'; font-size:21px; font-weight:600; }
QLabel#brand { font-family:'Bahnschrift','Segoe UI'; font-size:24px; font-weight:700; }
QLabel#sub   { color:@sub; }
QLabel#tag   { color:@sub; font-size:11px; font-weight:600; }

QPushButton#primary { background:@accent; color:@onAccent; border:none; border-radius:10px; padding:17px 22px;
                      font-family:'Bahnschrift','Segoe UI'; font-size:15px; font-weight:600; }
QPushButton#primary:hover { background:@accentHover; }
QPushButton#ghost { background:transparent; border:1px solid @accent; color:@accent; border-radius:10px; padding:9px 16px; font-weight:600; }
QPushButton#ghost:hover { background:@border; }
QPushButton#ghost:disabled { color:@sub; border-color:@border; }

QComboBox, QLineEdit, QPlainTextEdit, QTextBrowser { background:@card; border:1px solid @border; border-radius:8px;
                    padding:7px; selection-background-color:@accent; selection-color:@onAccent; }
QComboBox QAbstractItemView { background:@card; selection-background-color:@accent; selection-color:@onAccent; }

QListWidget { background:@card; border:1px solid @border; border-radius:10px; padding:4px; outline:0; }
QListWidget::item { padding:9px 10px; border-radius:6px; }
QListWidget::item:hover:!selected { background:@border; }
QListWidget::item:selected { background:@accent; color:@onAccent; }

QCheckBox::indicator { width:16px; height:16px; border-radius:4px; border:1px solid @accent; background:@card; }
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
