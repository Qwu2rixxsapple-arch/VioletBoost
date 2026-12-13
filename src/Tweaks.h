#pragma once
#include <winsock2.h>
#include <windows.h>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QSysInfo>

#include "Optimizer.h"

enum class Risk { Low, Medium, High };
enum class TStatus { Off, On, Unavailable };

struct RegOp { QString path, name; bool sz; QVariant on; };
struct PowerOp { QString sub, set; quint32 on; };

struct Tweak {
    QString id, category, title, what, effect, note;
    Risk risk = Risk::Low;
    int minBuild = 0;       // 19041 = Windows 10 2004, 22000 = Windows 11, 22621 = Windows 11 22H2
    bool reboot = false;
    QList<RegOp> regs;
    QStringList services;
    QList<PowerOp> power;
    QString custom;         // особая операция, реализованная в движке
    QString needPath, needName;  // значение реестра, без которого настройка недоступна
};

// Небольшой «строитель» для компактной записи каталога
class Tw {
public:
    Tw(const QString& id, const QString& cat, Risk r, const QString& title, const QString& what,
       const QString& effect, const QString& note = QString()) {
        t.id = id; t.category = cat; t.risk = r; t.title = title; t.what = what; t.effect = effect; t.note = note;
    }
    Tw& D(const QString& p, const QString& n, quint32 v) { t.regs.append({p, n, false, QVariant(v)}); return *this; }
    Tw& S(const QString& p, const QString& n, const QString& v) { t.regs.append({p, n, true, QVariant(v)}); return *this; }
    Tw& svc(const QStringList& s) { t.services = s; return *this; }
    Tw& pw(const QString& sub, const QString& set, quint32 v) { t.power.append({sub, set, v}); return *this; }
    Tw& build(int b) { t.minBuild = b; return *this; }
    Tw& reboot() { t.reboot = true; return *this; }
    Tw& custom(const QString& c) { t.custom = c; return *this; }
    Tw& need(const QString& p, const QString& n) { t.needPath = p; t.needName = n; return *this; }
    Tweak t;
};

inline QString categoryTitle(const QString& id) {
    if (id == "fps") return "FPS и производительность";
    if (id == "net") return "Сеть и пинг";
    if (id == "debloat") return "Очистка Windows";
    if (id == "input") return "Ввод и задержка";
    if (id == "gpu") return "Графика и GPU";
    if (id == "power") return "Питание и система";
    if (id == "privacy") return "Конфиденциальность";
    return "Расширенные";
}

