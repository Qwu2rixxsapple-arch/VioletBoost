#pragma once
#include "Crosshair.h"
#include "Widgets.h"

// Конфигуратор прицелов: библиотека, слои, свойства слоя, глобальные настройки, обмен кодом.
class CrosshairPage : public QWidget {
public:
    explicit CrosshairPage(CrosshairOverlay* overlay, QWidget* parent = nullptr) : QWidget(parent), overlay_(overlay) {
        load();
        build();
        fillPresets();
        fillElems();
        syncElem();
        syncGlobal();
        updateToggle();
        changed();
    }

    bool overlayOn() const { return on_; }
    void toggleOverlay() {
        on_ = !on_;
        overlay_->setActive(on_);
        updateToggle();
        if (onOverlayChanged) onOverlayChanged(on_);
    }
    std::function<void(bool)> onOverlayChanged;

private:
    struct Prop {
        QSlider* s;
        QLabel* l;
        QLabel* name;
        QString key;
        std::function<int(const XElem&)> get;
        std::function<void(XElem&, int)> set;
    };
    struct GProp {
        QSlider* s;
        QLabel* l;
        std::function<int()> get;
        std::function<void(int)> set;
    };

    static QString typeName(int t) {
        static const QStringList n = {"Линия", "Круг", "Треугольник", "Шеврон", "Дуга"};
        return n.value(t, "Слой");
    }
    static QString elemLabel(const XElem& e) {
        QString s = typeName(e.type);
        if (e.copies > 1) s += QString("  ×%1").arg(e.copies);
        return s;
    }
    XElem* cur() { return (sel_ >= 0 && sel_ < xh_.elems.size()) ? &xh_.elems[sel_] : nullptr; }

    // ----- данные -----
    void load() {
        all_ = builtinCrosshairs();
        builtinCount_ = int(all_.size());
        QSettings st;
        for (const QString& js : st.value("xh2/custom").toStringList()) {
            const auto d = QJsonDocument::fromJson(js.toUtf8());
            if (!d.isObject()) continue;
            const Crosshair c = Crosshair::fromJson(d.object());
            if (!c.elems.isEmpty()) all_.append(c);
        }
        const auto d = QJsonDocument::fromJson(st.value("xh2/current").toString().toUtf8());
        xh_ = d.isObject() ? Crosshair::fromJson(d.object()) : all_.first();
        if (xh_.elems.isEmpty()) xh_ = all_.first();
    }
    void saveCustom() {
        QStringList l;
        for (int i = builtinCount_; i < all_.size(); ++i)
            l << QString::fromUtf8(QJsonDocument(all_[i].toJson()).toJson(QJsonDocument::Compact));
        QSettings().setValue("xh2/custom", l);
    }
    QScreen* currentScreen() const {
        const auto list = QGuiApplication::screens();
        const int i = screenBox_ ? screenBox_->currentIndex() : 0;
        return (i >= 0 && i < list.size()) ? list[i] : QGuiApplication::primaryScreen();
    }
    void changed() {
        if (preview_) preview_->set(xh_);
        overlay_->setCrosshair(xh_, currentScreen());
        QSettings().setValue("xh2/current", QString::fromUtf8(QJsonDocument(xh_.toJson()).toJson(QJsonDocument::Compact)));
    }
    void updateToggle() {
        if (toggleBtn_) toggleBtn_->setText(QString(on_ ? "Скрыть прицел  (F8)" : "Показать прицел  (F8)").toUpper());
    }

    // ----- интерфейс -----
    QPushButton* ghost(const QString& t) {
        auto* b = new QPushButton(t.toUpper());
        b->setObjectName("ghost");
        return b;
    }

