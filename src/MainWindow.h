#pragma once
#include "SystemMonitor.h"
#include "Optimizer.h"
#include "Profiles.h"
#include "Theme.h"

#include <memory>

#include <QtWidgets>
#include <QLocalServer>
#include <QLocalSocket>

// Иконка рисуется кодом (молния на фиолетовом фоне) — отдельных файлов не нужно
inline QIcon makeIcon() {
    QIcon ic;
    for (int sz : {16, 24, 32, 48, 64, 128, 256}) {
        QPixmap pm(sz, sz);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(0, 0, sz, sz);
        g.setColorAt(0, QColor("#A78BFA"));
        g.setColorAt(1, QColor("#6D28D9"));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawRoundedRect(QRectF(0, 0, sz, sz), sz * 0.24, sz * 0.24);
        const double pts[6][2] = {{.56, .12}, {.26, .56}, {.46, .56}, {.40, .88}, {.74, .40}, {.54, .40}};
        QPolygonF b;
        for (auto& q : pts) b << QPointF(q[0] * sz, q[1] * sz);
        p.setBrush(Qt::white);
        p.drawPolygon(b);
        ic.addPixmap(pm);
    }
    return ic;
}

// ---------- График нагрузки ----------
class GraphWidget : public QWidget {
    Q_OBJECT
public:
    explicit GraphWidget(bool autoScale = false, QWidget* p = nullptr) : QWidget(p), auto_(autoScale) {
        setMinimumHeight(70);
    }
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
        QRectF r = rect().adjusted(1, 4, -1, -2);
        p.setPen(QPen(QColor(pal().border), 1));
        for (int i = 0; i <= 2; ++i) {
            qreal y = r.top() + r.height() * i / 2.0;
            p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
        }
        double mx = 100;
        if (auto_) {
            mx = 1024;
            for (double v : d1_) mx = qMax(mx, v);
            for (double v : d2_) mx = qMax(mx, v);
            mx *= 1.15;
        }
        auto draw = [&](const QVector<double>& d, QColor c, bool fill) {
            if (d.size() < 2) return;
            QPainterPath path;
            qreal fx = 0, lx = 0;
            for (int i = 0; i < d.size(); ++i) {
                qreal x = r.right() - r.width() * (d.size() - 1 - i) / 59.0;
                qreal y = r.bottom() - r.height() * qBound(0.0, d[i] / mx, 1.0);
                if (i == 0) { path.moveTo(x, y); fx = x; } else path.lineTo(x, y);
                lx = x;
            }
            if (fill) {
                QPainterPath area = path;
                area.lineTo(lx, r.bottom());
                area.lineTo(fx, r.bottom());
                area.closeSubpath();
                QLinearGradient g(0, r.top(), 0, r.bottom());
                QColor c1 = c, c2 = c;
                c1.setAlpha(110); c2.setAlpha(8);
                g.setColorAt(0, c1); g.setColorAt(1, c2);
                p.fillPath(area, g);
            }
            p.setPen(QPen(c, 2));
            p.setBrush(Qt::NoBrush);
            p.drawPath(path);
        };
        draw(d1_, QColor(pal().accent), true);
        draw(d2_, QColor(pal().accentHover).lighter(130), false);
    }

private:
    bool auto_;
    QVector<double> d1_, d2_;
};

// ---------- Карточка метрики ----------
class MetricCard : public QFrame {
public:
    MetricCard(const QString& title, bool autoScale = false, QWidget* p = nullptr) : QFrame(p) {
        setObjectName("card");
        auto* l = new QVBoxLayout(this);
        l->setContentsMargins(18, 14, 18, 14);
        auto* t = new QLabel(title);
        t->setObjectName("sub");
        value = new QLabel("—");
        value->setObjectName("big");
        detail = new QLabel(" ");
        detail->setObjectName("sub");
        detail->setWordWrap(true);
        graph = new GraphWidget(autoScale);
        l->addWidget(t);
        l->addWidget(value);
        l->addWidget(detail);
        l->addWidget(graph, 1);
    }
    QLabel *value, *detail;
    GraphWidget* graph;
};