// ============================ КАТАЛОГ ============================
// Только обратимые настройки Windows. Защитные механизмы (Defender, Firewall, обновления
// безопасности, защита от уязвимостей процессора, целостность памяти) не затрагиваются.
inline QList<Tweak> tweakCatalog() {
    const QString U = "HKEY_CURRENT_USER\\", M = "HKEY_LOCAL_MACHINE\\";
    const QString SP = M + "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile";
    const QString GC = U + "System\\GameConfigStore";
    const QString CDM = U + "Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager";
    const QString POL = M + "SOFTWARE\\Policies\\Microsoft\\Windows\\";
    QList<Tweak> v;
    auto add = [&](const Tw& x) { v.append(x.t); };

    // ---------------- FPS и производительность ----------------
    add(Tw("game_mode", "fps", Risk::Low, "Игровой режим Windows",
           "Включает Game Mode: Windows отдаёт запущенной игре больше ресурсов и не ставит в этот момент обновления драйверов.",
           "Небольшой, но безопасный плюс к стабильности. Прирост FPS обычно 0–3%.",
           "В современных сборках Windows он уже включён по умолчанию.")
        .D(U + "Software\\Microsoft\\GameBar", "AutoGameModeEnabled", 1)
        .D(U + "Software\\Microsoft\\GameBar", "AllowAutoGameMode", 1));
    add(Tw("game_dvr", "fps", Risk::Low, "Отключить фоновую запись игр (Game DVR)",
           "Выключает фоновую запись клипов Xbox Game Bar и связанный с ней захват экрана.",
           "Убирает небольшую фоновую нагрузку. Заметно, только если запись раньше была включена.",
           "Запись клипов средствами Windows и Win+G перестанут работать.")
        .D(GC, "GameDVR_Enabled", 0)
        .D(U + "Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR", "AppCaptureEnabled", 0)
        .D(POL + "GameDVR", "AllowGameDVR", 0));
    add(Tw("visual_light", "fps", Risk::Low, "Облегчённое оформление Windows",
           "Отключает прозрачность, анимацию панели задач и анимацию сворачивания окон.",
           "Интерфейс отзывчивее, чуть меньше нагрузки на GPU. На FPS в играх почти не влияет.",
           "Часть изменений применится после перезахода в систему.")
        .D(U + "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", "EnableTransparency", 0)
        .D(U + "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", "TaskbarAnimations", 0)
        .S(U + "Control Panel\\Desktop\\WindowMetrics", "MinAnimate", "0"));
    add(Tw("mmcss", "fps", Risk::Low, "Приоритет игровых задач (MMCSS)",
           "Повышает приоритет задач категории Games в планировщике мультимедиа и убирает резерв процессора для фоновых мультимедиа-задач.",
           "Эффект на современных Windows мал и зависит от игры. Вреда не доказано.",
           "Один из самых часто упоминаемых, но слабо измеримых твиков.")
        .D(SP, "SystemResponsiveness", 0)
        .D(SP + "\\Tasks\\Games", "GPU Priority", 8)
        .D(SP + "\\Tasks\\Games", "Priority", 6)
        .S(SP + "\\Tasks\\Games", "Scheduling Category", "High")
        .S(SP + "\\Tasks\\Games", "SFIO Priority", "High"));
    add(Tw("bg_apps", "fps", Risk::Medium, "Запретить приложениям Microsoft Store работать в фоне",
           "Включает политику, которая не даёт UWP-приложениям (почта, погода, новости и др.) работать в фоне.",
           "Меньше фоновых процессов и сетевой активности.",
           "Уведомления и синхронизация таких приложений в фоне приходить перестанут.")
        .D(POL + "AppPrivacy", "LetAppsRunInBackground", 2)
        .D(U + "Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications", "GlobalUserDisabled", 1));
    add(Tw("svc_sysmain", "fps", Risk::Medium, "Отключить SysMain (Superfetch)",
           "Останавливает службу, которая заранее подгружает часто используемые программы в память.",
           "На SSD разницы почти нет, немного освобождается RAM и диск. На жёстком диске запуск программ может замедлиться.",
           "Если игры стоят на HDD, лучше не включать.")
        .svc({"SysMain"}));
    add(Tw("svc_wsearch", "fps", Risk::Medium, "Отключить индексацию поиска Windows",
           "Отключает службу фоновой индексации файлов.",
           "Меньше нагрузки на диск и процессор в фоне. Поиск в меню Пуск и в проводнике станет медленнее.")
        .svc({"WSearch"}));

    // ---------------- Сеть и пинг ----------------
    add(Tw("nagle", "net", Risk::Low, "Отключить алгоритм Нейгла (TCP)",
           "Устанавливает TcpAckFrequency=1 и TCPNoDelay=1 для активных адаптеров: пакеты уходят сразу, а не копятся.",
           "Может снизить задержку в играх на TCP (MMO и часть онлайн-игр). Большинство шутеров работают по UDP, там эффекта нет.",
           "Применяется к новым соединениям. Для надёжности переподключи сеть или перезагрузи ПК.")
        .custom("nagle"));
    add(Tw("net_throttle", "net", Risk::Low, "Снять сетевое ограничение мультимедиа",
           "Отключает ограничение скорости пакетов, которое Windows включает во время воспроизведения мультимедиа.",
           "Относится в основном к потоковому видео и аудио. Для игр эффект обычно не заметен.")
        .D(SP, "NetworkThrottlingIndex", 0xFFFFFFFFu));
    add(Tw("dns_cf", "net", Risk::Low, "DNS Cloudflare (1.1.1.1)",
           "Переключает DNS на 1.1.1.1 и 1.0.0.1 на активных сетевых адаптерах.",
           "Ускоряет и стабилизирует разрешение доменных имён: вход в лобби, лаунчеры, магазины. На пинг внутри матча DNS не влияет.",
           "Если провайдер использует свой DNS для собственных сервисов, часть из них может перестать открываться.")
        .custom("dns"));
    add(Tw("nic_power", "net", Risk::Medium, "Не отключать сетевую карту для экономии энергии",
           "Выключает энергосбережение адаптера (разрешение на отключение устройства, Energy-Efficient Ethernet, Green Ethernet), где драйвер это поддерживает.",
           "Может убрать редкие обрывы и всплески пинга, особенно на ноутбуках. На стационарных ПК эффект чаще всего нулевой.",
           "Сеть пропадёт на несколько секунд из-за перезапуска адаптера. Включай до запуска игры.")
        .custom("nicpower"));
    add(Tw("nic_intmod", "net", Risk::Medium, "Отключить Interrupt Moderation сетевой карты",
           "Карта сообщает процессору о каждом пакете сразу, а не пачками.",
           "Может снизить задержку на доли миллисекунды. Немного повышает нагрузку на процессор.",
           "Сеть пропадёт на несколько секунд. Эффект измеряется только специальными тестами.")
        .custom("nicint"));
    add(Tw("delivery_opt", "net", Risk::Low, "Не раздавать обновления другим ПК",
           "Windows перестаёт раздавать части обновлений другим компьютерам по интернету и локальной сети.",
           "Освобождает исходящий канал, полезно при слабой скорости отдачи. Обновления по-прежнему скачиваются с серверов Microsoft.")
        .D(POL + "DeliveryOptimization", "DODownloadMode", 0));

    // ---------------- Очистка Windows ----------------
    add(Tw("svc_rare", "debloat", Risk::Low, "Отключить редко нужные службы",
           "Останавливает службы карт, демо-режима магазина, факса и служебную службу push-сообщений.",
           "Немного меньше фоновой активности. На FPS не влияет.",
           "Если пользуешься офлайн-картами Windows, оставь выключенным.")
        .svc({"MapsBroker", "RetailDemo", "Fax", "dmwappushservice"}));
    add(Tw("svc_xbox", "debloat", Risk::Medium, "Отключить службы Xbox",
           "Останавливает службы входа в Xbox, облачных сохранений, сетевой слой Xbox и поддержку геймпадов Xbox.",
           "Меньше фоновых служб.",
           "Сломает Game Pass, вход в Xbox-игры и облачные сохранения из Microsoft Store. Не включай, если ими пользуешься.")
        .svc({"XblAuthManager", "XblGameSave", "XboxNetApiSvc", "XboxGipSvc"}));
    add(Tw("svc_spooler", "debloat", Risk::Medium, "Отключить диспетчер печати",
           "Останавливает службу печати.",
           "Меньше фоновых процессов и закрывается часть уязвимостей печати.",
           "Печать и виртуальные PDF-принтеры работать не будут.")
        .svc({"Spooler"}));
    add(Tw("widgets_off", "debloat", Risk::Low, "Отключить виджеты и ленту новостей",
           "Отключает панель виджетов Windows 11 и «Новости и интересы» Windows 10.",
           "Убирает фоновые процессы виджетов и их сетевую активность.")
        .D(M + "SOFTWARE\\Policies\\Microsoft\\Dsh", "AllowNewsAndInterests", 0));
    add(Tw("ads_tips", "debloat", Risk::Low, "Отключить рекламу и «рекомендации» Windows",
           "Выключает предложения приложений в меню Пуск, советы и автоустановку «рекомендуемых» программ.",
           "Меньше фонового трафика и мусора в меню Пуск.")
        .D(CDM, "SilentInstalledAppsEnabled", 0)
        .D(CDM, "SystemPaneSuggestionsEnabled", 0)
        .D(CDM, "SubscribedContent-338388Enabled", 0)
        .D(CDM, "SubscribedContent-338389Enabled", 0)
        .D(CDM, "SoftLandingEnabled", 0));

    // ---------------- Ввод и задержка ----------------
    add(Tw("mouse_accel", "input", Risk::Low, "Отключить ускорение мыши",
           "Указатель двигается строго пропорционально движению руки (выключает «Повышенную точность указателя»).",
           "Стабильнее прицеливание и мышечная память. FPS не меняется. Многие игры отключают ускорение сами.")
        .S(U + "Control Panel\\Mouse", "MouseSpeed", "0")
        .S(U + "Control Panel\\Mouse", "MouseThreshold1", "0")
        .S(U + "Control Panel\\Mouse", "MouseThreshold2", "0")
        .custom("mouseLive"));
    add(Tw("usb_suspend", "input", Risk::Low, "Не отключать USB-устройства для экономии энергии",
           "Отключает выборочную приостановку USB в активной схеме питания (при питании от сети).",
           "Убирает редкие «засыпания» мыши, клавиатуры и геймпада. На задержку напрямую не влияет.")
        .pw("2a737441-1930-4402-8d77-b2bebba308a3", "48e6b7a6-50f5-4782-a5d4-53bb8f07e226", 0));
    add(Tw("sticky_keys", "input", Risk::Low, "Отключить окна залипания клавиш",
           "Пятикратное нажатие Shift и удержание клавиш больше не вызывают системные окна.",
           "Игра не свернётся посреди матча из-за случайного окна.",
           "Если используешь залипание клавиш для доступности, оставь выключенным.")
        .S(U + "Control Panel\\Accessibility\\StickyKeys", "Flags", "506")
        .S(U + "Control Panel\\Accessibility\\Keyboard Response", "Flags", "122")
        .S(U + "Control Panel\\Accessibility\\ToggleKeys", "Flags", "58"));

    // ---------------- Графика и GPU ----------------
    add(Tw("hags", "gpu", Risk::Medium, "Аппаратное планирование GPU (HAGS)",
           "Видеокарта сама планирует свою очередь задач вместо Windows.",
           "Нужно для DLSS Frame Generation. В остальных играх эффект разный: у кого-то плюс, у кого-то хуже. Проверь в своей игре.",
           "Нужна перезагрузка. Работает только на поддерживаемых видеокартах и драйверах.")
        .D(M + "SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", "HwSchMode", 2)
        .need(M + "SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", "HwSchMode")
        .build(19041).reboot());
    add(Tw("windowed_opt", "gpu", Risk::Low, "Оптимизация игр в окне",
           "Включает улучшенную обработку кадров для игр в окне и в «окне без рамки» (DirectX 10/11).",
           "Может уменьшить задержку и улучшить плавность в окне без рамки. Полезно вместе с оверлеями.",
           "Влияет только на игры в окне. Windows 11 22H2 и новее.")
        .custom("windowed").build(22621));
    add(Tw("pcie_aspm", "gpu", Risk::Low, "Отключить энергосбережение PCIe",
           "Отключает снижение мощности линии PCI Express (ASPM) для видеокарты и накопителей при питании от сети.",
           "Убирает задержки «пробуждения» линии. В простое немного возрастает энергопотребление.")
        .pw("501a4d13-42af-4429-9fd1-a8218c268e20", "ee12f906-d277-404b-b6da-e5fa1a576df5", 0));

    // ---------------- Питание и система ----------------
    add(Tw("plan_ultimate", "power", Risk::Low, "Схема питания «Максимальная производительность»",
           "Активирует схему Ultimate Performance (или High Performance, если первой нет).",
           "Процессор не снижает частоту в простое: меньше просадок при резком росте нагрузки. Выше энергопотребление и нагрев.",
           "На ноутбуках от батареи заметно сократит время работы.")
        .custom("plan"));
    add(Tw("cpu_min", "power", Risk::Medium, "Минимальное состояние процессора 100%",
           "Процессор не опускает частоту ниже максимальной при питании от сети.",
           "Исключает задержки на разгон. Нагрев и энергопотребление выше.",
           "Не нужно, если уже включена схема «Максимальная производительность».")
        .pw("54533251-82be-4824-96c1-47b60b740d00", "893dee8e-2bef-41e0-89c6-b55d0929964c", 100));
    add(Tw("disk_sleep", "power", Risk::Low, "Не отключать диски по таймеру",
           "Жёсткие диски не останавливаются при простое (при питании от сети).",
           "Убирает паузу при подгрузке игры с HDD после простоя. На SSD настройка не нужна.")
        .pw("0012ee47-9041-4b5d-9b77-535fba8b1442", "6738e2c4-e8a5-4a42-b16a-e040e769756e", 0));
    add(Tw("fast_startup", "power", Risk::Low, "Отключить быстрый запуск Windows",
           "Выключение полностью завершает работу ядра, а не сохраняет его состояние (гибрид гибернации).",
           "Драйверы загружаются заново при каждом включении: меньше «залипших» состояний после долгой работы. Включение чуть дольше.")
        .D(M + "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power", "HiberbootEnabled", 0));
    add(Tw("hibernate", "power", Risk::Medium, "Отключить гибернацию",
           "Удаляет файл hiberfil.sys и отключает гибернацию.",
           "Освобождает место на диске (примерно 40% объёма RAM).",
           "Одновременно отключится быстрый запуск, а режим гибернации пропадёт из меню.")
        .custom("hibernate"));

    // ---------------- Конфиденциальность ----------------
    add(Tw("telemetry", "privacy", Risk::Low, "Минимум диагностических данных",
           "Устанавливает минимальный уровень отправки диагностических данных (на Home и Pro Windows использует «Базовый»).",
           "Меньше данных уходит в Microsoft. На производительность почти не влияет.")
        .D(POL + "DataCollection", "AllowTelemetry", 0));
    add(Tw("svc_diagtrack", "privacy", Risk::Low, "Отключить службу диагностики DiagTrack",
           "Останавливает службу «Функциональные возможности для подключённых пользователей и телеметрия».",
           "Меньше фонового трафика и записи на диск.",
           "Некоторые функции отправки отзывов Windows перестанут работать.")
        .svc({"DiagTrack"}));
    add(Tw("adid", "privacy", Risk::Low, "Отключить рекламный идентификатор",
           "Приложения перестают получать персональный рекламный идентификатор.",
           "Относится к конфиденциальности. На FPS не влияет.")
        .D(U + "Software\\Microsoft\\Windows\\CurrentVersion\\AdvertisingInfo", "Enabled", 0));
    add(Tw("activity", "privacy", Risk::Low, "Отключить журнал действий",
           "Windows перестаёт записывать и отправлять историю действий (временную шкалу).",
           "Меньше записей на диск и данных в облако.")
        .D(POL + "System", "EnableActivityFeed", 0)
        .D(POL + "System", "PublishUserActivities", 0)
        .D(POL + "System", "UploadUserActivities", 0));
    add(Tw("svc_wer", "privacy", Risk::Low, "Отключить отчёты об ошибках Windows",
           "Windows не собирает и не отправляет отчёты о сбоях программ.",
           "Меньше пауз после вылетов программ.",
           "Отправить отчёт о сбое в Microsoft будет нельзя. Журнал событий продолжит работать.")
        .svc({"WerSvc"}));

    // ---------------- Расширенные ----------------
    add(Tw("fso_off", "adv", Risk::Medium, "Отключить полноэкранные оптимизации",
           "Игры в «полноэкранном» режиме запускаются как настоящий эксклюзивный полный экран, без оптимизаций Windows.",
           "В некоторых играх убирает микрофризы и снижает задержку, в других ухудшает плавность. Проверяй на своей игре.",
           "Меняет поведение полноэкранного режима глобально. В эксклюзивном режиме не виден прицел-оверлей.")
        .D(GC, "GameDVR_FSEBehaviorMode", 2)
        .D(GC, "GameDVR_HonorUserFSEBehaviorMode", 1)
        .D(GC, "GameDVR_DXGIHonorFSEWindowsCompatible", 1)
        .D(GC, "GameDVR_EFSEFeatureFlags", 0));
    add(Tw("mpo_off", "adv", Risk::High, "Отключить Multiplane Overlay (MPO)",
           "Отключает аппаратные оверлеи оконного менеджера Windows (DWM).",
           "Помогает при мерцании экрана, чёрных кадрах и микрофризах на некоторых видеокартах NVIDIA и AMD. Если проблем нет, эффекта не будет.",
           "Включай только при реальных проблемах с картинкой. Нужна перезагрузка.")
        .D(M + "SOFTWARE\\Microsoft\\Windows\\Dwm", "OverlayTestMode", 5)
        .reboot());
    add(Tw("prio_sep", "adv", Risk::Medium, "Приоритет активного окна (планировщик)",
           "Меняет квант времени планировщика Windows: активное окно получает больше процессорного времени относительно фоновых программ.",
           "Спорный твик: на современных многоядерных процессорах разницу измерить трудно. Может помочь при сильной фоновой нагрузке.",
           "Нужна перезагрузка. Исходное значение вернётся при отключении твика.")
        .D(M + "SYSTEM\\CurrentControlSet\\Control\\PriorityControl", "Win32PrioritySeparation", 38)
        .reboot());

    // ---------------- Добавлено в v2.1.0 ----------------
    add(Tw("toast_off", "fps", Risk::Low, "Отключить всплывающие уведомления Windows",
           "Windows перестаёт показывать всплывающие уведомления поверх игр и программ.",
           "Ничто не выводит из игры и не сворачивает полноэкранный режим. Нагрузка на систему не меняется.",
           "Уведомления приложений и календаря перестанут появляться.")
        .D(U + "Software\\Microsoft\\Windows\\CurrentVersion\\PushNotifications", "ToastEnabled", 0));
    add(Tw("power_throttle", "fps", Risk::Medium, "Отключить Power Throttling",
           "Windows перестаёт принудительно снижать производительность процессов, которые считает фоновыми.",
           "Игра, которую Windows приняла за фоновую (например, на втором мониторе или в окне без рамки), не будет замедляться. В остальных случаях эффекта нет.",
           "На ноутбуках от батареи увеличит расход энергии. Нужна перезагрузка.")
        .D(M + "SYSTEM\\CurrentControlSet\\Control\\Power\\PowerThrottling", "PowerThrottlingOff", 1)
        .reboot());
    add(Tw("nic_lso", "net", Risk::Medium, "Отключить Large Send Offload сетевой карты",
           "Сетевая карта перестаёт собирать большие пакеты перед отправкой: эту работу берёт процессор.",
           "Иногда убирает микрозадержки и всплески пинга, иногда слегка снижает скорость передачи. Твик спорный, проверяй на своей сети.",
           "Сеть пропадёт на несколько секунд из-за перезапуска адаптера.")
        .custom("niclso"));
    add(Tw("browsers_bg", "debloat", Risk::Low, "Браузеры не работают в фоне",
           "Запрещает Edge и Chrome предзагружаться при старте Windows и оставаться в памяти после закрытия окна.",
           "Меньше фоновых процессов и памяти, пока играешь. Браузер открывается чуть медленнее.",
           "В браузерах появится надпись «Управляется вашей организацией»: так выглядят политики.")
        .D(M + "SOFTWARE\\Policies\\Microsoft\\Edge", "StartupBoostEnabled", 0)
        .D(M + "SOFTWARE\\Policies\\Microsoft\\Edge", "BackgroundModeEnabled", 0)
        .D(M + "SOFTWARE\\Policies\\Google\\Chrome", "BackgroundModeEnabled", 0));
    add(Tw("search_web_off", "debloat", Risk::Low, "Отключить веб-результаты в поиске Пуска",
           "Поиск в меню Пуск ищет только на компьютере и не отправляет запросы в Bing.",
           "Поиск быстрее и без лишнего сетевого обмена.",
           "Может потребоваться перезапуск проводника или выход из системы.")
        .D(U + "Software\\Policies\\Microsoft\\Windows\\Explorer", "DisableSearchBoxSuggestions", 1)
        .D(U + "Software\\Microsoft\\Windows\\CurrentVersion\\Search", "BingSearchEnabled", 0));
    add(Tw("shutdown_fast", "power", Risk::Medium, "Ускорить завершение работы",
           "Сокращает ожидание зависших служб и программ при выключении и закрытии до 2 секунд.",
           "Быстрее выключение и принудительное закрытие зависших окон. На FPS не влияет.",
           "Программа, которой нужно больше времени на сохранение данных, может закрыться раньше.")
        .S(M + "SYSTEM\\CurrentControlSet\\Control", "WaitToKillServiceTimeout", "2000")
        .S(U + "Control Panel\\Desktop", "WaitToKillAppTimeout", "2000")
        .S(U + "Control Panel\\Desktop", "HungAppTimeout", "2000"));
    add(Tw("ceip_off", "privacy", Risk::Low, "Отключить программу улучшения качества (CEIP)",
           "Windows и программы Microsoft перестают отправлять данные об использовании для программы улучшения качества.",
           "Меньше данных уходит в Microsoft. На производительность почти не влияет.")
        .D(M + "SOFTWARE\\Policies\\Microsoft\\SQMClient\\Windows", "CEIPEnable", 0));
    add(Tw("start_track", "privacy", Risk::Low, "Не отслеживать запуск программ",
           "Windows перестаёт запоминать, какие программы ты запускаешь, для списка «Часто используемые» в меню Пуск.",
           "Конфиденциальность. На FPS не влияет.")
        .D(U + "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", "Start_TrackProgs", 0));
    add(Tw("gamebar_ctrl", "fps", Risk::Low, "Не открывать Game Bar кнопкой геймпада",
           "Кнопка Xbox на геймпаде перестаёт открывать панель Xbox Game Bar поверх игры.",
           "Панель не перекрывает игру и не сворачивает её при случайном нажатии. Нагрузка не меняется.",
           "Управление геймпадом внутри самих игр работает как раньше.")
        .D(U + "Software\\Microsoft\\GameBar", "UseNexusForGameBarEnabled", 0));
    add(Tw("update_noreboot", "power", Risk::Low, "Не перезагружаться автоматически при открытых программах",
           "Windows Update не перезагружает компьютер сам, пока ты вошёл в систему. Обновления устанавливаются как обычно, а перезагрузку выбираешь ты.",
           "Установка обновлений не прервёт игру или стрим посреди сессии.",
           "Обновления безопасности не отключаются, но вступят в силу только после перезагрузки: не откладывай её надолго.")
        .D(M + "SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate\\AU", "NoAutoRebootWithLoggedOnUsers", 1));
    add(Tw("svc_tablet", "debloat", Risk::Medium, "Отключить службу сенсорной клавиатуры и пера",
           "Останавливает службу рукописного ввода и сенсорной клавиатуры.",
           "Одной фоновой службой меньше. На FPS не влияет.",
           "На устройствах с сенсорным экраном или пером экранная клавиатура и рукописный ввод перестанут работать.")
        .svc({"TabletInputService"}));
    return v;
}