    void addProp(QGridLayout* g, int& row, const QString& label, int lo, int hi, const QString& key,
                 std::function<int(const XElem&)> get, std::function<void(XElem&, int)> set) {
        auto* nm = new QLabel(label);
        nm->setObjectName("sub");
        auto* sl = new QSlider(Qt::Horizontal);
        sl->setRange(lo, hi);
        auto* vl = new QLabel;
        vl->setMinimumWidth(40);
        vl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        g->addWidget(nm, row, 0);
        g->addWidget(sl, row, 1);
        g->addWidget(vl, row, 2);
        props_.append({sl, vl, nm, key, get, set});
        connect(sl, &QSlider::valueChanged, this, [this, set, vl](int v) {
            XElem* e = cur();
            if (!e) return;
            set(*e, v);
            vl->setText(QString::number(v));
            refreshItemText(sel_);
            updateRowVisibility();
            changed();
        });
        ++row;
    }

    void addGlobal(QGridLayout* g, int& row, const QString& label, int lo, int hi, std::function<int()> get, std::function<void(int)> set) {
        auto* nm = new QLabel(label);
        nm->setObjectName("sub");
        auto* sl = new QSlider(Qt::Horizontal);
        sl->setRange(lo, hi);
        auto* vl = new QLabel;
        vl->setMinimumWidth(40);
        vl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        g->addWidget(nm, row, 0);
        g->addWidget(sl, row, 1);
        g->addWidget(vl, row, 2);
        gprops_.append({sl, vl, get, set});
        connect(sl, &QSlider::valueChanged, this, [this, set, vl](int v) {
            set(v);
            vl->setText(QString::number(v));
            changed();
        });
        ++row;
    }

