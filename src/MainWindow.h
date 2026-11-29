#pragma once
#include "SystemMonitor.h"
#include <shellapi.h>
#include "Optimizer.h"
#include "Profiles.h"
#include "Theme.h"
#include "Crosshair.h"
#include "Widgets.h"
#include "Tweaks.h"
#include "TweaksPage.h"

#include <memory>

#include <QtWidgets>
#include <QLocalServer>
#include <QLocalSocket>

// ---------- График нагрузки ----------
class GraphWidget : public QWidget {
    Q_OBJECT
public:
    explicit GraphWidget(bool autoScale = false, double minMax = 1024, QWidget* p = nullptr)
        : QWidget(p), auto_(autoScale), minMax_(minMax) {
        setMinimumHeight(70);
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
        QRectF r = rect().adjusted(2, 6, -4, -2);
        p.setPen(QPen(QColor(pal().border), 1, Qt::DotLine));
        for (int i = 0; i <= 2; ++i) {
            qreal y = r.top() + r.height() * i / 2.0;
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
            QPainterPath path;
            qreal fx = 0, lx = 0, ly = 0;
            for (int i = 0; i < d.size(); ++i) {
                qreal x = r.right() - r.width() * (d.size() - 1 - i) / 59.0;
                qreal y = r.bottom() - r.height() * qBound(0.0, d[i] / mx, 1.0);
                if (i == 0) { path.moveTo(x, y); fx = x; } else path.lineTo(x, y);
                lx = x; ly = y;
            }
            if (fill) {
                QPainterPath area = path;
                area.lineTo(lx, r.bottom());
                area.lineTo(fx, r.bottom());
                area.closeSubpath();
                QLinearGradient g(0, r.top(), 0, r.bottom());
                QColor c1 = c, c2 = c;
                c1.setAlpha(90); c2.setAlpha(4);
                g.setColorAt(0, c1); g.setColorAt(1, c2);
                p.fillPath(area, g);
            }
            p.setPen(QPen(c, 1.6));
            p.setBrush(Qt::NoBrush);
            p.drawPath(path);
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawEllipse(QPointF(lx, ly), 3, 3);  // точка на конце линии
        };
        draw(d1_, QColor(pal().accent), fill_);
        draw(d2_, QColor(pal().accentHover).lighter(130), false);
    }

private:
    bool auto_;
    bool fill_ = true;
    double minMax_;
    QVector<double> d1_, d2_;
};

// ---------- Карточка метрики ----------
class MetricCard : public HudCard {
public:
    MetricCard(const QString& title, bool autoScale = false, double minScale = 1024, QWidget* p = nullptr) : HudCard(p) {
        auto* l = new QVBoxLayout(this);
        l->setContentsMargins(20, 16, 20, 14);
        value = new QLabel("—");
        value->setObjectName("big");
        detail = new QLabel(" ");
        detail->setObjectName("sub");
        detail->setWordWrap(true);
        graph = new GraphWidget(autoScale, minScale);
        l->addWidget(tagLabel(title));
        l->addWidget(value);
        l->addWidget(detail);
        l->addWidget(graph, 1);
    }
    QLabel *value, *detail;
    GraphWidget* graph;
};

// ---------- Карточка пинга: значение, статус, джиттер, потери, график ----------
class PingCard : public HudCard {
public:
    explicit PingCard(QWidget* p = nullptr) : HudCard(p) {
        auto* l = new QVBoxLayout(this);
        l->setContentsMargins(20, 16, 20, 14);
        l->setSpacing(4);
        auto* top = new QHBoxLayout;
        top->addWidget(tagLabel("Пинг"));
        top->addStretch();
        chip_ = new QLabel;
        top->addWidget(chip_);
        l->addLayout(top);
        value_ = new QLabel("—");
        value_->setObjectName("big");
        l->addWidget(value_);
        stats_ = new QLabel(" ");
        stats_->setObjectName("sub");
        l->addWidget(stats_);
        graph_ = new GraphWidget(true, 100);
        graph_->setFill(false);
        l->addWidget(graph_, 1);
        auto* srv = new QLabel("Сервер проверки: 1.1.1.1 (Cloudflare), ICMP");
        srv->setObjectName("sub");
        srv->setWordWrap(true);
        l->addWidget(srv);
        setChip(chip_, "Измерение…", QColor("#9CA3AF"));
    }
    void setValues(double ping, double jitter, double loss) {
        QString st;
        QColor c;
        const bool started = (ping >= 0) || loss > 0;
        if (!started) { st = "Измерение…"; c = QColor("#9CA3AF"); }
        else if (ping < 0) { st = loss >= 99 ? "Нет ответа" : "Потеря пакета"; c = QColor("#F87171"); }
        else if (loss >= 5) { st = "Нестабильно"; c = QColor("#FBBF24"); }
        else if (ping < 40) { st = "Отлично"; c = QColor("#34D399"); }
        else if (ping < 80) { st = "Хорошо"; c = QColor("#6EE7B7"); }
        else if (ping < 150) { st = "Средне"; c = QColor("#FBBF24"); }
        else { st = "Высокий"; c = QColor("#F87171"); }
        setChip(chip_, st, c);
        value_->setText(ping >= 0 ? QString::number(ping, 'f', 0) + " мс" : QString("—"));
        stats_->setText(QString("Джиттер %1 мс   •   Потери %2 %").arg(jitter, 0, 'f', 1).arg(loss, 0, 'f', 0));
        graph_->push(ping >= 0 ? ping : 0);
    }

private:
    QLabel *chip_, *value_, *stats_;
    GraphWidget* graph_;
};