// ---------- Главное окно ----------
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow() {
        setWindowTitle("Violet Boost");
        setWindowIcon(makeIcon());
        resize(1180, 780);
        QSettings st;
        dark_ = st.value("dark", false).toBool();
        loadProfiles();

        auto* central = new QWidget;
        auto* h = new QHBoxLayout(central);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(0);
        h->addWidget(buildSidebar());
        pages_ = new QStackedWidget;
        pages_->addWidget(buildDashboard());
        pages_->addWidget(buildOptimize());
        pages_->addWidget(buildHardware());
        h->addWidget(pages_, 1);
        setCentralWidget(central);

        opt_ = std::make_unique<Optimizer>([this](const QString& m) { log(m); });
        refreshTheme();
        buildTray();

        // Второй запуск просто показывает уже работающее окно
        QLocalServer::removeServer("VioletBoostSingleton");
        server_ = new QLocalServer(this);
        server_->listen("VioletBoostSingleton");
        connect(server_, &QLocalServer::newConnection, this, [this] {
            while (QLocalSocket* c = server_->nextPendingConnection()) c->deleteLater();
            showFromTray();
        });
        connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { opt_->revert(); });

        if (opt_->hasPending()) {
            log("Найдены незавершённые изменения прошлой сессии — возвращаю настройки...");
            opt_->revert();
        }
        updateButtons();

        connect(&monTimer_, &QTimer::timeout, this, &MainWindow::tick);
        connect(&watchTimer_, &QTimer::timeout, this, &MainWindow::watch);
        monTimer_.start(1000);
        watchTimer_.start(2000);
        tick();
        watch();
    }

protected:
public:
    bool trayAvailable() const { return tray_ && tray_->isVisible(); }

protected:
    // Крестик убирает окно в трей, приложение продолжает работать в фоне.
    // Полный выход — пункт «Выход» в меню значка; при нём все настройки возвращаются назад.
    void closeEvent(QCloseEvent* e) override {
        if (!quitting_ && trayAvailable() && !qGuiApp->isSavingSession()) {
            hide();
            e->ignore();
            if (!hintShown_) {
                hintShown_ = true;
                tray_->showMessage("Violet Boost", "Приложение продолжает работать в трее. Выход — через меню значка.",
                                   QSystemTrayIcon::Information, 4000);
            }
            return;
        }
        {
            WaitCursor w;
            opt_->revert();
        }
        e->accept();
        QTimer::singleShot(0, qApp, &QCoreApplication::quit);  // окно было последним
    }