// ============================ ДВИЖОК ============================
// Порядок работы с каждым твиком: проверка совместимости -> чтение исходных значений ->
// запись их в журнал на диск -> применение -> проверка результата -> при неудаче откат.
// Пути реестра, имена служб и параметры питания при откате берутся из каталога, а не из
// файла журнала: в журнале лежат только прежние значения.
class TweakEngine {
public:
    TweakEngine() : cat_(tweakCatalog()) {
        build_ = QSysInfo::kernelVersion().section('.', 2, 2).toInt();
        file_ = Optimizer::stateDir() + "/tweaks.json";
        load();
    }

    const QList<Tweak>& all() const { return cat_; }
    int winBuild() const { return build_; }
    bool hasRecord(const QString& id) const { return recs_.contains(id); }

    // Движок узнаёт у временных режимов, не они ли выставили значение (тогда это не «уже было так»)
    void setModeProbe(std::function<bool(const QString&, const QString&)> reg, std::function<bool()> power) {
        regProbe_ = std::move(reg);
        powerProbe_ = std::move(power);
    }
    bool modeOwned(const Tweak& t) const {
        if (!regProbe_) return false;
        for (const RegOp& o : t.regs) if (regProbe_(o.path, o.name)) return true;
        if (t.custom == "nagle" &&
            regProbe_("HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\", "TcpAckFrequency")) return true;
        if (t.custom == "plan" && powerProbe_ && powerProbe_()) return true;
        return false;
    }
    bool rebootPending(const QString& id) const { return reboot_.contains(id); }

    TStatus status(const Tweak& t) const {
        if (unavailable(t)) return TStatus::Unavailable;
        return isOn(t) ? TStatus::On : TStatus::Off;
    }

    QString compat(const Tweak& t) const {
        if (t.minBuild >= 22621) return "Windows 11 22H2 и новее";
        if (t.minBuild >= 22000) return "Только Windows 11";
        if (t.minBuild >= 19041) return "Windows 10 2004+ / Windows 11";
        return "Windows 10 / Windows 11";
    }

    // Возвращает пустую строку при успехе, иначе текст ошибки
    QString apply(const Tweak& t) {
        if (!isElevated()) return "Нужны права администратора.";
        if (unavailable(t)) return "Недоступно на этом устройстве.";
        if (isOn(t)) return QString();

        QJsonObject rec;
        QJsonArray ra, sa, pa;
        for (const RegOp& o : t.regs) {
            QVariant v;
            const bool had = regGet(o.path, o.name, v);
            QJsonObject j;
            j["had"] = had;
            if (had) {
                if (o.sz) j["old"] = v.toString(); else j["old"] = qint64(v.toLongLong());
            }
            ra.append(j);
        }
        for (const QString& n : t.services) {
            const bool ex = svcExists(n);
            QJsonObject j;
            j["mode"] = ex ? svcMode(n) : QString();
            j["run"] = ex && svcRunning(n);
            sa.append(j);
        }
        for (const PowerOp& p : t.power) pa.append(double(powerAc(p.sub, p.set)));
        rec["regs"] = ra; rec["svc"] = sa; rec["pw"] = pa;
        recs_[t.id] = rec;
        save();  // журнал пишется ДО изменений: после сбоя всё можно откатить

        QString err;
        for (const RegOp& o : t.regs)
            if (!regSet(o)) err = "Нет доступа к реестру: " + o.name;
        for (const QString& n : t.services) {
            if (svcExists(n) && svcStart(n) != 4) {
                Optimizer::sh("sc", {"config", n, "start=", "disabled"});
                Optimizer::sh("sc", {"stop", n});
            }
        }
        for (const PowerOp& p : t.power)
            Optimizer::sh("powercfg", {"/setacvalueindex", "SCHEME_CURRENT", p.sub, p.set, QString::number(p.on)});
        if (!t.power.isEmpty()) Optimizer::sh("powercfg", {"/setactive", "SCHEME_CURRENT"});
        if (err.isEmpty()) err = customApply(t, rec);
        recs_[t.id] = rec;
        save();

        if (err.isEmpty() && !isOn(t)) err = "Проверка не пройдена: значение не изменилось.";
        if (!err.isEmpty()) {
            revertInternal(t);
            return err;
        }
        if (t.custom == "mouseLive") mouseLive();
        if (t.reboot) reboot_.insert(t.id);
        return QString();
    }

    QString revert(const Tweak& t) {
        if (!isElevated()) return "Нужны права администратора.";
        if (!recs_.contains(t.id))
            return "Исходное значение не сохранено: настройка была включена ещё до 2RX Optimizer, откатывать нечего.";
        revertInternal(t);
        if (t.custom == "mouseLive") mouseLive();
        if (t.reboot) reboot_.insert(t.id);
        if (isOn(t)) return "Не удалось вернуть исходное состояние.";
        return QString();
    }

    // Точка восстановления Windows (нужна включённая защита системы; Windows создаёт не чаще раза в сутки)
    bool createRestorePoint() {
        QString out;
        Optimizer::sh("powershell", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-Command",
            "try{Checkpoint-Computer -Description '2RX Optimizer' -RestorePointType MODIFY_SETTINGS -ErrorAction Stop;'OK'}catch{'FAIL'}"}, &out);
        return out.contains("OK");
    }

    // Разовые действия
    void flushDns() { Optimizer::sh("ipconfig", {"/flushdns"}); }
    // Удаляет только файлы старше суток в папках временных файлов; символические ссылки не обходятся
    qint64 cleanTemp() {
        qint64 freed = 0;
        QStringList dirs = {QDir::tempPath(), qEnvironmentVariable("SystemRoot", "C:\\Windows") + "\\Temp"};
        const QDateTime limit = QDateTime::currentDateTime().addDays(-1);
        for (const QString& d : dirs) {
            QDirIterator it(d, QDir::Files | QDir::NoSymLinks | QDir::Hidden, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                it.next();
                const QFileInfo fi = it.fileInfo();
                if (fi.lastModified() > limit) continue;
                const qint64 sz = fi.size();
                if (QFile::remove(fi.absoluteFilePath())) freed += sz;
            }
        }
        return freed;
    }

private:
    // ---------- реестр ----------
    static bool regGet(const QString& path, const QString& name, QVariant& out) {
        QSettings s(path, QSettings::NativeFormat);
        if (!s.contains(name)) return false;
        out = s.value(name);
        return true;
    }
    static bool regExists(const QString& path, const QString& name) {
        QVariant v;
        return regGet(path, name, v);
    }
    static bool regEq(const RegOp& o) {
        QVariant v;
        if (!regGet(o.path, o.name, v)) return false;
        if (o.sz) return v.toString().compare(o.on.toString(), Qt::CaseInsensitive) == 0;
        return quint32(v.toLongLong()) == o.on.toUInt();
    }
    static bool regSet(const RegOp& o) {
        QSettings s(o.path, QSettings::NativeFormat);
        if (o.sz) s.setValue(o.name, o.on.toString());
        else s.setValue(o.name, qint32(o.on.toUInt()));  // DWORD записываем как знаковое 32-битное
        s.sync();
        return s.status() == QSettings::NoError;
    }

    // ---------- службы ----------
    static QString svcKey(const QString& n) { return "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\" + n; }
    static bool svcExists(const QString& n) { return regExists(svcKey(n), "Start"); }
    static int svcStart(const QString& n) { return QSettings(svcKey(n), QSettings::NativeFormat).value("Start").toInt(); }
    static QString svcMode(const QString& n) {
        QSettings s(svcKey(n), QSettings::NativeFormat);
        const int st = s.value("Start").toInt();
        if (st == 2) return s.value("DelayedAutostart").toInt() == 1 ? "delayed-auto" : "auto";
        if (st == 3) return "demand";
        if (st == 4) return "disabled";
        return QString();  // загрузочные и системные драйверы не трогаем
    }
    static bool svcRunning(const QString& n) {
        QString out;
        Optimizer::sh("sc", {"query", n}, &out);
        return out.contains("RUNNING");
    }

    // ---------- питание ----------
    static qint64 powerAc(const QString& sub, const QString& set) {
        QString out;
        if (Optimizer::sh("powercfg", {"/query", "SCHEME_CURRENT", sub, set}, &out) != 0) return -1;
        static const QRegularExpression re("0x[0-9a-fA-F]{8}");
        QStringList v;
        auto it = re.globalMatch(out);
        while (it.hasNext()) v << it.next().captured(0);
        if (v.size() < 2) return -1;  // предпоследнее значение — питание от сети, последнее — от батареи
        bool ok = false;
        const qint64 x = v[v.size() - 2].mid(2).toLongLong(&ok, 16);
        return ok ? x : -1;
    }
    static QString activeScheme() {
        static const QRegularExpression re("[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}");
        QString out;
        Optimizer::sh("powercfg", {"/getactivescheme"}, &out);
        return re.match(out).captured(0).toLower();
    }

    // ---------- проверки ----------
    static QStringList nagleIfaces() {
        const QString base = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\";
        static const QRegularExpression guid("^\\{[0-9A-Fa-f-]{36}\\}$");
        QSettings root(base, QSettings::NativeFormat);
        auto real = [](const QString& s) { return !s.isEmpty() && s != "0.0.0.0"; };
        QStringList r;
        for (const QString& g : root.childGroups()) {
            if (!guid.match(g).hasMatch()) continue;
            QSettings k(base + g, QSettings::NativeFormat);
            bool hasIp = real(k.value("DhcpIPAddress").toString());
            for (const QString& s : k.value("IPAddress").toStringList()) if (real(s)) hasIp = true;
            if (hasIp) r << g;
        }
        return r;
    }

    bool unavailable(const Tweak& t) const {
        if (t.minBuild && build_ < t.minBuild) return true;
        if (!t.needPath.isEmpty() && !regExists(t.needPath, t.needName)) return true;
        if (!t.services.isEmpty()) {
            bool any = false;
            for (const QString& n : t.services) if (svcExists(n)) any = true;
            if (!any) return true;
        }
        if ((t.custom == "dns" || t.custom.startsWith("nic")) && Optimizer::physical().isEmpty()) return true;
        if (t.custom == "nagle" && nagleIfaces().isEmpty()) return true;
        return false;
    }

    bool isOn(const Tweak& t) const {
        for (const RegOp& o : t.regs) if (!regEq(o)) return false;
        for (const QString& n : t.services) if (svcExists(n) && svcStart(n) != 4) return false;
        for (const PowerOp& p : t.power) if (powerAc(p.sub, p.set) != qint64(p.on)) return false;
        return customOn(t);
    }

    bool customOn(const Tweak& t) const {
        const QString& c = t.custom;
        if (c.isEmpty() || c == "mouseLive") return true;
        if (c == "plan") {
            const QString a = activeScheme();
            return a == "e9a42b02-d5df-448d-aa00-03f14749eb61" || a == "8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c" ||
                   (recs_.contains(t.id) && a == recs_[t.id].toObject()["x"].toObject()["tmp"].toString().toLower());
        }
        if (c == "hibernate") {
            QVariant v;
            return regGet("HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Power", "HibernateEnabled", v) && v.toInt() == 0;
        }
        if (c == "windowed") {
            QVariant v;
            return regGet(kDx, kDxName, v) && v.toString().contains("SwapEffectUpgradeEnable=1");
        }
        if (c == "nagle") {
            const QStringList g = nagleIfaces();
            if (g.isEmpty()) return false;
            const QString base = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\";
            for (const QString& i : g) {
                QSettings k(base + i, QSettings::NativeFormat);
                if (k.value("TcpAckFrequency").toLongLong() != 1 || k.value("TCPNoDelay").toLongLong() != 1) return false;
            }
            return true;
        }
        if (c == "dns") {
            const auto list = Optimizer::physical();
            if (list.isEmpty()) return false;
            const QString base = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\";
            for (const QNetworkInterface& i : list) {
                QString ns = QSettings(base + i.name(), QSettings::NativeFormat).value("NameServer").toString();
                ns.remove(' ');
                ns.replace(';', ',');
                if (ns != "1.1.1.1,1.0.0.1") return false;
            }
            return true;
        }
        if (c.startsWith("nic")) {
            return recs_.contains(t.id) && !recs_[t.id].toObject()["x"].toObject()["items"].toArray().isEmpty();
        }
        return true;
    }

    // ---------- особые операции ----------
    static inline const QString kDx = "HKEY_CURRENT_USER\\Software\\Microsoft\\DirectX\\UserGpuPreferences";
    static inline const QString kDxName = "DirectXUserGlobalSettings";

    static void mouseLive() {  // применить параметры мыши сразу, без перезахода
        QSettings s("HKEY_CURRENT_USER\\Control Panel\\Mouse", QSettings::NativeFormat);
        int a[3] = {s.value("MouseThreshold1", "6").toString().toInt(), s.value("MouseThreshold2", "10").toString().toInt(),
                    s.value("MouseSpeed", "1").toString().toInt()};
        SystemParametersInfoW(SPI_SETMOUSE, 0, a, SPIF_SENDCHANGE);
    }

    static int ps(const QString& cmd, QString* out = nullptr) {
        return Optimizer::sh("powershell", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-Command", cmd}, out);
    }

    QString customApply(const Tweak& t, QJsonObject& rec) {
        const QString& c = t.custom;
        QJsonObject x;
        if (c == "plan") {
            static const QRegularExpression re("[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}");
            const QString ultimate = "e9a42b02-d5df-448d-aa00-03f14749eb61", high = "8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c";
            x["old"] = activeScheme();
            QString tmp;
            auto activate = [&](const QString& base) {
                if (Optimizer::sh("powercfg", {"/setactive", base}) == 0) return true;
                QString o2;
                Optimizer::sh("powercfg", {"/duplicatescheme", base}, &o2);
                const QString g = re.match(o2).captured(0);
                if (g.isEmpty() || Optimizer::sh("powercfg", {"/setactive", g}) != 0) return false;
                tmp = g.toLower();
                return true;
            };
            if (!activate(ultimate) && !activate(high)) return "Не удалось переключить схему питания.";
            x["tmp"] = tmp;
        } else if (c == "hibernate") {
            QVariant v;
            regGet("HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Power", "HibernateEnabled", v);
            x["old"] = v.toInt();
            Optimizer::sh("powercfg", {"/h", "off"});
        } else if (c == "windowed") {
            QVariant v;
            const bool had = regGet(kDx, kDxName, v);
            const QString old = had ? v.toString() : QString();
            QString nw = old;
            static const QRegularExpression re("SwapEffectUpgradeEnable=\\d;?");
            if (re.match(nw).hasMatch()) nw.replace(re, "SwapEffectUpgradeEnable=1;");
            else nw += "SwapEffectUpgradeEnable=1;";
            x["had"] = had;
            x["old"] = old;
            QSettings s(kDx, QSettings::NativeFormat);
            s.setValue(kDxName, nw);
            s.sync();
            if (s.status() != QSettings::NoError) return "Нет доступа к реестру.";
        } else if (c == "nagle") {
            const QString base = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\";
            QJsonArray items;
            for (const QString& g : nagleIfaces()) {
                for (const char* nm : {"TcpAckFrequency", "TCPNoDelay"}) {
                    QSettings k(base + g, QSettings::NativeFormat);
                    const bool had = k.contains(nm);
                    QJsonObject j;
                    j["g"] = g; j["n"] = QString(nm); j["had"] = had; j["old"] = qint64(k.value(nm).toLongLong());
                    items.append(j);
                    k.setValue(nm, qint32(1));
                    k.sync();
                }
            }
            x["items"] = items;
        } else if (c == "dns") {
            const QString base = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\";
            QJsonArray items;
            for (const QNetworkInterface& i : Optimizer::physical()) {
                const QString old = QSettings(base + i.name(), QSettings::NativeFormat).value("NameServer").toString().trimmed();
                if (ps(QString("Set-DnsClientServerAddress -InterfaceIndex %1 -ServerAddresses ('1.1.1.1','1.0.0.1')").arg(i.index())) == 0) {
                    QJsonObject j;
                    j["idx"] = i.index(); j["old"] = old;
                    items.append(j);
                }
            }
            if (items.isEmpty()) return "Не удалось сменить DNS ни на одном адаптере.";
            x["items"] = items;
            Optimizer::sh("ipconfig", {"/flushdns"});
        } else if (c.startsWith("nic")) {
            QString keys;
            if (c == "nicint") keys = "'*InterruptModeration'";
            else if (c == "niclso") keys = "'*LsoV2IPv4','*LsoV2IPv6'";
            else keys = "'*EEE','EnableGreenEthernet'";
            const QString pm = (c != "nicpower") ? QString() :
                "$pm=Get-NetAdapterPowerManagement -Name $n;"
                "if($pm -and [string]$pm.AllowComputerToTurnOffDevice -eq 'Enabled'){$r['_pm']='1';"
                "Set-NetAdapterPowerManagement -Name $n -AllowComputerToTurnOffDevice Disabled};";
            QJsonArray items;
            for (const QNetworkInterface& i : Optimizer::physical()) {
                QString n = i.humanReadableName();
                n.replace("'", "''");
                const QString cmd = QString(
                    "$ErrorActionPreference='SilentlyContinue';$n='%1';$r=@{};"
                    "foreach($k in %2){$p=Get-NetAdapterAdvancedProperty -Name $n -RegistryKeyword $k;"
                    "if($p -and $p.RegistryValue -and $p.RegistryValue[0] -ne '0'){$r[$k]=[string]$p.RegistryValue[0];"
                    "Set-NetAdapterAdvancedProperty -Name $n -RegistryKeyword $k -RegistryValue 0 -NoRestart}};"
                    "%3if($r.Count -gt 0){Restart-NetAdapter -Name $n};$r|ConvertTo-Json -Compress").arg(n, keys, pm);
                QString out;
                ps(cmd, &out);
                const QJsonObject old = QJsonDocument::fromJson(out.trimmed().toUtf8()).object();
                if (old.isEmpty()) continue;
                QJsonObject j;
                j["name"] = i.humanReadableName(); j["old"] = old;
                items.append(j);
            }
            if (items.isEmpty()) return "Менять нечего: функция уже выключена или адаптер её не поддерживает.";
            x["items"] = items;
        }
        if (!x.isEmpty()) rec["x"] = x;
        return QString();
    }

    void customRevert(const Tweak& t, const QJsonObject& x) {
        const QString& c = t.custom;
        static const QRegularExpression guid("^[0-9a-fA-F]{8}(-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}$");
        static const QRegularExpression ifg("^\\{[0-9A-Fa-f-]{36}\\}$");
        static const QRegularExpression dnsRe("^[0-9a-fA-F.:,; ]{0,200}$");
        static const QRegularExpression digits("^[0-9]{1,5}$");
        static const QStringList nicKeys = {"*InterruptModeration", "*EEE", "EnableGreenEthernet", "*LsoV2IPv4", "*LsoV2IPv6", "_pm"};
        if (c == "plan") {
            const QString old = x["old"].toString(), tmp = x["tmp"].toString();
            if (guid.match(old).hasMatch()) Optimizer::sh("powercfg", {"/setactive", old});
            if (guid.match(tmp).hasMatch()) Optimizer::sh("powercfg", {"/delete", tmp});
        } else if (c == "hibernate") {
            if (x["old"].toInt() != 0) Optimizer::sh("powercfg", {"/h", "on"});
        } else if (c == "windowed") {
            QSettings s(kDx, QSettings::NativeFormat);
            if (x["had"].toBool()) s.setValue(kDxName, x["old"].toString()); else s.remove(kDxName);
            s.sync();
        } else if (c == "nagle") {
            const QString base = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\";
            for (const QJsonValue& v : x["items"].toArray()) {
                const QJsonObject j = v.toObject();
                const QString g = j["g"].toString(), n = j["n"].toString();
                if (!ifg.match(g).hasMatch() || (n != "TcpAckFrequency" && n != "TCPNoDelay")) continue;
                QSettings k(base + g, QSettings::NativeFormat);
                if (j["had"].toBool()) k.setValue(n, qint32(quint32(j["old"].toInteger()))); else k.remove(n);
                k.sync();
            }
        } else if (c == "dns") {
            for (const QJsonValue& v : x["items"].toArray()) {
                const QJsonObject j = v.toObject();
                const int idx = j["idx"].toInt();
                const QString old = j["old"].toString();
                if (idx <= 0 || !dnsRe.match(old).hasMatch()) continue;
                QString cmd;
                if (old.isEmpty()) {
                    cmd = QString("Set-DnsClientServerAddress -InterfaceIndex %1 -ResetServerAddresses").arg(idx);
                } else {
                    QStringList a = old.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts);
                    for (QString& s : a) s = "'" + s + "'";
                    cmd = QString("Set-DnsClientServerAddress -InterfaceIndex %1 -ServerAddresses (%2)").arg(idx).arg(a.join(","));
                }
                ps(cmd);
            }
            Optimizer::sh("ipconfig", {"/flushdns"});
        } else if (c.startsWith("nic")) {
            for (const QJsonValue& v : x["items"].toArray()) {
                const QJsonObject j = v.toObject();
                QString n = j["name"].toString();
                if (n.isEmpty()) continue;
                n.replace("'", "''");
                QString cmd = "$ErrorActionPreference='SilentlyContinue';$n='" + n + "';";
                const QJsonObject old = j["old"].toObject();
                for (const QString& k : old.keys()) {
                    if (!nicKeys.contains(k) || !digits.match(old[k].toString()).hasMatch()) continue;
                    if (k == "_pm") cmd += "Set-NetAdapterPowerManagement -Name $n -AllowComputerToTurnOffDevice Enabled;";
                    else cmd += QString("Set-NetAdapterAdvancedProperty -Name $n -RegistryKeyword '%1' -RegistryValue %2 -NoRestart;").arg(k, old[k].toString());
                }
                cmd += "Restart-NetAdapter -Name $n";
                ps(cmd);
            }
        }
    }

    void revertInternal(const Tweak& t) {
        if (!recs_.contains(t.id)) return;
        const QJsonObject rec = recs_[t.id].toObject();
        static const QStringList modes = {"auto", "delayed-auto", "demand", "disabled"};

        const QJsonArray ra = rec["regs"].toArray();
        if (ra.size() == t.regs.size()) {
            for (int i = 0; i < t.regs.size(); ++i) {
                const RegOp& o = t.regs[i];
                const QJsonObject j = ra[i].toObject();
                QSettings s(o.path, QSettings::NativeFormat);
                if (j["had"].toBool()) {
                    if (o.sz) s.setValue(o.name, j["old"].toString());
                    else s.setValue(o.name, qint32(quint32(j["old"].toInteger())));
                } else {
                    s.remove(o.name);
                }
                s.sync();
            }
        }
        const QJsonArray sa = rec["svc"].toArray();
        if (sa.size() == t.services.size()) {
            for (int i = 0; i < t.services.size(); ++i) {
                const QJsonObject j = sa[i].toObject();
                const QString mode = j["mode"].toString();
                if (!modes.contains(mode)) continue;
                Optimizer::sh("sc", {"config", t.services[i], "start=", mode});
                if (j["run"].toBool()) Optimizer::sh("sc", {"start", t.services[i]});
            }
        }
        const QJsonArray pa = rec["pw"].toArray();
        if (pa.size() == t.power.size()) {
            for (int i = 0; i < t.power.size(); ++i) {
                const qint64 old = qint64(pa[i].toDouble(-1));
                if (old >= 0)
                    Optimizer::sh("powercfg", {"/setacvalueindex", "SCHEME_CURRENT", t.power[i].sub, t.power[i].set, QString::number(old)});
            }
            if (!t.power.isEmpty()) Optimizer::sh("powercfg", {"/setactive", "SCHEME_CURRENT"});
        }
        customRevert(t, rec["x"].toObject());
        recs_.remove(t.id);
        save();
    }

    void save() {
        QFile f(file_);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(QJsonDocument(recs_).toJson());
    }
    void load() {
        QFile f(file_);
        if (f.open(QIODevice::ReadOnly)) recs_ = QJsonDocument::fromJson(f.readAll()).object();
    }

    QList<Tweak> cat_;
    int build_ = 0;
    QString file_;
    QJsonObject recs_;
    QSet<QString> reboot_;
    std::function<bool(const QString&, const QString&)> regProbe_;
    std::function<bool()> powerProbe_;
};
