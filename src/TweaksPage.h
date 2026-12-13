#pragma once
#include "SystemMonitor.h"
#include "Tweaks.h"
#include "Widgets.h"

inline Ico iconForCategory(const QString& id) {
    if (id == "fps") return Ico::Bolt;
    if (id == "net") return Ico::Wifi;
    if (id == "debloat") return Ico::Trash;
    if (id == "input") return Ico::Mouse;
    if (id == "gpu") return Ico::Monitor;
    if (id == "power") return Ico::Power;
    if (id == "privacy") return Ico::Shield;
    return Ico::Gear;
}

// Компактная строка твика; по клику раскрывается подробное описание
class TweakCard : public HudCard {
public:
    TweakCard(const Tweak& t, const QString& compat, QWidget* p = nullptr) : HudCard(p), tw(t) {
        setCursor(Qt::PointingHandCursor);
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(16, 12, 16, 12);
        v->setSpacing(6);

        auto* row = new QHBoxLayout;
        row->setSpacing(12);
        auto* badge = new IconBadge(iconForCategory(t.category), 38);
        auto* col = new QVBoxLayout;
        col->setSpacing(0);
        title_ = new QLabel(t.title);
        QFont f = title_->font();
        f.setBold(true);
        if (f.pointSizeF() > 0) f.setPointSizeF(f.pointSizeF() + 1);
        title_->setFont(f);
        brief_ = new ElidedLabel(t.what);
        col->addWidget(title_);
        col->addWidget(brief_);
        riskChip_ = new QLabel;
        statusChip = new QLabel;
        sw = new Switch;
        row->addWidget(badge, 0, Qt::AlignVCenter);
        row->addLayout(col, 1);
        row->addWidget(riskChip_);
        row->addWidget(statusChip);
        row->addSpacing(4);
        row->addWidget(sw);
        v->addLayout(row);

        details_ = new QWidget;
        auto* dl = new QVBoxLayout(details_);
        dl->setContentsMargins(50, 2, 0, 2);
        dl->setSpacing(4);
        addBlock(dl, "Что делает", t.what);
        addBlock(dl, "Возможный эффект", t.effect);
        if (!t.note.isEmpty()) addBlock(dl, "Важно", t.note);
        dl->addWidget(tagLabel(categoryTitle(t.category) + "   •   " + compat));
        details_->hide();
        v->addWidget(details_);

        const QColor rc = t.risk == Risk::Low ? QColor("#34D399") : t.risk == Risk::Medium ? QColor("#FBBF24") : QColor("#F87171");
        setChip(riskChip_, t.risk == Risk::Low ? "Риск: низкий" : t.risk == Risk::Medium ? "Риск: средний" : "Риск: высокий", rc);
    }

    // origin: 0 — своё изменение (можно откатить), 1 — было в системе до программы, 2 — выставил временный режим
    void setState(TStatus s, bool reboot, bool failed, int origin) {
        status = s;
        QSignalBlocker b(sw);
        sw->setChecked(s == TStatus::On);
        const bool locked = (s == TStatus::On && origin != 0);
        sw->setEnabled(s != TStatus::Unavailable && !locked);
        QString tip;
        if (failed) setChip(statusChip, "Ошибка", QColor("#F87171"));
        else if (s == TStatus::Unavailable) { setChip(statusChip, "Недоступно", QColor("#9CA3AF")); tip = "Недоступно на этом устройстве или в этой версии Windows"; }
        else if (reboot) { setChip(statusChip, "Нужна перезагрузка", QColor("#FBBF24")); tip = "Изменение вступит в силу после перезагрузки Windows"; }
        else if (s == TStatus::On && origin == 2) { setChip(statusChip, "Включён режимом", QColor("#A78BFA")); tip = "Значение выставил временный режим FPS или пинга. После его выключения вернётся прежнее."; }
        else if (s == TStatus::On && origin == 1) { setChip(statusChip, "Уже было так", QColor("#60A5FA")); tip = "Настройка была включена в системе до 2RX Optimizer, откатить её нельзя"; }
        else if (s == TStatus::On) setChip(statusChip, "Активен", QColor("#34D399"));
        else setChip(statusChip, "Отключён", QColor("#A396C9"));
        statusChip->setToolTip(tip);
        sw->setToolTip(locked ? tip : QString());
    }

    Tweak tw;
    TStatus status = TStatus::Off;
    Switch* sw = nullptr;
    QLabel* statusChip = nullptr;

protected:
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint())) {
            const bool open = !details_->isVisible();
            details_->setVisible(open);
            brief_->setVisible(!open);
        }
        HudCard::mouseReleaseEvent(e);
    }