private:
    struct WaitCursor {
        WaitCursor() { QGuiApplication::setOverrideCursor(Qt::WaitCursor); }
        ~WaitCursor() { QGuiApplication::restoreOverrideCursor(); }
    };

    // ----- профили -----
    void loadProfiles() {
        profiles_ = defaultProfiles();
        QSettings st;
        for (const QString& line : st.value("custom").toStringList()) {
            auto parts = line.split('|');
            if (parts.size() < 2) continue;
            profiles_.append({parts[0], parts[1].split(';', Qt::SkipEmptyParts), true, true, true});
        }
        for (Profile& p : profiles_) {
            p.fps = st.value("pf/" + p.name + "/fps", p.fps).toBool();
            p.ping = st.value("pf/" + p.name + "/ping", p.ping).toBool();
        }
    }
    void saveCustom() {
        QStringList l;
        for (const Profile& p : profiles_)
            if (p.custom) l << p.name + "|" + p.exes.join(';');
        QSettings().setValue("custom", l);
    }
    const Profile& cur() const { return profiles_[qMax(0, profileBox_->currentIndex())]; }

    // ----- построение интерфейса -----
    QWidget* buildSidebar() {
        auto* w = new QWidget;
        w->setObjectName("sidebar");
        w->setFixedWidth(220);
        auto* l = new QVBoxLayout(w);
        l->setContentsMargins(14, 22, 14, 16);
        l->setSpacing(6);
        auto* logo = new QLabel("Violet Boost");
        logo->setObjectName("title");
        l->addWidget(logo);
        l->addSpacing(16);
        auto* grp = new QButtonGroup(this);
        const QStringList names = {"Панель", "Оптимизация", "Железо"};
        for (int i = 0; i < names.size(); ++i) {
            auto* b = new QPushButton(names[i]);
            b->setObjectName("nav");
            b->setCheckable(true);
            b->setChecked(i == 0);
            grp->addButton(b, i);
            l->addWidget(b);
        }
        connect(grp, &QButtonGroup::idClicked, this, [this](int id) { pages_->setCurrentIndex(id); });
        l->addStretch();
        themeBtn_ = new QPushButton;
        themeBtn_->setObjectName("ghost");
        connect(themeBtn_, &QPushButton::clicked, this, [this] {
            dark_ = !dark_;
            QSettings().setValue("dark", dark_);
            refreshTheme();
        });
        l->addWidget(themeBtn_);
        return w;
    }

    QWidget* buildDashboard() {
        auto* page = new QWidget;
        page->setObjectName("page");
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(28, 24, 28, 24);
        v->setSpacing(14);
        auto* t = new QLabel("Мониторинг системы");
        t->setObjectName("title");
        v->addWidget(t);

        cpuName_ = SystemMonitor::cpuName();
        auto* grid = new QGridLayout;
        grid->setSpacing(14);
        cpuCard_ = new MetricCard("Процессор");
        gpuCard_ = new MetricCard("Видеокарта");
        ramCard_ = new MetricCard("Оперативная память");
        netCard_ = new MetricCard("Сеть", true);
        grid->addWidget(cpuCard_, 0, 0);
        grid->addWidget(gpuCard_, 0, 1);
        grid->addWidget(ramCard_, 1, 0);
        grid->addWidget(netCard_, 1, 1);
        v->addLayout(grid, 1);
        cpuCard_->detail->setText(cpuName_ + "  •  потоков: " + QString::number(QThread::idealThreadCount()));
        gpuCard_->detail->setText(SystemMonitor::gpuName());
        return page;
    }

    QWidget* buildOptimize() {
        auto* page = new QWidget;
        page->setObjectName("page");
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(28, 24, 28, 24);
        v->setSpacing(14);
        auto* t = new QLabel("Оптимизация");
        t->setObjectName("title");
        v->addWidget(t);

        // профиль
        auto* pc = new QFrame;
        pc->setObjectName("card");
        auto* pl = new QGridLayout(pc);
        pl->setContentsMargins(18, 14, 18, 14);
        profileBox_ = new QComboBox;
        for (const Profile& p : profiles_) profileBox_->addItem(p.name);
        auto* add = new QPushButton("＋ Добавить игру");
        add->setObjectName("ghost");
        statusLbl_ = new QLabel;
        statusLbl_->setObjectName("sub");
        fpsChk_ = new QCheckBox("Включать режим FPS");
        pingChk_ = new QCheckBox("Включать режим пинга");
        autoChk_ = new QCheckBox("Автоматически включать при запуске игры и откатывать при выходе");
        autoChk_->setChecked(QSettings().value("auto", true).toBool());
        auto* lbl = new QLabel("Игровой профиль");
        lbl->setObjectName("sub");
        pl->addWidget(lbl, 0, 0, 1, 2);
        pl->addWidget(profileBox_, 1, 0);
        pl->addWidget(add, 1, 1);
        pl->addWidget(statusLbl_, 2, 0, 1, 2);
        pl->addWidget(fpsChk_, 3, 0);
        pl->addWidget(pingChk_, 3, 1);
        pl->addWidget(autoChk_, 4, 0, 1, 2);
        autostartChk_ = new QCheckBox("Запускать вместе с Windows (сразу в трей)");
        autostartChk_->setChecked(autostartOn());
        pl->addWidget(autostartChk_, 5, 0, 1, 2);
        pl->setColumnStretch(0, 1);
        v->addWidget(pc);

        // большие кнопки
        auto* row = new QHBoxLayout;
        fpsBtn_ = new QPushButton;
        pingBtn_ = new QPushButton;
        for (auto* b : {fpsBtn_, pingBtn_}) {
            b->setObjectName("primary");
            b->setMinimumHeight(64);
            row->addWidget(b);
        }
        v->addLayout(row);
        revertBtn_ = new QPushButton("↩  Откатить все изменения");
        revertBtn_->setObjectName("ghost");
        v->addWidget(revertBtn_);

        // фоновые приложения
        auto* bc = new QFrame;
        bc->setObjectName("card");
        auto* bl = new QVBoxLayout(bc);
        bl->setContentsMargins(18, 14, 18, 14);
        auto* bt = new QLabel("Фоновые программы (по одному имени процесса в строке)");
        bt->setObjectName("sub");
        bgEdit_ = new QPlainTextEdit;
        bgEdit_->setMaximumHeight(96);
        bgEdit_->setPlainText(QSettings().value("bg",
            "OneDrive.exe\nDropbox.exe\nGoogleDriveFS.exe\nTeams.exe\nms-teams.exe\nqbittorrent.exe\nuTorrent.exe\nBitTorrent.exe").toString());
        closeChk_ = new QCheckBox("Закрывать вместо понижения приоритета (необратимо)");
        bl->addWidget(bt);
        bl->addWidget(bgEdit_);
        bl->addWidget(closeChk_);
        v->addWidget(bc);

        logBox_ = new QPlainTextEdit;
        logBox_->setReadOnly(true);
        v->addWidget(logBox_, 1);

        // сигналы
        connect(add, &QPushButton::clicked, this, &MainWindow::addGame);
        connect(profileBox_, &QComboBox::currentIndexChanged, this, [this] { syncChecks(); });
        connect(fpsChk_, &QCheckBox::toggled, this, [this](bool on) { setFlag("fps", on); });
        connect(pingChk_, &QCheckBox::toggled, this, [this](bool on) { setFlag("ping", on); });
        connect(autoChk_, &QCheckBox::toggled, this, [](bool on) { QSettings().setValue("auto", on); });
        connect(autostartChk_, &QCheckBox::toggled, this, [this](bool on) { setAutostart(on); });
        connect(bgEdit_, &QPlainTextEdit::textChanged, this, [this] { QSettings().setValue("bg", bgEdit_->toPlainText()); });
        connect(fpsBtn_, &QPushButton::clicked, this, [this] { toggleMode("fps"); });
        connect(pingBtn_, &QPushButton::clicked, this, [this] { toggleMode("ping"); });
        connect(revertBtn_, &QPushButton::clicked, this, [this] {
            WaitCursor w;
            opt_->revert();
            engaged_ = false;
            updateButtons();
        });
        syncChecks();
        return page;
    }

    QWidget* buildHardware() {
        auto* page = new QWidget;
        page->setObjectName("page");
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(28, 24, 28, 24);
        auto* top = new QHBoxLayout;
        auto* t = new QLabel("Характеристики железа");
        t->setObjectName("title");
        auto* r = new QPushButton("Обновить");
        r->setObjectName("ghost");
        top->addWidget(t);
        top->addStretch();
        top->addWidget(r);
        v->addLayout(top);
        hwView_ = new QTextBrowser;
        v->addWidget(hwView_, 1);
        connect(r, &QPushButton::clicked, this, [this] { hwView_->setHtml(hardwareHtml()); });
        return page;
    }

    // ----- логика -----
    void refreshTheme() {
        qApp->setStyleSheet(applyTheme(dark_));
        themeBtn_->setText(dark_ ? "☀  Светлая тема" : "🌙  Тёмная тема");
        hwView_->setHtml(hardwareHtml());
        for (auto* g : findChildren<GraphWidget*>()) g->update();
    }

    void log(const QString& m) {
        if (logBox_) logBox_->appendPlainText(QTime::currentTime().toString("HH:mm:ss") + "  " + m);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }

    QStringList bgList() const {
        QStringList l;
        for (const QString& s : bgEdit_->toPlainText().split('\n', Qt::SkipEmptyParts)) l << s.trimmed();
        return l;
    }

    void syncChecks() {
        QSignalBlocker a(fpsChk_), b(pingChk_);
        fpsChk_->setChecked(cur().fps);
        pingChk_->setChecked(cur().ping);
    }
    void setFlag(const char* key, bool on) {
        int i = profileBox_->currentIndex();
        if (i < 0) return;
        if (QString(key) == "fps") profiles_[i].fps = on; else profiles_[i].ping = on;
        QSettings().setValue("pf/" + profiles_[i].name + "/" + key, on);
    }

    void addGame() {
        bool ok = false;
        QString name = QInputDialog::getText(this, "Новая игра", "Название игры:", QLineEdit::Normal, "", &ok).trimmed();
        if (!ok || name.isEmpty()) return;
        QString exe = QInputDialog::getText(this, "Новая игра", "Имя процесса (например, game.exe):", QLineEdit::Normal, "", &ok).trimmed();
        if (!ok || exe.isEmpty()) return;
        if (!exe.endsWith(".exe", Qt::CaseInsensitive)) exe += ".exe";
        profiles_.append({name, {exe}, true, true, true});
        profileBox_->addItem(name);
        profileBox_->setCurrentIndex(profileBox_->count() - 1);
        saveCustom();
    }

    void toggleMode(const QString& mode) {
        WaitCursor w;
        if (opt_->isOn(mode)) {
            opt_->revert(mode);
        } else {
            if (mode == "fps") opt_->applyFps(bgList(), closeChk_->isChecked());
            else opt_->applyPing(bgList(), closeChk_->isChecked());
            opt_->boostGame(cur().exes);
        }
        updateButtons();
    }

    void updateButtons() {
        fpsBtn_->setText(opt_->isOn("fps") ? "Выключить режим FPS" : "⚡  Режим FPS");
        pingBtn_->setText(opt_->isOn("ping") ? "Выключить режим пинга" : "📶  Режим пинга");
        if (fpsAct_) {
            fpsAct_->setText(opt_->isOn("fps") ? "Выключить режим FPS" : "Включить режим FPS");
            pingAct_->setText(opt_->isOn("ping") ? "Выключить режим пинга" : "Включить режим пинга");
        }
    }

    // автозапуск режимов при появлении процесса игры
    void watch() {
        if (!opt_) return;
        QSet<QString> run = Optimizer::running();
        auto isRun = [&](const Profile& p) {
            for (const QString& e : p.exes) if (run.contains(e.toLower())) return true;
            return false;
        };
        statusLbl_->setText(isRun(cur()) ? "● Игра запущена" : "○ Игра не запущена");
        if (!autoChk_->isChecked()) return;

        int found = -1;
        if (isRun(cur())) found = profileBox_->currentIndex();
        else for (int i = 0; i < profiles_.size(); ++i) if (isRun(profiles_[i])) { found = i; break; }

        if (found >= 0 && !engaged_) {
            engaged_ = true;
            profileBox_->setCurrentIndex(found);
            const Profile p = profiles_[found];
            log("Обнаружена игра: " + p.name);
            WaitCursor w;
            if (p.fps && !opt_->isOn("fps")) opt_->applyFps(bgList(), closeChk_->isChecked());
            if (p.ping && !opt_->isOn("ping")) opt_->applyPing(bgList(), closeChk_->isChecked());
            opt_->boostGame(p.exes);
            updateButtons();
            if (tray_) tray_->showMessage("Violet Boost", "Игра: " + p.name + " — режимы включены", QSystemTrayIcon::Information, 3000);
        } else if (found < 0 && engaged_) {
            engaged_ = false;
            log("Игра закрыта — возвращаю настройки");
            WaitCursor w;
            opt_->revert();
            updateButtons();
            if (tray_) tray_->showMessage("Violet Boost", "Игра закрыта — настройки возвращены", QSystemTrayIcon::Information, 3000);
        }
    }

    void tick() {
        auto s = mon_.poll();
        const bool visibleNow = isVisible() && !isMinimized();
        monTimer_.setInterval(visibleNow ? 1000 : 3000);  // в фоне опрашиваем реже
        if (tray_)
            tray_->setToolTip(QString("Violet Boost\nCPU %1%  •  GPU %2%  •  RAM %3%")
                                  .arg(s.cpu, 0, 'f', 0).arg(s.gpu, 0, 'f', 0).arg(s.ram, 0, 'f', 0));
        if (!visibleNow) return;
        cpuCard_->value->setText(QString::number(s.cpu, 'f', 0) + " %");
        cpuCard_->graph->push(s.cpu);

        if (mon_.gpuAvailable()) {
            gpuCard_->value->setText(QString::number(s.gpu, 'f', 0) + " %");
            gpuCard_->detail->setText(SystemMonitor::gpuName() + (s.vramUsed ? "  •  VRAM: " + fmtBytes(double(s.vramUsed)) : QString()));
            gpuCard_->graph->push(s.gpu);
        } else {
            gpuCard_->value->setText("Н/Д");
        }

        ramCard_->value->setText(QString::number(s.ram, 'f', 0) + " %");
        ramCard_->detail->setText(fmtBytes(double(s.ramUsed)) + " из " + fmtBytes(double(s.ramTotal)));
        ramCard_->graph->push(s.ram);

        netCard_->value->setText("↓ " + fmtRate(s.down));
        netCard_->detail->setText("↑ " + fmtRate(s.up));
        netCard_->graph->push(s.down, s.up);
    }

    // ----- трей -----
    void buildTray() {
        tray_ = new QSystemTrayIcon(makeIcon(), this);
        auto* menu = new QMenu(this);
        auto* open = menu->addAction("Открыть Violet Boost");
        menu->addSeparator();
        fpsAct_ = menu->addAction("Включить режим FPS");
        pingAct_ = menu->addAction("Включить режим пинга");
        auto* rev = menu->addAction("Откатить все изменения");
        menu->addSeparator();
        auto* autoAct = menu->addAction("Автоопределение игр");
        autoAct->setCheckable(true);
        autoAct->setChecked(autoChk_->isChecked());
        auto* startAct = menu->addAction("Запускать вместе с Windows");
        startAct->setCheckable(true);
        startAct->setChecked(autostartChk_->isChecked());
        menu->addSeparator();
        auto* quit = menu->addAction("Выход");
        tray_->setContextMenu(menu);

        connect(open, &QAction::triggered, this, &MainWindow::showFromTray);
        connect(fpsAct_, &QAction::triggered, this, [this] { toggleMode("fps"); });
        connect(pingAct_, &QAction::triggered, this, [this] { toggleMode("ping"); });
        connect(rev, &QAction::triggered, this, [this] { revertBtn_->click(); });
        connect(autoAct, &QAction::toggled, autoChk_, &QCheckBox::setChecked);
        connect(autoChk_, &QCheckBox::toggled, autoAct, &QAction::setChecked);
        connect(startAct, &QAction::toggled, autostartChk_, &QCheckBox::setChecked);
        connect(autostartChk_, &QCheckBox::toggled, startAct, &QAction::setChecked);
        connect(quit, &QAction::triggered, this, [this] {
            quitting_ = true;
            WaitCursor w;
            opt_->revert();
            tray_->hide();
            qApp->quit();
        });
        connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
            if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) showFromTray();
        });
        tray_->setToolTip("Violet Boost");
        tray_->show();
    }

    void showFromTray() {
        show();
        setWindowState(windowState() & ~Qt::WindowMinimized);
        raise();
        activateWindow();
    }

    // Автозапуск через планировщик задач с повышенными правами: окно UAC при входе в Windows не появляется
    static bool autostartOn() { return Optimizer::sh("schtasks", {"/Query", "/TN", "VioletBoost"}) == 0; }
    static void setAutostart(bool on) {
        if (!on) {
            Optimizer::sh("schtasks", {"/Delete", "/TN", "VioletBoost", "/F"});
            return;
        }
        QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).replace("'", "''");
        QString cmd =
            "$a=New-ScheduledTaskAction -Execute '" + exe + "' -Argument '--tray';"
            "$t=New-ScheduledTaskTrigger -AtLogOn -User $env:USERNAME;"
            "$s=New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit ([TimeSpan]::Zero);"
            "$p=New-ScheduledTaskPrincipal -UserId $env:USERNAME -RunLevel Highest -LogonType Interactive;"
            "Register-ScheduledTask -TaskName VioletBoost -Action $a -Trigger $t -Settings $s -Principal $p -Force";
        Optimizer::sh("powershell", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-Command", cmd});
    }

    // ----- данные -----
    QSystemTrayIcon* tray_ = nullptr;
    QAction *fpsAct_ = nullptr, *pingAct_ = nullptr;
    QLocalServer* server_ = nullptr;
    QCheckBox* autostartChk_ = nullptr;
    bool quitting_ = false, hintShown_ = false;
    bool dark_ = false, engaged_ = false;
    std::unique_ptr<Optimizer> opt_;
    SystemMonitor mon_;
    QTimer monTimer_, watchTimer_;
    QList<Profile> profiles_;
    QString cpuName_;

    QStackedWidget* pages_ = nullptr;
    QPushButton *themeBtn_ = nullptr, *fpsBtn_ = nullptr, *pingBtn_ = nullptr, *revertBtn_ = nullptr;
    QComboBox* profileBox_ = nullptr;
    QCheckBox *fpsChk_ = nullptr, *pingChk_ = nullptr, *autoChk_ = nullptr, *closeChk_ = nullptr;
    QLabel* statusLbl_ = nullptr;
    QPlainTextEdit *bgEdit_ = nullptr, *logBox_ = nullptr;
    QTextBrowser* hwView_ = nullptr;
    MetricCard *cpuCard_ = nullptr, *gpuCard_ = nullptr, *ramCard_ = nullptr, *netCard_ = nullptr;
};
