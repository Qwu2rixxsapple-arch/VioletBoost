#pragma once
#include <QString>

// Палитра 2RX Optimizer: единая фиолетово-тёмная тема.
// «Стекло» имитируется полупрозрачными поверхностями поверх градиентного фона.
struct Palette {
    QString bg, bg2, card, glass, glassBorder, glow, text, sub, accent, accentHover, border, sidebar, sidebarText, onAccent;
    bool dark = true;
};

inline Palette& pal() {
    static Palette p;
    return p;
}

inline QString applyTheme() {
    Palette& p = pal();
    p.bg = "#090613"; p.bg2 = "#160F2E"; p.card = "#171127";
    p.glass = "#14FFFFFF"; p.glassBorder = "#2EB79DFF"; p.glow = "#5AA78BFA";
    p.text = "#EEE8FF"; p.sub = "#A396C9"; p.accent = "#A78BFA"; p.accentHover = "#BBA4FF";
    p.border = "#2B2145"; p.sidebar = "#07040E"; p.sidebarText = "#BDB1E0"; p.onAccent = "#140E26";

    QString s = R"(
QWidget { color:@text; font-family:'Segoe UI'; font-size:13px; }
QScrollArea { background:transparent; border:none; }
QScrollArea > QWidget > QWidget { background:transparent; }

QLabel#big   { font-family:'Bahnschrift','Segoe UI'; font-size:30px; font-weight:600; }
QLabel#title { font-family:'Bahnschrift','Segoe UI'; font-size:20px; font-weight:600; }
QLabel#brand { font-family:'Bahnschrift','Segoe UI'; font-size:24px; font-weight:700; }
QLabel#sub   { color:@sub; }
QLabel#tag   { color:@sub; font-size:11px; font-weight:600; }

QPushButton { background:@card; border:1px solid @border; border-radius:8px; padding:7px 16px; }
QPushButton:hover { border-color:@accent; }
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
QListWidget::item { padding:8px 10px; border-radius:6px; }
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

QMenu { background:@card; border:1px solid @border; border-radius:10px; padding:6px; }
QMenu::item { padding:8px 24px; border-radius:6px; }
QMenu::item:selected { background:@accent; color:@onAccent; }
QMenu::separator { height:1px; background:@border; margin:6px 8px; }

QToolTip { background:@card; color:@text; border:1px solid @border; padding:6px; }
QDialog, QMessageBox, QColorDialog, QInputDialog { background:@bg2; }
)";
    s.replace("@accentHover", p.accentHover);
    s.replace("@onAccent", p.onAccent);
    s.replace("@accent", p.accent);
    s.replace("@sidebarText", p.sidebarText);
    s.replace("@sidebar", p.sidebar);
    s.replace("@bg2", p.bg2);
    s.replace("@bg", p.bg);
    s.replace("@card", p.card);
    s.replace("@text", p.text);
    s.replace("@sub", p.sub);
    s.replace("@border", p.border);
    return s;
}