    void build() {
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(30, 6, 30, 24);
        v->setSpacing(14);
        auto* hint = new QLabel("Собери любой прицел из слоёв: линий, кругов, треугольников, шевронов и дуг. Прицел рисуется поверх игры, "
                                "клики через него проходят. Включение: F8. В играх виден в режиме «Окно» или «Окно без рамки».");
        hint->setObjectName("sub");
        hint->setWordWrap(true);
        v->addWidget(hint);

        auto* row = new QHBoxLayout;
        row->setSpacing(16);

        // --- библиотека ---
        auto* left = new HudCard;
        left->setFixedWidth(240);
        auto* ll = new QVBoxLayout(left);
        ll->setContentsMargins(16, 16, 16, 16);
        ll->setSpacing(8);
        ll->addWidget(tagLabel("Библиотека"));
        presetList_ = new QListWidget;
        ll->addWidget(presetList_, 1);
        auto* bNew = ghost("Новый");
        auto* bSave = ghost("Сохранить");
        delBtn_ = ghost("Удалить");
        auto* bImp = ghost("Импорт");
        auto* bExp = ghost("Экспорт кода");
        auto* g1 = new QGridLayout;
        g1->setSpacing(6);
        g1->addWidget(bNew, 0, 0);
        g1->addWidget(bSave, 0, 1);
        g1->addWidget(delBtn_, 1, 0);
        g1->addWidget(bImp, 1, 1);
        g1->addWidget(bExp, 2, 0, 1, 2);
        ll->addLayout(g1);
        row->addWidget(left);

        // --- предпросмотр и общие настройки ---
        auto* mid = new HudCard;
        mid->setFixedWidth(340);
        auto* ml = new QVBoxLayout(mid);
        ml->setContentsMargins(20, 18, 20, 18);
        ml->setSpacing(12);
        ml->addWidget(tagLabel("Предпросмотр"));
        preview_ = new CrosshairPreview;
        ml->addWidget(preview_, 0, Qt::AlignHCenter);
        auto* gg = new QGridLayout;
        gg->setVerticalSpacing(8);
        gg->setColumnStretch(1, 1);
        int gr = 0;
        addGlobal(gg, gr, "Масштаб, %", 30, 400, [this] { return xh_.scale; }, [this](int x) { xh_.scale = x; });
        addGlobal(gg, gr, "Прозрачность", 10, 100, [this] { return xh_.opacity; }, [this](int x) { xh_.opacity = x; });
        addGlobal(gg, gr, "Сдвиг по X", -300, 300, [this] { return xh_.ox; }, [this](int x) { xh_.ox = x; });
        addGlobal(gg, gr, "Сдвиг по Y", -300, 300, [this] { return xh_.oy; }, [this](int x) { xh_.oy = x; });
        ml->addLayout(gg);
        screenBox_ = new QComboBox;
        for (QScreen* sc : QGuiApplication::screens())
            screenBox_->addItem(QString("Монитор: %1  (%2×%3)").arg(sc->name()).arg(sc->size().width()).arg(sc->size().height()));
        ml->addWidget(screenBox_);
        toggleBtn_ = new QPushButton;
        toggleBtn_->setObjectName("primary");
        toggleBtn_->setMinimumHeight(56);
        tracking(toggleBtn_, 1.2);
        ml->addWidget(toggleBtn_);
        ml->addStretch();
        row->addWidget(mid);

        // --- слои ---
        auto* right = new HudCard;
        auto* rl = new QVBoxLayout(right);
        rl->setContentsMargins(20, 18, 20, 18);
        rl->setSpacing(10);
        rl->addWidget(tagLabel("Слои"));
        elemList_ = new QListWidget;
        elemList_->setMinimumHeight(120);
        elemList_->setMaximumHeight(150);
        rl->addWidget(elemList_);
        auto* br = new QHBoxLayout;
        br->setSpacing(6);
        auto* addBtn = ghost("＋ Слой");
        auto* menu = new QMenu(addBtn);
        for (int t = 0; t < 5; ++t) {
            QAction* a = menu->addAction(typeName(t));
            connect(a, &QAction::triggered, this, [this, t] { addElem(t); });
        }
        addBtn->setMenu(menu);
        auto* bDup = ghost("Копия");
        auto* bDel = ghost("Удалить");
        auto* bUp = ghost("↑");
        auto* bDown = ghost("↓");
        for (QPushButton* b : {addBtn, bDup, bDel, bUp, bDown}) br->addWidget(b);
        rl->addLayout(br);

        auto* g = new QGridLayout;
        g->setVerticalSpacing(8);
        g->setColumnStretch(1, 1);
        int r = 0;
        auto* tl = new QLabel("Тип");
        tl->setObjectName("sub");
        typeBox_ = new QComboBox;
        for (int t = 0; t < 5; ++t) typeBox_->addItem(typeName(t));
        g->addWidget(tl, r, 0);
        g->addWidget(typeBox_, r, 1, 1, 2);
        ++r;
        addProp(g, r, "Размер", 0, 100, "len", [](const XElem& e) { return e.len; }, [](XElem& e, int x) { e.len = x; });
        addProp(g, r, "Толщина", 1, 30, "thick", [](const XElem& e) { return e.thick; }, [](XElem& e, int x) { e.thick = x; });
        addProp(g, r, "Зазор от центра", 0, 100, "gap", [](const XElem& e) { return e.gap; }, [](XElem& e, int x) { e.gap = x; });
        addProp(g, r, "Поворот", 0, 359, "rot", [](const XElem& e) { return e.rot; }, [](XElem& e, int x) { e.rot = x; });
        addProp(g, r, "Копий по кругу", 1, 24, "copies", [](const XElem& e) { return e.copies; }, [](XElem& e, int x) { e.copies = x; });
        addProp(g, r, "Угол раскладки", 10, 360, "span", [](const XElem& e) { return e.span; }, [](XElem& e, int x) { e.span = x; });
        addProp(g, r, "Длина дуги, °", 5, 360, "arc", [](const XElem& e) { return e.arc; }, [](XElem& e, int x) { e.arc = x; });
        addProp(g, r, "Сдвиг слоя X", -150, 150, "ox", [](const XElem& e) { return e.ox; }, [](XElem& e, int x) { e.ox = x; });
        addProp(g, r, "Сдвиг слоя Y", -150, 150, "oy", [](const XElem& e) { return e.oy; }, [](XElem& e, int x) { e.oy = x; });
        addProp(g, r, "Прозрачность слоя", 5, 100, "opacity", [](const XElem& e) { return e.opacity; }, [](XElem& e, int x) { e.opacity = x; });
        addProp(g, r, "Толщина обводки", 0, 6, "outW", [](const XElem& e) { return e.outW; }, [](XElem& e, int x) { e.outW = x; });
        fillChk_ = new QCheckBox("Заливка");
        flipChk_ = new QCheckBox("Развернуть");
        outlineChk_ = new QCheckBox("Обводка");
        auto* cb = new QHBoxLayout;
        cb->addWidget(fillChk_);
        cb->addWidget(flipChk_);
        cb->addWidget(outlineChk_);
        cb->addStretch();
        g->addLayout(cb, r, 0, 1, 3);
        ++r;
        colorBtn_ = ghost("Цвет слоя");
        outColorBtn_ = ghost("Цвет обводки");
        auto* cr = new QHBoxLayout;
        cr->addWidget(colorBtn_);
        cr->addWidget(outColorBtn_);
        g->addLayout(cr, r, 0, 1, 3);
        rl->addLayout(g);
        rl->addStretch();
        row->addWidget(right, 1);
        v->addLayout(row);
        v->addStretch();

        // --- сигналы ---
        connect(presetList_, &QListWidget::currentRowChanged, this, [this](int i) {
            if (i < 0 || i >= all_.size()) return;
            xh_ = all_[i];
            sel_ = 0;
            fillElems();
            syncElem();
            syncGlobal();
            delBtn_->setEnabled(i >= builtinCount_);
            changed();
        });
        connect(elemList_, &QListWidget::currentRowChanged, this, [this](int i) {
            sel_ = i;
            syncElem();
        });
        connect(elemList_, &QListWidget::itemChanged, this, [this](QListWidgetItem* it) {
            const int i = elemList_->row(it);
            if (i < 0 || i >= xh_.elems.size()) return;
            xh_.elems[i].visible = (it->checkState() == Qt::Checked);
            changed();
        });
        connect(typeBox_, &QComboBox::currentIndexChanged, this, [this](int t) {
            if (XElem* e = cur()) {
                e->type = t;
                refreshItemText(sel_);
                updateRowVisibility();
                changed();
            }
        });
        connect(fillChk_, &QCheckBox::toggled, this, [this](bool on) { if (XElem* e = cur()) { e->fill = on; updateRowVisibility(); changed(); } });
        connect(flipChk_, &QCheckBox::toggled, this, [this](bool on) { if (XElem* e = cur()) { e->flip = on; changed(); } });
        connect(outlineChk_, &QCheckBox::toggled, this, [this](bool on) { if (XElem* e = cur()) { e->outline = on; updateRowVisibility(); changed(); } });
        connect(colorBtn_, &QPushButton::clicked, this, [this] {
            if (XElem* e = cur()) {
                const QColor c = QColorDialog::getColor(e->color, this, "Цвет слоя");
                if (c.isValid()) { e->color = c; syncElem(); changed(); }
            }
        });
        connect(outColorBtn_, &QPushButton::clicked, this, [this] {
            if (XElem* e = cur()) {
                const QColor c = QColorDialog::getColor(e->outColor, this, "Цвет обводки");
                if (c.isValid()) { e->outColor = c; syncElem(); changed(); }
            }
        });
        connect(bDup, &QPushButton::clicked, this, [this] {
            if (XElem* e = cur()) {
                if (xh_.elems.size() >= 24) return;
                xh_.elems.insert(sel_ + 1, *e);
                ++sel_;
                fillElems();
                syncElem();
                changed();
            }
        });
        connect(bDel, &QPushButton::clicked, this, [this] {
            if (!cur()) return;
            xh_.elems.removeAt(sel_);
            sel_ = qMax(0, qMin(sel_, int(xh_.elems.size()) - 1));
            fillElems();
            syncElem();
            changed();
        });
        connect(bUp, &QPushButton::clicked, this, [this] { moveElem(-1); });
        connect(bDown, &QPushButton::clicked, this, [this] { moveElem(1); });
        connect(screenBox_, &QComboBox::currentIndexChanged, this, [this] { changed(); });
        connect(toggleBtn_, &QPushButton::clicked, this, [this] { toggleOverlay(); });

        connect(bNew, &QPushButton::clicked, this, [this] {
            xh_ = Crosshair();
            xh_.elems.append(xLine(10, 2, 4, "#39FF88"));
            sel_ = 0;
            presetList_->blockSignals(true);
            presetList_->clearSelection();
            presetList_->setCurrentRow(-1);
            presetList_->blockSignals(false);
            fillElems();
            syncElem();
            syncGlobal();
            changed();
        });
        connect(bSave, &QPushButton::clicked, this, [this] {
            bool ok = false;
            const QString name = QInputDialog::getText(this, kAppName, "Название прицела:", QLineEdit::Normal, xh_.name, &ok).trimmed();
            if (!ok || name.isEmpty()) return;
            xh_.name = name;
            int idx = -1;
            for (int i = builtinCount_; i < all_.size(); ++i) if (all_[i].name == name) idx = i;
            if (idx >= 0) all_[idx] = xh_;
            else { all_.append(xh_); idx = int(all_.size()) - 1; }
            saveCustom();
            fillPresets();
            presetList_->setCurrentRow(idx);
        });
        connect(delBtn_, &QPushButton::clicked, this, [this] {
            const int i = presetList_->currentRow();
            if (i < builtinCount_ || i >= all_.size()) return;
            all_.removeAt(i);
            saveCustom();
            fillPresets();
            presetList_->setCurrentRow(0);
        });
        connect(bImp, &QPushButton::clicked, this, [this] {
            bool ok = false;
            const QString code = QInputDialog::getMultiLineText(this, kAppName, "Вставь код прицела (начинается с 2RX1:)", QString(), &ok);
            if (!ok || code.trimmed().isEmpty()) return;
            Crosshair c;
            if (!Crosshair::fromCode(code, c)) {
                QMessageBox::warning(this, kAppName, "Это не код прицела 2RX Optimizer или он повреждён.");
                return;
            }
            xh_ = c;
            sel_ = 0;
            fillElems();
            syncElem();
            syncGlobal();
            changed();
        });
        connect(bExp, &QPushButton::clicked, this, [this] {
            const QString code = xh_.toCode();
            QGuiApplication::clipboard()->setText(code);
            QInputDialog::getMultiLineText(this, kAppName, "Код скопирован в буфер обмена. Им можно поделиться:", code);
        });
        delBtn_->setEnabled(false);
    }