// ---------- Главное окно ----------
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow() {
        setWindowTitle("2RX Optimizer");
        setWindowIcon(makeIcon());
        resize(1240, 800);
        QSettings st;
        dark_ = st.value("dark", false).toBool();
        intervalMs_ = qBound(500, st.value("interval", 1000).toInt(), 10000);
        loadProfiles();
        loadCrosshairs();
        if (!st.value("migratedTask", false).toBool()) {  // автозапуск старой версии (Violet Boost) заменён новым
            Optimizer::sh("schtasks", {"/Delete", "/TN", "VioletBoost", "/F"});
            st.setValue("migratedTask", true);
        }
        overlay_ = std::make_unique<CrosshairOverlay>();

        auto* central = new QWidget;
        auto* h = new QHBoxLayout(central);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(0);
        h->addWidget(buildSidebar());
        pages_ = new QStackedWidget;
        tweaks_ = std::make_unique<TweakEngine>();
        pages_->addWidget(buildDashboard());
        pages_->addWidget(wrapScroll(buildOptimize()));
        tweaksPage_ = new TweaksPage(tweaks_.get());
        pages_->addWidget(tweaksPage_);
        pages_->addWidget(buildHardware());
        pages_->addWidget(wrapScroll(buildCrosshair()));
        pages_->addWidget(wrapScroll(buildSettings()));
        h->addWidget(pages_, 1);
        setCentralWidget(central);

        opt_ = std::make_unique<Optimizer>([this](const QString& m) { log(m); });
        refreshTheme();
        buildTray();

        // Глобальная клавиша F8 — показать/скрыть прицел
        hotkey_.onHotkey = [this] { toggleOverlay(); };
        qApp->installNativeEventFilter(&hotkey_);
        if (!RegisterHotKey(nullptr, 1, MOD_NOREPEAT, VK_F8)) log("Клавиша F8 занята другой программой — прицел включается кнопкой");

        // Второй запуск просто показывает уже работающее окно
        QLocalServer::removeServer("RX2OptimizerSingleton");
        server_ = new QLocalServer(this);
        server_->listen("RX2OptimizerSingleton");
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
        monTimer_.start(intervalMs_);
        watchTimer_.start(2000);
        tick();
        watch();
    }

    ~MainWindow() override {
        UnregisterHotKey(nullptr, 1);
        qApp->removeNativeEventFilter(&hotkey_);
    }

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
                tray_->showMessage("2RX Optimizer", "Приложение продолжает работать в трее. Выход — через меню значка.",
                                   QSystemTrayIcon::Information, 4000);
            }
            return;
        }
        {
            WaitCursor w;
            opt_->revert();
        }
        e->accept();
        QTimer::singleShot(0, qApp, &QCoreApplication::quit);
    }