private:
    static void addBlock(QVBoxLayout* v, const QString& head, const QString& text) {
        v->addWidget(tagLabel(head));
        auto* l = new QLabel(text);
        l->setWordWrap(true);
        v->addWidget(l);
    }
    QLabel *title_ = nullptr, *riskChip_ = nullptr;
    ElidedLabel* brief_ = nullptr;
    QWidget* details_ = nullptr;
};

// Страница Tweaks Center
class TweaksPage : public QWidget {
public:
    explicit TweaksPage(TweakEngine* e, QWidget* parent = nullptr) : QWidget(parent), eng_(e) { build(); }

    // Вызывается при смене режимов: обновить сразу, если страница открыта, иначе при следующем показе
    void invalidate() {
        if (isVisible()) refreshAll(); else lastRefresh_.invalidate();
    }

    void refreshAll() {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        for (TweakCard* c : cards_) updateCard(c, false);
        QGuiApplication::restoreOverrideCursor();
        applyFilter();
        lastRefresh_.start();
    }

protected:
    void showEvent(QShowEvent* ev) override {
        QWidget::showEvent(ev);
        updateBanner();
        if (!lastRefresh_.isValid() || lastRefresh_.elapsed() > 30000) refreshAll();
    }

private:
    void build() {
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(30, 6, 30, 20);
        v->setSpacing(12);
        auto* hint = new QLabel("Каждая настройка обратима: перед изменением программа запоминает исходное значение, а после применения "
                                "проверяет результат. Нажми на строку, чтобы увидеть подробности. Массовое включение затрагивает только настройки с низким риском.");
        hint->setObjectName("sub");
        hint->setWordWrap(true);
        v->addWidget(hint);

        banner_ = new QLabel;
        banner_->setWordWrap(true);
        v->addWidget(banner_);

        auto* f = new QHBoxLayout;
        f->setSpacing(10);
        search_ = new QLineEdit;
        search_->setPlaceholderText("Поиск по названию и описанию");
        catBox_ = new QComboBox;
        catBox_->addItem("Все категории", "");
        for (const char* id : {"fps", "net", "debloat", "input", "gpu", "power", "privacy", "adv"})
            catBox_->addItem(categoryTitle(id), id);
        riskBox_ = new QComboBox;
        riskBox_->addItems({"Любой риск", "Низкий", "Средний", "Высокий"});
        statBox_ = new QComboBox;
        statBox_->addItems({"Любой статус", "Активные", "Отключённые", "Недоступные"});
        f->addWidget(search_, 1);
        f->addWidget(catBox_);
        f->addWidget(riskBox_);
        f->addWidget(statBox_);
        v->addLayout(f);

        auto* a = new QHBoxLayout;
        a->setSpacing(8);
        auto mk = [&](const QString& t) {
            auto* b = new QPushButton(t.toUpper());
            b->setObjectName("ghost");
            a->addWidget(b);
            return b;
        };
        auto* bEnable = mk("Включить безопасные");
        auto* bDisable = mk("Отключить активные");
        auto* bPoint = mk("Точка восстановления");
        auto* bReset = mk("Сбросить всё");
        auto* bDns = mk("DNS-кэш");
        auto* bTemp = mk("Временные файлы");
        a->addStretch();
        v->addLayout(a);

        summary_ = tagLabel("");
        v->addWidget(summary_);

        auto* area = new QScrollArea;
        area->setWidgetResizable(true);
        area->setFrameShape(QFrame::NoFrame);
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        area->viewport()->setAutoFillBackground(false);
        auto* holder = new QWidget;
        auto* hl = new QVBoxLayout(holder);
        hl->setContentsMargins(0, 0, 8, 0);
        hl->setSpacing(10);

        // карточки группируются по категориям
        QList<Tweak> sorted;
        for (const char* id : {"fps", "net", "debloat", "input", "gpu", "power", "privacy", "adv"})
            for (const Tweak& t : eng_->all())
                if (t.category == id) sorted.append(t);
        QString lastCat;
        for (const Tweak& t : sorted) {
            if (t.category != lastCat) {
                lastCat = t.category;
                auto* h = tagLabel(categoryTitle(t.category));
                h->setContentsMargins(4, 10, 0, 0);
                headers_[t.category] = h;
                hl->addWidget(h);
            }
            auto* c = new TweakCard(t, eng_->compat(t));
            cards_.append(c);
            hl->addWidget(c);
            connect(c->sw, &QAbstractButton::clicked, this, [this, c](bool on) { onToggle(c, on); });
        }
        hl->addStretch();
        area->setWidget(holder);
        v->addWidget(area, 1);

        connect(search_, &QLineEdit::textChanged, this, [this] { applyFilter(); });
        for (QComboBox* b : {catBox_, riskBox_, statBox_})
            connect(b, &QComboBox::currentIndexChanged, this, [this] { applyFilter(); });
        connect(bEnable, &QPushButton::clicked, this, [this] { bulkEnable(); });
        connect(bDisable, &QPushButton::clicked, this, [this] { bulkDisable(); });
        connect(bPoint, &QPushButton::clicked, this, [this] { restorePoint(true); });
        connect(bReset, &QPushButton::clicked, this, [this] { resetAll(); });
        connect(bDns, &QPushButton::clicked, this, [this] {
            eng_->flushDns();
            QMessageBox::information(this, kAppName, "DNS-кэш очищен.");
        });
        connect(bTemp, &QPushButton::clicked, this, [this] {
            if (QMessageBox::question(this, kAppName, "Удалить временные файлы старше суток из папок Temp пользователя и Windows?") != QMessageBox::Yes) return;
            QGuiApplication::setOverrideCursor(Qt::WaitCursor);
            const qint64 n = eng_->cleanTemp();
            QGuiApplication::restoreOverrideCursor();
            QMessageBox::information(this, kAppName, "Освобождено: " + fmtBytes(double(n)));
        });
        updateBanner();
    }