    // ----- заполнение -----
    void fillPresets() {
        QSignalBlocker b(presetList_);
        presetList_->clear();
        for (int i = 0; i < all_.size(); ++i) presetList_->addItem((i >= builtinCount_ ? QString("★  ") : QString()) + all_[i].name);
    }
    void refreshItemText(int i) {
        if (i < 0 || i >= elemList_->count() || i >= xh_.elems.size()) return;
        QSignalBlocker b(elemList_);
        elemList_->item(i)->setText(elemLabel(xh_.elems[i]));
    }
    void fillElems() {
        QSignalBlocker b(elemList_);
        elemList_->clear();
        for (const XElem& e : xh_.elems) {
            auto* it = new QListWidgetItem(elemLabel(e));
            it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
            it->setCheckState(e.visible ? Qt::Checked : Qt::Unchecked);
            elemList_->addItem(it);
        }
        sel_ = qBound(0, sel_, qMax(0, int(xh_.elems.size()) - 1));
        if (!xh_.elems.isEmpty()) elemList_->setCurrentRow(sel_);
    }
    void syncGlobal() {
        for (const GProp& p : gprops_) {
            QSignalBlocker b(p.s);
            p.s->setValue(p.get());
            p.l->setText(QString::number(p.get()));
        }
    }
    bool relevant(const XElem& e, const QString& key) const {
        if (key == "arc") return e.type == 4;
        if (key == "span") return e.copies > 1;
        if (key == "thick" && e.type == 1) return !e.fill;  // у залитого круга толщина не нужна
        if (key == "outW") return e.outline;
        return true;
    }
    void updateRowVisibility() {
        const XElem* e = cur();
        for (const Prop& p : props_) {
            const bool vis = e && relevant(*e, p.key);
            p.name->setVisible(vis);
            p.s->setVisible(vis);
            p.l->setVisible(vis);
        }
        fillChk_->setVisible(e && e->type <= 2);
        flipChk_->setVisible(e && e->type == 2);
    }
    void syncElem() {
        const XElem* e = cur();
        const bool has = (e != nullptr);
        for (const Prop& p : props_) {
            QSignalBlocker b(p.s);
            const int val = has ? p.get(*e) : 0;
            p.s->setValue(val);
            p.l->setText(QString::number(val));
            p.s->setEnabled(has);
        }
        {
            QSignalBlocker b1(typeBox_), b2(fillChk_), b3(flipChk_), b4(outlineChk_);
            if (has) {
                typeBox_->setCurrentIndex(e->type);
                fillChk_->setChecked(e->fill);
                flipChk_->setChecked(e->flip);
                outlineChk_->setChecked(e->outline);
            }
        }
        for (QWidget* w : {static_cast<QWidget*>(typeBox_), static_cast<QWidget*>(fillChk_), static_cast<QWidget*>(flipChk_),
                           static_cast<QWidget*>(outlineChk_), static_cast<QWidget*>(colorBtn_), static_cast<QWidget*>(outColorBtn_)})
            w->setEnabled(has);
        auto paint = [&](QPushButton* b, const QColor& c) {
            b->setStyleSheet(QString("QPushButton#ghost { background:%1; color:%2; border:1px solid %3; }")
                                 .arg(c.name(), QString(c.lightness() > 140 ? "#111111" : "#FFFFFF"), pal().border));
        };
        if (has) {
            paint(colorBtn_, e->color);
            paint(outColorBtn_, e->outColor);
        }
        updateRowVisibility();
    }

