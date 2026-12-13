#pragma once
#include "SystemMonitor.h"
#include <shellapi.h>
#include "Optimizer.h"
#include "Profiles.h"
#include "Theme.h"
#include "Widgets.h"
#include "Crosshair.h"
#include "CrosshairPage.h"
#include "Tweaks.h"
#include "TweaksPage.h"

#include <algorithm>
#include <memory>

#include <QtWidgets>
#include <QLocalServer>
#include <QLocalSocket>

// ---------- Карточка метрики: значение + график или шкала ----------
class MetricCard : public HudCard {
public:
    enum Mode { Spark, Meter };
    explicit MetricCard(const QString& title, Mode mode = Spark, bool autoScale = false, double minScale = 1024, QWidget* p = nullptr)
        : HudCard(p) {
        auto* l = new QVBoxLayout(this);
        l->setContentsMargins(20, 16, 20, 16);
        l->setSpacing(2);
        l->addWidget(tagLabel(title));
        value = new QLabel("—");
        value->setObjectName("big");
        detail = new QLabel(" ");
        detail->setObjectName("sub");
        detail->setWordWrap(true);
        l->addWidget(value);
        l->addWidget(detail);
        l->addStretch(1);
        if (mode == Meter) {
            meter = new MeterBar;
            l->addWidget(meter);
        } else {
            graph = new GraphWidget(autoScale, minScale);
            l->addWidget(graph, 2);
        }
    }
    QLabel *value, *detail;
    GraphWidget* graph = nullptr;
    MeterBar* meter = nullptr;
};

// ---------- Карточка пинга: значение, статус, джиттер, потери, столбики ----------
class PingCard : public HudCard {
public:
    explicit PingCard(QWidget* p = nullptr) : HudCard(p) {
        auto* l = new QVBoxLayout(this);
        l->setContentsMargins(20, 16, 20, 14);
        l->setSpacing(2);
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
        stats_->setWordWrap(true);
        l->addWidget(stats_);
        bars_ = new BarsWidget;
        l->addWidget(bars_, 1);
        auto* srv = new QLabel("Проверка: ICMP до 1.1.1.1 (Cloudflare)");
        srv->setObjectName("sub");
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
        if (ping >= 0) {
            recent_.append(ping);
            while (recent_.size() > 30) recent_.removeFirst();
        }
        QString line = QString("Джиттер %1 мс   •   Потери %2 %").arg(jitter, 0, 'f', 1).arg(loss, 0, 'f', 0);
        if (!recent_.isEmpty()) {
            double mn = recent_[0], mx = recent_[0], sum = 0;
            for (double x : recent_) { mn = std::min(mn, x); mx = std::max(mx, x); sum += x; }
            line += QString("\nМин %1  •  Сред %2  •  Макс %3 мс").arg(mn, 0, 'f', 0).arg(sum / recent_.size(), 0, 'f', 0).arg(mx, 0, 'f', 0);
        }
        stats_->setText(line);
        if (started) bars_->push(ping);
    }

private:
    QLabel *chip_, *value_, *stats_;
    BarsWidget* bars_;
    QVector<double> recent_;
};