    void updateBanner() {
        if (isElevated()) {
            banner_->hide();
            return;
        }
        banner_->setText("Нет прав администратора: твики применить не получится. Перезапусти программу от имени администратора.");
        banner_->setStyleSheet("color:#F59E0B; font-weight:600;");
        banner_->show();
    }

    void updateCard(TweakCard* c, bool failed) {
        const TStatus s = eng_->status(c->tw);
        int origin = 0;
        if (s == TStatus::On && !eng_->hasRecord(c->tw.id)) origin = eng_->modeOwned(c->tw) ? 2 : 1;
        c->setState(s, eng_->rebootPending(c->tw.id) && s != TStatus::Unavailable, failed, origin);
        if (!isElevated() && s != TStatus::Unavailable) c->sw->setEnabled(false);
    }

    void applyFilter() {
        const QString q = search_->text().trimmed().toLower();
        const QString cat = catBox_->currentData().toString();
        int shown = 0, active = 0;
        QSet<QString> catsShown;
        for (TweakCard* c : cards_) {
            const Tweak& t = c->tw;
            bool ok = true;
            if (!q.isEmpty()) ok = (t.title + " " + t.what + " " + t.effect).toLower().contains(q);
            if (ok && !cat.isEmpty()) ok = (t.category == cat);
            const int r = riskBox_->currentIndex();
            if (ok && r > 0) ok = (int(t.risk) == r - 1);
            const int s = statBox_->currentIndex();
            if (ok && s == 1) ok = (c->status == TStatus::On);
            if (ok && s == 2) ok = (c->status == TStatus::Off);
            if (ok && s == 3) ok = (c->status == TStatus::Unavailable);
            c->setVisible(ok);
            if (ok) { ++shown; catsShown.insert(t.category); }
            if (c->status == TStatus::On) ++active;
        }
        for (auto it = headers_.begin(); it != headers_.end(); ++it) it.value()->setVisible(catsShown.contains(it.key()));
        summary_->setText(QString("Показано %1 из %2   •   активно: %3   •   Windows build %4")
                              .arg(shown).arg(cards_.size()).arg(active).arg(eng_->winBuild()));
    }