    // ----- операции со слоями -----
    void addElem(int type) {
        if (xh_.elems.size() >= 24) {
            QMessageBox::information(this, kAppName, "Можно добавить не больше 24 слоёв.");
            return;
        }
        XElem e;
        e.type = type;
        if (!xh_.elems.isEmpty()) e.color = xh_.elems.first().color;
        switch (type) {
        case 0: e.len = 10; e.thick = 2; e.gap = 4; e.copies = 4; break;
        case 1: e.len = 6; e.thick = 2; e.gap = 0; e.copies = 1; e.fill = true; break;
        case 2: e.len = 7; e.thick = 6; e.gap = 5; e.copies = 4; break;
        case 3: e.len = 9; e.thick = 2; e.gap = 4; e.copies = 1; break;
        default: e.len = 12; e.thick = 2; e.gap = 0; e.arc = 60; e.copies = 4; e.rot = 45; break;
        }
        xh_.elems.append(e);
        sel_ = int(xh_.elems.size()) - 1;
        fillElems();
        syncElem();
        changed();
    }
    void moveElem(int d) {
        const int j = sel_ + d;
        if (!cur() || j < 0 || j >= xh_.elems.size()) return;
        xh_.elems.swapItemsAt(sel_, j);
        sel_ = j;
        fillElems();
        syncElem();
        changed();
    }

    CrosshairOverlay* overlay_;
    QList<Crosshair> all_;
    Crosshair xh_;
    int builtinCount_ = 0, sel_ = 0;
    bool on_ = false;
    QList<Prop> props_;
    QList<GProp> gprops_;
    QListWidget *presetList_ = nullptr, *elemList_ = nullptr;
    CrosshairPreview* preview_ = nullptr;
    QComboBox *typeBox_ = nullptr, *screenBox_ = nullptr;
    QCheckBox *fillChk_ = nullptr, *flipChk_ = nullptr, *outlineChk_ = nullptr;
    QPushButton *colorBtn_ = nullptr, *outColorBtn_ = nullptr, *toggleBtn_ = nullptr, *delBtn_ = nullptr;
};