// ---------- Главное окно ----------
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow() {
        setWindowTitle(kAppName);
        setWindowIcon(makeIcon());
        setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinMaxButtonsHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setMinimumSize(1000, 660);
        resize(1280, 820);
        qApp->setStyleSheet(applyTheme());

        QSettings st;
        intervalMs_ = qBound(500, st.value("interval", 1000).toInt(), 10000);
        loadProfiles();
        if (!st.value("migratedTask", false).toBool()) {  // автозапуск старой версии (Violet Boost) заменён новым
            Optimizer::sh("schtasks", {"/Delete", "/TN", "VioletBoost", "/F"});
            st.setValue("migratedTask", true);
        }
        overlay_ = std::make_unique<CrosshairOverlay>();

        shell_ = new ShellWidget;
        setCentralWidget(shell_);
        auto* h = new QHBoxLayout(shell_);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(0);
        h->addWidget(buildSidebar());
        auto* col = new QVBoxLayout;
        col->setContentsMargins(0, 0, 0, 0);
        col->setSpacing(0);
        col->addWidget(buildHeader());
        pages_ = new QStackedWidget;
        col->addWidget(pages_, 1);
        h->addLayout(col, 1);

        tweaks_ = std::make_unique<TweakEngine>();
        pages_->addWidget(buildDashboard());                 // 0
        pages_->addWidget(wrapScroll(buildOptimize()));      // 1
        tweaksPage_ = new TweaksPage(tweaks_.get());
        pages_->addWidget(tweaksPage_);                      // 2
        pages_->addWidget(wrapScroll(buildSystem()));        // 3
        xhPage_ = new CrosshairPage(overlay_.get());
        xhPage_->onOverlayChanged = [this](bool) { updateOverlayUi(); };
        pages_->addWidget(wrapScroll(xhPage_));              // 4
        pages_->addWidget(wrapScroll(buildSettings()));      // 5

        opt_ = std::make_unique<Optimizer>([this](const QString& m) { log(m); });
        tweaks_->setModeProbe([this](const QString& p, const QString& n) { return opt_ && opt_->touchesReg(p, n); },
                              [this] { return opt_ && opt_->touchesPower(); });
        buildTray();

        // Глобальная клавиша F8 — показать/скрыть прицел
        hotkey_.onHotkey = [this] { xhPage_->toggleOverlay(); };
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
                tray_->showMessage(kAppName, "Приложение продолжает работать в трее. Выход — через меню значка.",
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

    void changeEvent(QEvent* e) override {
        QMainWindow::changeEvent(e);
        if (e->type() == QEvent::WindowStateChange && shell_) {
            const bool m = isMaximized();
            shell_->setMaximizedState(m);
            if (maxBtn_) maxBtn_->setKind(m ? WinButton::Restore : WinButton::Max);
        }
    }

    // Перетаскивание окна за шапку и боковую панель, двойной щелчок по шапке — развернуть
    bool eventFilter(QObject* o, QEvent* e) override {
        if (o == header_ || o == sidebar_) {
            if (e->type() == QEvent::MouseButtonPress) {
                auto* me = static_cast<QMouseEvent*>(e);
                if (me->button() == Qt::LeftButton && !isMaximized() && windowHandle()) {
                    windowHandle()->startSystemMove();
                    return true;
                }
            } else if (o == header_ && e->type() == QEvent::MouseButtonDblClick) {
                toggleMax();
                return true;
            }
        }
        return QMainWindow::eventFilter(o, e);
    }

private:
    struct WaitCursor {
        WaitCursor() { QGuiApplication::setOverrideCursor(Qt::WaitCursor); }
        ~WaitCursor() { QGuiApplication::restoreOverrideCursor(); }
    };

    static QScrollArea* wrapScroll(QWidget* inner) {
        auto* a = new QScrollArea;
        a->setWidgetResizable(true);
        a->setFrameShape(QFrame::NoFrame);
        a->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        a->viewport()->setAutoFillBackground(false);
        a->setWidget(inner);
        return a;
    }

    void toggleMax() {
        if (isMaximized()) showNormal(); else showMaximized();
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

    // ----- каркас -----
    QWidget* buildSidebar() {
        sidebar_ = new QWidget;
        sidebar_->setFixedWidth(230);
        sidebar_->installEventFilter(this);
        auto* l = new QVBoxLayout(sidebar_);
        l->setContentsMargins(10, 22, 10, 16);
        l->setSpacing(4);

        auto* brandRow = new QHBoxLayout;
        brandRow->setContentsMargins(10, 0, 0, 0);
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
        l->addSpacing(24);

        struct Item { Ico ic; const char* text; };
        const Item items[] = {{Ico::Dash, "Панель"}, {Ico::Bolt, "Оптимизация"}, {Ico::Sliders, "Tweaks Center"},
                              {Ico::Chip, "Система"}, {Ico::Cross, "Прицелы"}, {Ico::Gear, "Настройки"}};
        auto* grp = new QButtonGroup(this);
        for (int i = 0; i < 6; ++i) {
            auto* b = new NavButton(items[i].ic, items[i].text);
            b->setChecked(i == 0);
            grp->addButton(b, i);
            l->addWidget(b);
        }
        connect(grp, &QButtonGroup::idClicked, this, [this](int id) { showPage(id); });
        l->addStretch();

        adminLbl_ = tagLabel("");
        if (isElevated()) {
            adminLbl_->setText("● АДМИНИСТРАТОР: ДА");
            adminLbl_->setStyleSheet("color:#34D399;");
        } else {
            adminLbl_->setText("● АДМИНИСТРАТОР: НЕТ");
            adminLbl_->setStyleSheet("color:#F59E0B;");
        }
        adminLbl_->setToolTip("Права администратора нужны для твиков, служб и сетевых настроек");
        auto* ver = tagLabel(QString("версия %1").arg(kAppVersion));
        l->addWidget(adminLbl_);
        l->addWidget(ver);
        return sidebar_;
    }

    QWidget* buildHeader() {
        header_ = new QWidget;
        header_->setFixedHeight(64);
        header_->installEventFilter(this);
        auto* l = new QHBoxLayout(header_);
        l->setContentsMargins(30, 12, 12, 6);
        l->setSpacing(14);
        titleLbl_ = titleLabel("Мониторинг системы");
        l->addWidget(titleLbl_);
        l->addStretch(1);
        modeLbl_ = tagLabel("режимы: выключены");
        fpsChip_ = tagLabel("FPS: Н/Д");
        fpsChip_->setToolTip("Замер FPS появится на следующем этапе: Windows отдаёт его через события ETW. Числа не подставляются.");
        pingChip_ = tagLabel("Пинг: —");
        l->addWidget(modeLbl_);
        l->addWidget(fpsChip_);
        l->addWidget(pingChip_);
        l->addSpacing(8);
        auto* minB = new WinButton(WinButton::Min);
        maxBtn_ = new WinButton(WinButton::Max);
        auto* closeB = new WinButton(WinButton::Close);
        l->addWidget(minB);
        l->addWidget(maxBtn_);
        l->addWidget(closeB);
        connect(minB, &QAbstractButton::clicked, this, [this] { showMinimized(); });
        connect(maxBtn_, &QAbstractButton::clicked, this, [this] { toggleMax(); });
        connect(closeB, &QAbstractButton::clicked, this, [this] { close(); });
        return header_;
    }

    void showPage(int id) {
        static const QStringList titles = {"Мониторинг системы", "Оптимизация", "Tweaks Center", "Система", "Прицелы", "Настройки"};
        pages_->setCurrentIndex(id);
        titleLbl_->setText(titles.value(id).toUpper());
    }

    // ----- страницы -----
    QWidget* buildDashboard() {
        auto* page = new QWidget;
        auto* grid = new QGridLayout(page);
        grid->setContentsMargins(30, 6, 30, 26);
        grid->setSpacing(16);

        cpuName_ = SystemMonitor::cpuName();
        cpuCard_ = new MetricCard("Процессор");
        gpuCard_ = new MetricCard("Видеокарта");
        ramCard_ = new MetricCard("Оперативная память", MetricCard::Meter);
        netCard_ = new MetricCard("Сеть", MetricCard::Spark, true, 1024);
        pingCard_ = new PingCard;
        for (HudCard* c : {static_cast<HudCard*>(cpuCard_), static_cast<HudCard*>(gpuCard_), static_cast<HudCard*>(ramCard_)}) {
            c->setMinimumHeight(176);
            c->setMaximumHeight(220);
        }
        grid->addWidget(cpuCard_, 0, 0);
        grid->addWidget(gpuCard_, 0, 1);
        grid->addWidget(ramCard_, 0, 2);
        netCard_->setMaximumHeight(420);
        pingCard_->setMaximumHeight(420);
        grid->addWidget(netCard_, 1, 0, 1, 2, Qt::AlignTop);
        grid->addWidget(pingCard_, 1, 2, Qt::AlignTop);
        for (int i = 0; i < 3; ++i) grid->setColumnStretch(i, 1);
        grid->setRowStretch(0, 0);
        grid->setRowStretch(1, 1);
        cpuCard_->detail->setText(cpuName_ + "  •  потоков: " + QString::number(QThread::idealThreadCount()));
        gpuCard_->detail->setText(SystemMonitor::gpuName());
        return page;
    }

    QWidget* buildOptimize() {
        auto* page = new QWidget;
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(30, 6, 30, 26);
        v->setSpacing(14);

        if (!isElevated()) {  // предупреждение, если запущено без прав администратора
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
        autostartChk_ = new QCheckBox("Запускать вместе с Windows (сразу в трей)");  // размещается на странице настроек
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

    QWidget* buildSystem() {
        auto* page = new QWidget;
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(30, 6, 30, 26);
        v->setSpacing(14);
        auto* top = new QHBoxLayout;
        auto* note = new QLabel("Температуры и обороты вентиляторов Windows не отдаёт без драйвера сторонних утилит, поэтому здесь их нет.");
        note->setObjectName("sub");
        note->setWordWrap(true);
        auto* r = new QPushButton("ОБНОВИТЬ");
        r->setObjectName("ghost");
        top->addWidget(note, 1);
        top->addWidget(r);
        v->addLayout(top);
        sysGrid_ = new QGridLayout;
        sysGrid_->setSpacing(16);
        sysGrid_->setColumnStretch(0, 1);
        sysGrid_->setColumnStretch(1, 1);
        v->addLayout(sysGrid_);
        v->addStretch();
        fillSystem();
        connect(r, &QPushButton::clicked, this, [this] { fillSystem(); });
        return page;
    }

    void fillSystem() {
        while (QLayoutItem* it = sysGrid_->takeAt(0)) {
            if (QWidget* w = it->widget()) w->deleteLater();
            delete it;
        }
        int i = 0;
        for (const HwSection& s : hardwareSections()) {
            auto* c = new HudCard;
            auto* g = new QGridLayout(c);
            g->setContentsMargins(20, 16, 20, 16);
            g->setVerticalSpacing(8);
            g->setHorizontalSpacing(16);
            g->addWidget(tagLabel(s.title), 0, 0, 1, 2);
            int r = 1;
            for (const auto& kv : s.rows) {
                if (kv.second.trimmed().isEmpty()) continue;
                auto* k = new QLabel(kv.first);
                k->setObjectName("sub");
                auto* val = new QLabel(kv.second);
                val->setWordWrap(true);
                val->setTextInteractionFlags(Qt::TextSelectableByMouse);
                g->addWidget(k, r, 0, Qt::AlignTop);
                g->addWidget(val, r, 1);
                ++r;
            }
            g->setColumnStretch(1, 1);
            sysGrid_->addWidget(c, i / 2, i % 2, Qt::AlignTop);
            ++i;
        }
    }

    QWidget* buildSettings() {
        auto* page = new QWidget;
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(30, 6, 30, 26);
        v->setSpacing(14);

        auto* c = new HudCard;
        auto* l = new QVBoxLayout(c);
        l->setContentsMargins(20, 16, 20, 16);
        l->setSpacing(10);
        l->addWidget(tagLabel("Запуск и трей"));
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

        connect(startMin, &QCheckBox::toggled, this, [](bool on) { QSettings().setValue("startMin", on); });
        connect(notifyChk, &QCheckBox::toggled, this, [](bool on) { QSettings().setValue("notify", on); });
        connect(intervalBox, &QComboBox::currentIndexChanged, this, [this, intervalBox](int) {
            intervalMs_ = intervalBox->currentData().toInt();
            QSettings().setValue("interval", intervalMs_);
            monTimer_.setInterval(intervalMs_);
        });
        return page;
    }

    // ----- общая логика -----
    void log(const QString& m) {
        if (logBox_) logBox_->appendPlainText(QTime::currentTime().toString("HH:mm:ss") + "  " + m);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }

    void notify(const QString& msg) {
        if (tray_ && QSettings().value("notify", true).toBool())
            tray_->showMessage(kAppName, msg, QSystemTrayIcon::Information, 3000);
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
        QString name = QInputDialog::getText(this, kAppName, "Название игры:", QLineEdit::Normal, "", &ok).trimmed();
        if (!ok || name.isEmpty()) return;
        QString exe = QInputDialog::getText(this, kAppName, "Имя процесса (например, game.exe):", QLineEdit::Normal, "", &ok).trimmed();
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
        if (tweaksPage_) tweaksPage_->invalidate();
        const bool f = opt_->isOn("fps"), p = opt_->isOn("ping");
        fpsBtn_->setText(f ? "ВЫКЛЮЧИТЬ РЕЖИМ FPS" : "⚡  РЕЖИМ FPS");
        pingBtn_->setText(p ? "ВЫКЛЮЧИТЬ РЕЖИМ ПИНГА" : "📶  РЕЖИМ ПИНГА");
        if (fpsAct_) {
            fpsAct_->setText(f ? "Выключить режим FPS" : "Включить режим FPS");
            pingAct_->setText(p ? "Выключить режим пинга" : "Включить режим пинга");
        }
        if (modeLbl_) {
            QStringList on;
            if (f) on << "FPS";
            if (p) on << "ПИНГ";
            modeLbl_->setText(on.isEmpty() ? QString("РЕЖИМЫ: ВЫКЛЮЧЕНЫ") : "РЕЖИМЫ: " + on.join(" + "));
        }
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
        double dt = 0;  // накопление трафика за сессию продолжается и при скрытом окне
        if (netClock_.isValid()) dt = netClock_.restart() / 1000.0; else netClock_.start();
        if (dt > 0 && dt < 30) { sessDown_ += s.down * dt; sessUp_ += s.up * dt; }
        if (!visibleNow) return;

        pingChip_->setText(s.ping >= 0 ? QString("ПИНГ: %1 МС").arg(s.ping, 0, 'f', 0) : QString("ПИНГ: —"));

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
        ramCard_->meter->setValue(s.ram);

        netCard_->value->setText("↓ " + fmtRate(s.down));
        netCard_->detail->setText("↑ " + fmtRate(s.up) + "\nЗа сессию: ↓ " + fmtBytes(sessDown_) + "   ↑ " + fmtBytes(sessUp_));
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
        connect(xhAct_, &QAction::triggered, this, [this] { xhPage_->toggleOverlay(); });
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
        tray_->setToolTip(kAppName);
        tray_->show();
        updateOverlayUi();
    }

    void updateOverlayUi() {
        if (xhAct_) xhAct_->setText(xhPage_ && xhPage_->overlayOn() ? "Скрыть прицел (F8)" : "Показать прицел (F8)");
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

    // ----- данные -----
    bool engaged_ = false, quitting_ = false, hintShown_ = false;
    int intervalMs_ = 1000;
    double sessDown_ = 0, sessUp_ = 0;
    QElapsedTimer netClock_;
    std::unique_ptr<Optimizer> opt_;
    std::unique_ptr<TweakEngine> tweaks_;
    std::unique_ptr<CrosshairOverlay> overlay_;
    HotkeyFilter hotkey_;
    SystemMonitor mon_;
    QTimer monTimer_, watchTimer_;
    QList<Profile> profiles_;
    QString cpuName_;

    ShellWidget* shell_ = nullptr;
    QWidget *sidebar_ = nullptr, *header_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    TweaksPage* tweaksPage_ = nullptr;
    CrosshairPage* xhPage_ = nullptr;
    QGridLayout* sysGrid_ = nullptr;
    WinButton* maxBtn_ = nullptr;
    QLabel *titleLbl_ = nullptr, *modeLbl_ = nullptr, *fpsChip_ = nullptr, *pingChip_ = nullptr;
    QLabel *statusLbl_ = nullptr, *adminLbl_ = nullptr;

    QSystemTrayIcon* tray_ = nullptr;
    QAction *fpsAct_ = nullptr, *pingAct_ = nullptr, *xhAct_ = nullptr;
    QLocalServer* server_ = nullptr;
    QPushButton *fpsBtn_ = nullptr, *pingBtn_ = nullptr, *revertBtn_ = nullptr;
    QComboBox* profileBox_ = nullptr;
    QCheckBox *fpsChk_ = nullptr, *pingChk_ = nullptr, *autoChk_ = nullptr, *autostartChk_ = nullptr;
    QCheckBox *closeChk_ = nullptr, *deepChk_ = nullptr;
    QPlainTextEdit *bgEdit_ = nullptr, *logBox_ = nullptr;
    MetricCard *cpuCard_ = nullptr, *gpuCard_ = nullptr, *ramCard_ = nullptr, *netCard_ = nullptr;
    PingCard* pingCard_ = nullptr;
};