    void onToggle(TweakCard* c, bool on) {
        const Tweak& t = c->tw;
        if (on && t.risk == Risk::High) {
            const auto r = QMessageBox::warning(this, kAppName,
                QString("Высокий риск: %1\n\n%2\n\nПрименить?").arg(t.title, t.note.isEmpty() ? t.effect : t.note),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (r != QMessageBox::Yes) { updateCard(c, false); return; }
        }
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        const QString err = on ? eng_->apply(t) : eng_->revert(t);
        QGuiApplication::restoreOverrideCursor();
        updateCard(c, !err.isEmpty() && on);
        applyFilter();
        if (!err.isEmpty()) QMessageBox::warning(this, kAppName, t.title + "\n\n" + err);
        else if (t.reboot) QMessageBox::information(this, kAppName, "Изменение вступит в силу после перезагрузки Windows.");
    }

    // true — продолжать; false — пользователь отменил
    bool restorePoint(bool explicitRequest) {
        if (!explicitRequest) {
            const auto r = QMessageBox::question(this, kAppName, "Создать точку восстановления Windows перед изменениями?",
                                                 QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
            if (r == QMessageBox::Cancel) return false;
            if (r == QMessageBox::No) return true;
        }
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        const bool ok = eng_->createRestorePoint();
        QGuiApplication::restoreOverrideCursor();
        if (ok) {
            QMessageBox::information(this, kAppName, "Точка восстановления создана.");
        } else {
            QMessageBox::warning(this, kAppName,
                "Точку создать не удалось. Проверь, что включена защита системы (Свойства системы → Защита системы), "
                "и что за последние 24 часа точка не создавалась: так ограничивает Windows.");
            if (!explicitRequest)
                return QMessageBox::question(this, kAppName, "Продолжить без точки восстановления?") == QMessageBox::Yes;
        }
        return true;
    }

    void bulkEnable() {
        if (!isElevated()) { QMessageBox::warning(this, kAppName, "Нужны права администратора."); return; }
        QList<TweakCard*> todo;
        for (TweakCard* c : cards_)
            if (c->isVisible() && c->status == TStatus::Off && c->tw.risk == Risk::Low) todo << c;
        if (todo.isEmpty()) { QMessageBox::information(this, kAppName, "Среди показанных нет отключённых настроек с низким риском."); return; }
        QStringList names;
        for (TweakCard* c : todo) names << "• " + c->tw.title;
        if (QMessageBox::question(this, kAppName, QString("Будет включено настроек: %1\n\n%2\n\nПродолжить?").arg(todo.size()).arg(names.join("\n"))) != QMessageBox::Yes) return;
        if (!restorePoint(false)) return;
        runBatch(todo, true);
    }

    void bulkDisable() {
        if (!isElevated()) { QMessageBox::warning(this, kAppName, "Нужны права администратора."); return; }
        QList<TweakCard*> todo;
        for (TweakCard* c : cards_)
            if (c->isVisible() && c->status == TStatus::On && eng_->hasRecord(c->tw.id)) todo << c;
        if (todo.isEmpty()) { QMessageBox::information(this, kAppName, "Среди показанных нет настроек, которые включила эта программа."); return; }
        if (QMessageBox::question(this, kAppName, QString("Вернуть исходные значения у %1 настроек?").arg(todo.size())) != QMessageBox::Yes) return;
        runBatch(todo, false);
    }

    void resetAll() {
        if (!isElevated()) { QMessageBox::warning(this, kAppName, "Нужны права администратора."); return; }
        QList<TweakCard*> todo;
        for (TweakCard* c : cards_) if (eng_->hasRecord(c->tw.id)) todo << c;
        if (todo.isEmpty()) { QMessageBox::information(this, kAppName, "Применённых изменений нет."); return; }
        if (QMessageBox::question(this, kAppName, QString("Вернуть исходные значения у всех применённых настроек (%1)?").arg(todo.size())) != QMessageBox::Yes) return;
        runBatch(todo, false);
    }

    void runBatch(const QList<TweakCard*>& todo, bool on) {
        QStringList errors;
        bool reboot = false;
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        for (TweakCard* c : todo) {
            const QString err = on ? eng_->apply(c->tw) : eng_->revert(c->tw);
            if (!err.isEmpty()) errors << c->tw.title + ": " + err;
            if (c->tw.reboot) reboot = true;
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
        QGuiApplication::restoreOverrideCursor();
        for (TweakCard* c : todo) updateCard(c, false);
        applyFilter();
        QString msg = QString("Готово. Обработано: %1, ошибок: %2.").arg(todo.size()).arg(errors.size());
        if (!errors.isEmpty()) msg += "\n\n" + errors.join("\n");
        if (reboot) msg += "\n\nДля части настроек нужна перезагрузка Windows.";
        QMessageBox::information(this, kAppName, msg);
    }

    TweakEngine* eng_;
    QList<TweakCard*> cards_;
    QMap<QString, QLabel*> headers_;
    QLineEdit* search_ = nullptr;
    QComboBox *catBox_ = nullptr, *riskBox_ = nullptr, *statBox_ = nullptr;
    QLabel *summary_ = nullptr, *banner_ = nullptr;
    QElapsedTimer lastRefresh_;
};