private:
    struct WaitCursor {
        WaitCursor() { QGuiApplication::setOverrideCursor(Qt::WaitCursor); }
        ~WaitCursor() { QGuiApplication::restoreOverrideCursor(); }
    };
    struct SliderRef { QSlider* s; int* v; QLabel* l; };

    static QScrollArea* wrapScroll(QWidget* inner) {
        auto* a = new QScrollArea;
        a->setWidgetResizable(true);
        a->setFrameShape(QFrame::NoFrame);
        a->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        a->setWidget(inner);
        return a;
    }

    // ----- профили игр -----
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

    // ----- прицелы: загрузка/сохранение -----
    void loadCrosshairs() {
        xhAll_ = builtinCrosshairs();
        builtinCount_ = int(xhAll_.size());
        QSettings st;
        for (const QString& js : st.value("xh/custom").toStringList()) {
            auto d = QJsonDocument::fromJson(js.toUtf8());
            if (d.isObject()) xhAll_.append(Crosshair::fromJson(d.object()));
        }
        auto d = QJsonDocument::fromJson(st.value("xh/current").toString().toUtf8());
        xh_ = d.isObject() ? Crosshair::fromJson(d.object()) : xhAll_.first();
    }
    void saveCustomXh() {
        QStringList l;
        for (int i = builtinCount_; i < xhAll_.size(); ++i)
            l << QString::fromUtf8(QJsonDocument(xhAll_[i].toJson()).toJson(QJsonDocument::Compact));
        QSettings().setValue("xh/custom", l);
    }

    // ----- построение интерфейса -----
    QWidget* buildSidebar() {
        auto* w = new QWidget;
        w->setObjectName("sidebar");
        w->setFixedWidth(230);
        auto* l = new QVBoxLayout(w);
        l->setContentsMargins(12, 24, 12, 16);
        l->setSpacing(4);
        auto* brandRow = new QHBoxLayout;
        brandRow->setSpacing(10);
        brandRow->addWidget(new LogoMark(42));
        auto* wm = new QVBoxLayout;
        wm->setSpacing(0);
        auto* word = new QLabel("2RX");
        word->setObjectName("brand");
        tracking(word, 2.5);
        wm->addWidget(word);
        wm->addWidget(tagLabel("optimizer"));
        brandRow->addLayout(wm);
        brandRow->addStretch();
        l->addLayout(brandRow);
        l->addSpacing(22);
        auto* grp = new QButtonGroup(this);
        const QStringList names = {"Панель", "Оптимизация", "Tweaks Center", "Железо", "Прицелы", "Настройки"};
        for (int i = 0; i < names.size(); ++i) {
            auto* b = new QPushButton(names[i].toUpper());
            b->setObjectName("nav");
            b->setCheckable(true);
            b->setChecked(i == 0);
            tracking(b, 1.4);
            grp->addButton(b, i);
            l->addWidget(b);
        }
        connect(grp, &QButtonGroup::idClicked, this, [this](int id) { pages_->setCurrentIndex(id); });
        l->addStretch();

        adminLbl_ = new QLabel;
        adminLbl_->setObjectName("tag");
        if (isElevated()) {
            adminLbl_->setText("● ПРАВА АДМИНИСТРАТОРА: ЕСТЬ");
            adminLbl_->setStyleSheet("color:#34D399;");
        } else {
            adminLbl_->setText("● ПРАВА АДМИНИСТРАТОРА: НЕТ");
            adminLbl_->setStyleSheet("color:#F59E0B;");
        }
        l->addWidget(adminLbl_);
        l->addSpacing(6);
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
        auto* page = new PageBg;
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(30, 26, 30, 26);
        v->setSpacing(16);
        auto* head = new QHBoxLayout;
        head->addWidget(titleLabel("Мониторинг системы"));
        head->addStretch();
        modeLbl_ = tagLabel("режимы: выключены");
        head->addWidget(modeLbl_);
        v->addLayout(head);

        cpuName_ = SystemMonitor::cpuName();
        auto* grid = new QGridLayout;
        grid->setSpacing(16);
        cpuCard_ = new MetricCard("Процессор");
        gpuCard_ = new MetricCard("Видеокарта");
        ramCard_ = new MetricCard("Оперативная память");
        netCard_ = new MetricCard("Сеть", true, 1024);
        pingCard_ = new PingCard;
        fpsCard_ = new MetricCard("FPS");
        grid->addWidget(cpuCard_, 0, 0);
        grid->addWidget(gpuCard_, 0, 1);
        grid->addWidget(ramCard_, 0, 2);
        grid->addWidget(netCard_, 1, 0);
        grid->addWidget(pingCard_, 1, 1);
        grid->addWidget(fpsCard_, 1, 2);
        for (int i = 0; i < 3; ++i) grid->setColumnStretch(i, 1);
        grid->setRowStretch(0, 1);
        grid->setRowStretch(1, 1);
        v->addLayout(grid, 1);
        cpuCard_->detail->setText(cpuName_ + "  •  потоков: " + QString::number(QThread::idealThreadCount()));
        gpuCard_->detail->setText(SystemMonitor::gpuName());
        fpsCard_->value->setText("Н/Д");
        fpsCard_->detail->setText("Windows отдаёт FPS только через события ETW. Замер появится на следующем этапе, "
                                  "до тех пор значения не подставляются.");
        fpsCard_->graph->hide();
        return page;
    }

    QWidget* buildOptimize() {
        auto* page = new PageBg;
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(30, 26, 30, 26);
        v->setSpacing(14);
        v->addWidget(titleLabel("Оптимизация"));

        // предупреждение, если запущено без прав администратора
        if (!isElevated()) {
            auto* bn = new HudCard;
            auto* bl = new QHBoxLayout(bn);
            bl->setContentsMargins(20, 14, 20, 14);
            auto* msg = new QLabel("Нет прав администратора — службы, реестр и сеть изменить не получится.");
            msg->setWordWrap(true);
            auto* btn = new QPushButton("Перезапустить от администратора");
            btn->setObjectName("ghost");
            bl->addWidget(msg, 1);
            bl->addWidget(btn);
            connect(btn, &QPushButton::clicked, this, [this] { restartAsAdmin(); });
            v->addWidget(bn);
        }

        // профиль игры
        auto* pc = new HudCard;
        auto* pl = new QGridLayout(pc);
        pl->setContentsMargins(20, 16, 20, 16);
        pl->setVerticalSpacing(10);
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
        autostartChk_ = new QCheckBox("Запускать вместе с Windows (сразу в трей)");
        autostartChk_->setChecked(autostartOn());
        pl->addWidget(tagLabel("Игровой профиль"), 0, 0, 1, 2);
        pl->addWidget(profileBox_, 1, 0);
        pl->addWidget(add, 1, 1);
        pl->addWidget(statusLbl_, 2, 0, 1, 2);
        pl->addWidget(fpsChk_, 3, 0);
        pl->addWidget(pingChk_, 3, 1);
        pl->addWidget(autoChk_, 4, 0, 1, 2);
        pl->setColumnStretch(0, 1);
        v->addWidget(pc);

        // большие кнопки
        auto* row = new QHBoxLayout;
        row->setSpacing(14);
        fpsBtn_ = new QPushButton;
        pingBtn_ = new QPushButton;
        for (auto* b : {fpsBtn_, pingBtn_}) {
            b->setObjectName("primary");
            b->setMinimumHeight(68);
            tracking(b, 1.2);
            row->addWidget(b);
        }
        v->addLayout(row);
        revertBtn_ = new QPushButton("↩  ОТКАТИТЬ ВСЕ ИЗМЕНЕНИЯ");
        revertBtn_->setObjectName("ghost");
        v->addWidget(revertBtn_);

        // дополнительные опции
        auto* bc = new HudCard;
        auto* bl = new QVBoxLayout(bc);
        bl->setContentsMargins(20, 16, 20, 16);
        bl->setSpacing(8);
        bgEdit_ = new QPlainTextEdit;
        bgEdit_->setMaximumHeight(110);
        bgEdit_->setPlainText(QSettings().value("bg2",
            "OneDrive.exe\nDropbox.exe\nGoogleDriveFS.exe\nTeams.exe\nms-teams.exe\nqbittorrent.exe\nuTorrent.exe\n"
            "BitTorrent.exe\nYourPhone.exe\nPhoneExperienceHost.exe\nWidgets.exe\nGameBarPresenceWriter.exe").toString());
        closeChk_ = new QCheckBox("Закрывать вместо понижения приоритета (необратимо)");
        deepChk_ = new QCheckBox("Глубокая настройка сетевой карты: без энергосбережения и модерации прерываний (сеть пропадёт на несколько секунд)");
        deepChk_->setChecked(QSettings().value("deep", false).toBool());
        deepChk_->setStyleSheet("");
        bl->addWidget(tagLabel("Фоновые программы (по одному имени процесса в строке)"));
        bl->addWidget(bgEdit_);
        bl->addWidget(closeChk_);
        bl->addWidget(deepChk_);
        v->addWidget(bc);

        logBox_ = new QPlainTextEdit;
        logBox_->setReadOnly(true);
        logBox_->setMinimumHeight(150);
        v->addWidget(logBox_, 1);

        connect(add, &QPushButton::clicked, this, &MainWindow::addGame);
        connect(profileBox_, &QComboBox::currentIndexChanged, this, [this] { syncChecks(); });
        connect(fpsChk_, &QCheckBox::toggled, this, [this](bool on) { setFlag("fps", on); });
        connect(pingChk_, &QCheckBox::toggled, this, [this](bool on) { setFlag("ping", on); });
        connect(autoChk_, &QCheckBox::toggled, this, [](bool on) { QSettings().setValue("auto", on); });
        connect(autostartChk_, &QCheckBox::toggled, this, [](bool on) { setAutostart(on); });
        connect(deepChk_, &QCheckBox::toggled, this, [](bool on) { QSettings().setValue("deep", on); });
        connect(bgEdit_, &QPlainTextEdit::textChanged, this, [this] { QSettings().setValue("bg2", bgEdit_->toPlainText()); });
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
        auto* page = new PageBg;
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(30, 26, 30, 26);
        auto* top = new QHBoxLayout;
        auto* r = new QPushButton("ОБНОВИТЬ");
        r->setObjectName("ghost");
        top->addWidget(titleLabel("Характеристики железа"));
        top->addStretch();
        top->addWidget(r);
        v->addLayout(top);
        hwView_ = new QTextBrowser;
        v->addWidget(hwView_, 1);
        connect(r, &QPushButton::clicked, this, [this] { hwView_->setHtml(hardwareHtml()); });
        return page;
    }

    QWidget* buildCrosshair() {
        auto* page = new PageBg;
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(30, 26, 30, 26);
        v->setSpacing(14);
        v->addWidget(titleLabel("Прицелы"));
        auto* hint = new QLabel("Прицел рисуется поверх всех окон и не мешает кликам. Включение — клавиша F8 из любого места. "
                                "В играх он виден только в режиме «Окно» или «Окно без рамки» (в полноэкранном эксклюзивном — нет).");
        hint->setObjectName("sub");
        hint->setWordWrap(true);
        v->addWidget(hint);

        auto* row = new QHBoxLayout;
        row->setSpacing(16);

        // список пресетов
        auto* left = new HudCard;
        left->setFixedWidth(250);
        auto* ll = new QVBoxLayout(left);
        ll->setContentsMargins(16, 16, 16, 16);
        xhList_ = new QListWidget;
        ll->addWidget(tagLabel("Пресеты"));
        ll->addWidget(xhList_, 1);
        row->addWidget(left);

        // предпросмотр + настройки
        auto* right = new HudCard;
        auto* rl = new QHBoxLayout(right);
        rl->setContentsMargins(20, 18, 20, 18);
        rl->setSpacing(20);
        preview_ = new CrosshairPreview;
        preview_->setFixedSize(250, 250);
        rl->addWidget(preview_, 0, Qt::AlignTop);

        auto* g = new QGridLayout;
        g->setVerticalSpacing(10);
        g->setColumnStretch(1, 1);
        int r = 0;
        styleBox_ = new QComboBox;
        styleBox_->addItems({"Крест", "Точка", "Круг", "Т-образный"});
        auto* sl0 = new QLabel("Стиль");
        sl0->setObjectName("sub");
        g->addWidget(sl0, r, 0);
        g->addWidget(styleBox_, r, 1, 1, 2);
        ++r;
        auto addSlider = [&](const QString& name, int lo, int hi, int* val) {
            auto* lb = new QLabel(name);
            lb->setObjectName("sub");
            auto* sl = new QSlider(Qt::Horizontal);
            sl->setRange(lo, hi);
            auto* vl = new QLabel;
            vl->setMinimumWidth(36);
            vl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            g->addWidget(lb, r, 0);
            g->addWidget(sl, r, 1);
            g->addWidget(vl, r, 2);
            sliders_.append({sl, val, vl});
            connect(sl, &QSlider::valueChanged, this, [this, val, vl](int x) {
                *val = x;
                vl->setText(QString::number(x));
                xhChanged();
            });
            ++r;
        };
        addSlider("Размер", 0, 40, &xh_.size);
        addSlider("Толщина", 1, 10, &xh_.thick);
        addSlider("Зазор", 0, 30, &xh_.gap);
        addSlider("Прозрачность", 10, 100, &xh_.opacity);
        addSlider("Смещение X", -100, 100, &xh_.ox);
        addSlider("Смещение Y", -100, 100, &xh_.oy);

        colorBtn_ = new QPushButton("ЦВЕТ");
        colorBtn_->setObjectName("ghost");
        outlineChk_ = new QCheckBox("Чёрная обводка");
        dotChk_ = new QCheckBox("Центральная точка");
        screenBox_ = new QComboBox;
        for (QScreen* sc : QGuiApplication::screens())
            screenBox_->addItem(QString("%1  (%2×%3)").arg(sc->name()).arg(sc->size().width()).arg(sc->size().height()));
        auto* sl1 = new QLabel("Монитор");
        sl1->setObjectName("sub");
        g->addWidget(colorBtn_, r, 0);
        g->addWidget(outlineChk_, r, 1);
        g->addWidget(dotChk_, r, 2);
        ++r;
        g->addWidget(sl1, r, 0);
        g->addWidget(screenBox_, r, 1, 1, 2);
        rl->addLayout(g, 1);
        row->addWidget(right, 1);
        v->addLayout(row);

        auto* btns = new QHBoxLayout;
        xhToggleBtn_ = new QPushButton;
        xhToggleBtn_->setObjectName("primary");
        xhToggleBtn_->setMinimumHeight(56);
        tracking(xhToggleBtn_, 1.2);
        auto* saveBtn = new QPushButton("СОХРАНИТЬ КАК ПРЕСЕТ");
        saveBtn->setObjectName("ghost");
        delXhBtn_ = new QPushButton("УДАЛИТЬ ПРЕСЕТ");
        delXhBtn_->setObjectName("ghost");
        btns->addWidget(xhToggleBtn_, 2);
        btns->addWidget(saveBtn, 1);
        btns->addWidget(delXhBtn_, 1);
        v->addLayout(btns);
        v->addStretch();

        fillXhList();
        connect(xhList_, &QListWidget::currentRowChanged, this, [this](int row) {
            if (row < 0 || row >= xhAll_.size()) return;
            xh_ = xhAll_[row];
            delXhBtn_->setEnabled(row >= builtinCount_);
            syncXh();
        });
        connect(styleBox_, &QComboBox::currentIndexChanged, this, [this](int i) { xh_.style = i; xhChanged(); });
        connect(outlineChk_, &QCheckBox::toggled, this, [this](bool on) { xh_.outline = on; xhChanged(); });
        connect(dotChk_, &QCheckBox::toggled, this, [this](bool on) { xh_.dot = on; xhChanged(); });
        connect(screenBox_, &QComboBox::currentIndexChanged, this, [this] { xhChanged(); });
        connect(colorBtn_, &QPushButton::clicked, this, [this] {
            QColor c = QColorDialog::getColor(xh_.color, this, "Цвет прицела");
            if (c.isValid()) { xh_.color = c; syncXh(); }
        });
        connect(xhToggleBtn_, &QPushButton::clicked, this, [this] { toggleOverlay(); });
        connect(saveBtn, &QPushButton::clicked, this, [this] {
            bool ok = false;
            QString name = QInputDialog::getText(this, "Новый пресет", "Название прицела:", QLineEdit::Normal, xh_.name, &ok).trimmed();
            if (!ok || name.isEmpty()) return;
            xh_.name = name;
            int idx = -1;
            for (int i = builtinCount_; i < xhAll_.size(); ++i) if (xhAll_[i].name == name) idx = i;
            if (idx >= 0) xhAll_[idx] = xh_; else { xhAll_.append(xh_); idx = int(xhAll_.size()) - 1; }
            saveCustomXh();
            fillXhList();
            xhList_->setCurrentRow(idx);
        });
        connect(delXhBtn_, &QPushButton::clicked, this, [this] {
            int row = xhList_->currentRow();
            if (row < builtinCount_ || row >= xhAll_.size()) return;
            xhAll_.removeAt(row);
            saveCustomXh();
            fillXhList();
            xhList_->setCurrentRow(0);
        });
        delXhBtn_->setEnabled(false);
        syncXh();
        updateOverlayUi();
        return page;
    }

    // ----- прицелы: логика -----
    void fillXhList() {
        QSignalBlocker b(xhList_);
        xhList_->clear();
        for (int i = 0; i < xhAll_.size(); ++i)
            xhList_->addItem((i >= builtinCount_ ? "★  " : "") + xhAll_[i].name);
    }
    void syncXh() {
        {
            QSignalBlocker b1(styleBox_), b2(outlineChk_), b3(dotChk_);
            styleBox_->setCurrentIndex(xh_.style);
            outlineChk_->setChecked(xh_.outline);
            dotChk_->setChecked(xh_.dot);
        }
        for (const SliderRef& s : sliders_) {
            QSignalBlocker b(s.s);
            s.s->setValue(*s.v);
            s.l->setText(QString::number(*s.v));
        }
        colorBtn_->setStyleSheet(QString("QPushButton#ghost { background:%1; color:%2; border:1px solid %3; }")
                                     .arg(xh_.color.name(), QString(xh_.color.lightness() > 140 ? "#111111" : "#FFFFFF"), pal().border));
        xhChanged();
    }
    QScreen* currentScreen() const {
        const auto list = QGuiApplication::screens();
        int i = screenBox_ ? screenBox_->currentIndex() : 0;
        return (i >= 0 && i < list.size()) ? list[i] : QGuiApplication::primaryScreen();
    }
    void xhChanged() {
        if (preview_) preview_->set(xh_);
        overlay_->setCrosshair(xh_, currentScreen());
        QSettings().setValue("xh/current", QString::fromUtf8(QJsonDocument(xh_.toJson()).toJson(QJsonDocument::Compact)));
    }
    void toggleOverlay() {
        overlayOn_ = !overlayOn_;
        overlay_->setActive(overlayOn_);
        updateOverlayUi();
    }
    void updateOverlayUi() {
        const QString t = overlayOn_ ? "Скрыть прицел (F8)" : "Показать прицел (F8)";
        if (xhToggleBtn_) xhToggleBtn_->setText(t.toUpper());
        if (xhAct_) xhAct_->setText(t);
    }

    // ----- общая логика -----
    void refreshTheme() {
        qApp->setStyleSheet(applyTheme(dark_));
        themeBtn_->setText(dark_ ? "☀  СВЕТЛАЯ ТЕМА" : "☾  ТЁМНАЯ ТЕМА");
        if (themeBox_) { QSignalBlocker b(themeBox_); themeBox_->setCurrentIndex(dark_ ? 0 : 1); }
        hwView_->setHtml(hardwareHtml());
        if (colorBtn_) syncXh();
        for (auto* g : findChildren<GraphWidget*>()) g->update();
        for (auto* c : findChildren<HudCard*>()) c->update();
    }

    void log(const QString& m) {
        if (logBox_) logBox_->appendPlainText(QTime::currentTime().toString("HH:mm:ss") + "  " + m);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }

    Optimizer::Options options() const {
        Optimizer::Options o;
        for (const QString& s : bgEdit_->toPlainText().split('\n', Qt::SkipEmptyParts)) o.bg << s.trimmed();
        o.closeBg = closeChk_->isChecked();
        o.deepNic = deepChk_->isChecked();
        return o;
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
            if (mode == "fps") opt_->applyFps(options());
            else opt_->applyPing(options());
            opt_->boostGame(cur().exes);
        }
        updateButtons();
    }

    void updateButtons() {
        const bool f = opt_->isOn("fps"), p = opt_->isOn("ping");
        fpsBtn_->setText(f ? "ВЫКЛЮЧИТЬ РЕЖИМ FPS" : "⚡  РЕЖИМ FPS");
        pingBtn_->setText(p ? "ВЫКЛЮЧИТЬ РЕЖИМ ПИНГА" : "📶  РЕЖИМ ПИНГА");
        if (fpsAct_) {
            fpsAct_->setText(f ? "Выключить режим FPS" : "Включить режим FPS");
            pingAct_->setText(p ? "Выключить режим пинга" : "Включить режим пинга");
        }
        if (modeLbl_) modeLbl_->setText(QString("FPS: %1   •   ПИНГ: %2").arg(QString(f ? "ВКЛ" : "ВЫКЛ"), QString(p ? "ВКЛ" : "ВЫКЛ")));
    }

    // Перезапуск с запросом UAC (нужен, если приложение запущено без прав администратора)
    void restartAsAdmin() {
        opt_->revert();
        server_->close();  // чтобы новый экземпляр не принял нас за «уже запущенный»
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"runas", path, L"", nullptr, SW_SHOWNORMAL)) > 32) {
            quitting_ = true;
            qApp->quit();
        } else {
            server_->listen("RX2OptimizerSingleton");  // пользователь отказал в UAC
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
            if (p.fps && !opt_->isOn("fps")) opt_->applyFps(options());
            if (p.ping && !opt_->isOn("ping")) opt_->applyPing(options());
            opt_->boostGame(p.exes);
            updateButtons();
            notify("Игра: " + p.name + " — режимы включены");
        } else if (found < 0 && engaged_) {
            engaged_ = false;
            log("Игра закрыта — возвращаю настройки");
            WaitCursor w;
            opt_->revert();
            updateButtons();
            notify("Игра закрыта — настройки возвращены");
        }
    }

    void tick() {
        auto s = mon_.poll();
        const bool visibleNow = isVisible() && !isMinimized();
        monTimer_.setInterval(visibleNow ? intervalMs_ : 4000);  // в фоне опрашиваем реже
        if (tray_)
            tray_->setToolTip(QString("2RX Optimizer\nCPU %1%  •  GPU %2%  •  RAM %3%  •  пинг %4")
                                  .arg(s.cpu, 0, 'f', 0).arg(s.gpu, 0, 'f', 0).arg(s.ram, 0, 'f', 0)
                                  .arg(s.ping >= 0 ? QString::number(s.ping, 'f', 0) + " мс" : QString("—")));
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

        pingCard_->setValues(s.ping, s.jitter, s.loss);
    }

    // ----- трей -----
    void buildTray() {
        tray_ = new QSystemTrayIcon(makeIcon(), this);
        auto* menu = new QMenu(this);
        auto* open = menu->addAction("Открыть 2RX Optimizer");
        menu->addSeparator();
        fpsAct_ = menu->addAction("Включить режим FPS");
        pingAct_ = menu->addAction("Включить режим пинга");
        auto* rev = menu->addAction("Откатить все изменения");
        menu->addSeparator();
        xhAct_ = menu->addAction("Показать прицел (F8)");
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
        connect(xhAct_, &QAction::triggered, this, [this] { toggleOverlay(); });
        connect(autoAct, &QAction::toggled, autoChk_, &QCheckBox::setChecked);
        connect(autoChk_, &QCheckBox::toggled, autoAct, &QAction::setChecked);
        connect(startAct, &QAction::toggled, autostartChk_, &QCheckBox::setChecked);
        connect(autostartChk_, &QCheckBox::toggled, startAct, &QAction::setChecked);
        connect(quit, &QAction::triggered, this, [this] {
            quitting_ = true;
            WaitCursor w;
            opt_->revert();
            overlay_->setActive(false);
            tray_->hide();
            qApp->quit();
        });
        connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
            if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) showFromTray();
        });
        tray_->setToolTip("2RX Optimizer");
        tray_->show();
        updateOverlayUi();
    }

    void showFromTray() {
        show();
        setWindowState(windowState() & ~Qt::WindowMinimized);
        raise();
        activateWindow();
    }

    // Автозапуск через планировщик задач с повышенными правами: окно UAC при входе в Windows не появляется
    static bool autostartOn() { return Optimizer::sh("schtasks", {"/Query", "/TN", "2RXOptimizer"}) == 0; }
    static void setAutostart(bool on) {
        if (!on) {
            Optimizer::sh("schtasks", {"/Delete", "/TN", "2RXOptimizer", "/F"});
            return;
        }
        QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).replace("'", "''");
        QString cmd =
            "$a=New-ScheduledTaskAction -Execute '" + exe + "' -Argument '--tray';"
            "$t=New-ScheduledTaskTrigger -AtLogOn -User $env:USERNAME;"
            "$s=New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit ([TimeSpan]::Zero);"
            "$p=New-ScheduledTaskPrincipal -UserId $env:USERNAME -RunLevel Highest -LogonType Interactive;"
            "Register-ScheduledTask -TaskName 2RXOptimizer -Action $a -Trigger $t -Settings $s -Principal $p -Force";
        Optimizer::sh("powershell", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-Command", cmd});
    }

    // ----- настройки -----
    QWidget* buildSettings() {
        auto* page = new PageBg;
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(30, 26, 30, 26);
        v->setSpacing(14);
        v->addWidget(titleLabel("Настройки"));

        auto* c = new HudCard;
        auto* l = new QVBoxLayout(c);
        l->setContentsMargins(20, 16, 20, 16);
        l->setSpacing(10);

        l->addWidget(tagLabel("Оформление"));
        themeBox_ = new QComboBox;
        themeBox_->addItems({"Тёмная тема", "Светлая тема"});
        themeBox_->setCurrentIndex(dark_ ? 0 : 1);
        l->addWidget(themeBox_);

        l->addSpacing(8);
        l->addWidget(tagLabel("Запуск и трей"));
        autostartChk_->setText("Запускать вместе с Windows (сразу в трей)");
        l->addWidget(autostartChk_);
        auto* startMin = new QCheckBox("Запускать свёрнутым в трей");
        startMin->setChecked(QSettings().value("startMin", false).toBool());
        l->addWidget(startMin);
        auto* notifyChk = new QCheckBox("Показывать уведомления в трее");
        notifyChk->setChecked(QSettings().value("notify", true).toBool());
        l->addWidget(notifyChk);

        l->addSpacing(8);
        l->addWidget(tagLabel("Мониторинг"));
        auto* intervalBox = new QComboBox;
        intervalBox->addItem("Обновление каждую секунду (плавно)", 1000);
        intervalBox->addItem("Обновление раз в 2 секунды", 2000);
        intervalBox->addItem("Обновление раз в 5 секунд (экономно)", 5000);
        const int ci = intervalBox->findData(intervalMs_);
        intervalBox->setCurrentIndex(ci >= 0 ? ci : 0);
        l->addWidget(intervalBox);
        auto* note = new QLabel("Когда окно скрыто в трее, мониторинг сам переходит на редкий опрос.");
        note->setObjectName("sub");
        note->setWordWrap(true);
        l->addWidget(note);
        v->addWidget(c);

        auto* about = new HudCard;
        auto* al = new QVBoxLayout(about);
        al->setContentsMargins(20, 16, 20, 16);
        al->setSpacing(6);
        al->addWidget(tagLabel("О программе"));
        auto* name = new QLabel(QString("%1  %2").arg(QString(kAppName), QString(kAppVersion)));
        name->setObjectName("title");
        al->addWidget(name);
        auto* info = new QLabel(QString("Qt %1   •   %2\nПрава администратора: %3\nЖурнал изменений и откатов: %4")
                                    .arg(QString(qVersion()), QSysInfo::prettyProductName(),
                                         QString(isElevated() ? "есть" : "нет"), QDir::toNativeSeparators(Optimizer::stateDir())));
        info->setObjectName("sub");
        info->setWordWrap(true);
        info->setTextInteractionFlags(Qt::TextSelectableByMouse);
        al->addWidget(info);
        v->addWidget(about);
        v->addStretch();

        connect(themeBox_, &QComboBox::currentIndexChanged, this, [this](int i) {
            dark_ = (i == 0);
            QSettings().setValue("dark", dark_);
            refreshTheme();
        });
        connect(startMin, &QCheckBox::toggled, this, [](bool on) { QSettings().setValue("startMin", on); });
        connect(notifyChk, &QCheckBox::toggled, this, [](bool on) { QSettings().setValue("notify", on); });
        connect(intervalBox, &QComboBox::currentIndexChanged, this, [this, intervalBox](int) {
            intervalMs_ = intervalBox->currentData().toInt();
            QSettings().setValue("interval", intervalMs_);
            monTimer_.setInterval(intervalMs_);
        });
        return page;
    }

    void notify(const QString& msg) {
        if (tray_ && QSettings().value("notify", true).toBool())
            tray_->showMessage(kAppName, msg, QSystemTrayIcon::Information, 3000);
    }

    // ----- данные -----
    bool dark_ = false, engaged_ = false, quitting_ = false, hintShown_ = false, overlayOn_ = false;
    std::unique_ptr<Optimizer> opt_;
    std::unique_ptr<CrosshairOverlay> overlay_;
    HotkeyFilter hotkey_;
    SystemMonitor mon_;
    QTimer monTimer_, watchTimer_;
    QList<Profile> profiles_;
    QString cpuName_;

    QList<Crosshair> xhAll_;
    Crosshair xh_;
    int builtinCount_ = 0;
    QList<SliderRef> sliders_;

    QSystemTrayIcon* tray_ = nullptr;
    QAction *fpsAct_ = nullptr, *pingAct_ = nullptr, *xhAct_ = nullptr;
    QLocalServer* server_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QPushButton *themeBtn_ = nullptr, *fpsBtn_ = nullptr, *pingBtn_ = nullptr, *revertBtn_ = nullptr;
    QPushButton *colorBtn_ = nullptr, *xhToggleBtn_ = nullptr, *delXhBtn_ = nullptr;
    QComboBox *profileBox_ = nullptr, *styleBox_ = nullptr, *screenBox_ = nullptr;
    QCheckBox *fpsChk_ = nullptr, *pingChk_ = nullptr, *autoChk_ = nullptr, *autostartChk_ = nullptr;
    QCheckBox *closeChk_ = nullptr, *deepChk_ = nullptr, *outlineChk_ = nullptr, *dotChk_ = nullptr;
    QLabel *statusLbl_ = nullptr, *adminLbl_ = nullptr, *modeLbl_ = nullptr;
    QPlainTextEdit *bgEdit_ = nullptr, *logBox_ = nullptr;
    QTextBrowser* hwView_ = nullptr;
    QListWidget* xhList_ = nullptr;
    CrosshairPreview* preview_ = nullptr;
    MetricCard *cpuCard_ = nullptr, *gpuCard_ = nullptr, *ramCard_ = nullptr, *netCard_ = nullptr, *fpsCard_ = nullptr;
    PingCard* pingCard_ = nullptr;
    QComboBox* themeBox_ = nullptr;
    int intervalMs_ = 1000;
    std::unique_ptr<TweakEngine> tweaks_;
    TweaksPage* tweaksPage_ = nullptr;
};
