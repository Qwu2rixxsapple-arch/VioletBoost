#pragma once
#include <winsock2.h>
#include <windows.h>
#include <tlhelp32.h>

#include <functional>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>

// Применяет твики и записывает, как их отменить. Журнал отката хранится на диске
// (%APPDATA%/VioletBoost/state.json), поэтому после сбоя или перезагрузки
// всё можно вернуть при следующем запуске.
class Optimizer {
public:
    using Log = std::function<void(const QString&)>;
    explicit Optimizer(Log log) : log_(std::move(log)) { load(); }

    // Запуск внешней команды без окна консоли (нужен интерфейсу для автозапуска)
    static int sh(const QString& prog, const QStringList& args, QString* out = nullptr) { return run(prog, args, out); }

    bool isOn(const QString& mode) const { return modes_.contains(mode); }
    bool hasPending() const { return !undo_.isEmpty() || !modes_.isEmpty(); }

    static QList<QPair<DWORD, QString>> procs() {
        QList<QPair<DWORD, QString>> r;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return r;
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do { r.append({pe.th32ProcessID, QString::fromWCharArray(pe.szExeFile)}); } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
        return r;
    }

    static QSet<QString> running() {
        QSet<QString> r;
        for (const auto& p : procs()) r.insert(p.second.toLower());
        return r;
    }

    // ---------------- Режим FPS ----------------
    void applyFps(const QStringList& bg, bool closeBg) {
        mode_ = "fps";
        modes_.insert(mode_);
        log_("▶ Режим FPS: включаю");
        power();
        dword("HKEY_CURRENT_USER\\System\\GameConfigStore", "GameDVR_Enabled", 0);
        dword("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR", "AppCaptureEnabled", 0);
        dword("HKEY_CURRENT_USER\\Software\\Microsoft\\GameBar", "AutoGameModeEnabled", 1);
        dword("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", "EnableTransparency", 0);
        dword(kSysProfile, "SystemResponsiveness", 0);
        services({"SysMain", "WSearch", "DiagTrack"});
        background(bg, closeBg);
        save();
        log_("✔ Режим FPS включён");
    }

    // ---------------- Режим пинга ----------------
    void applyPing(const QStringList& bg, bool closeBg) {
        mode_ = "ping";
        modes_.insert(mode_);
        log_("▶ Режим пинга: включаю");
        services({"wuauserv", "DoSvc", "BITS"});
        dword(kSysProfile, "NetworkThrottlingIndex", 0xFFFFFFFFu);
        nagle();
        dns();
        run("ipconfig", {"/flushdns"});
        log_("  • DNS-кэш очищен");
        background(bg, closeBg);
        save();
        log_("✔ Режим пинга включён (настройки TCP применятся к новым соединениям)");
    }

    // Высокий приоритет процессам игры (Realtime не используем — он вешает систему)
    void boostGame(const QStringList& exes) {
        mode_ = "game";
        QSet<QString> want;
        for (const QString& e : exes) want.insert(e.toLower());
        int n = 0;
        for (const auto& p : procs())
            if (want.contains(p.second.toLower()) && setPrio(p.first, p.second, HIGH_PRIORITY_CLASS)) ++n;
        if (n) log_(QString("  • Высокий приоритет игре (процессов: %1)").arg(n));
        else log_("  • Приоритет игры не изменён (процесс защищён античитом или не найден)");
        save();
    }

    // ---------------- Откат ----------------
    void revert(const QString& mode = QString()) {
        QJsonArray rest;
        QList<QJsonObject> todo;
        for (const QJsonValue& v : undo_) {
            QJsonObject o = v.toObject();
            if (mode.isEmpty() || o["m"].toString() == mode) todo.prepend(o);  // обратный порядок
            else rest.append(o);
        }
        if (!todo.isEmpty() || !mode.isEmpty()) log_("↩ Откатываю изменения...");
        for (const QJsonObject& o : todo) undoOne(o);
        undo_ = rest;
        if (mode.isEmpty()) modes_.clear(); else modes_.remove(mode);
        save();
        if (!todo.isEmpty()) log_("✔ Откат завершён");
    }

private:
    static inline const QString kSysProfile =
        "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile";
    static inline const QString kIfaces =
        "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\";

    static int run(const QString& prog, const QStringList& args, QString* out = nullptr) {
        QProcess p;
        p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* a) { a->flags |= CREATE_NO_WINDOW; });
        p.start(prog, args);
        if (!p.waitForFinished(25000)) { p.kill(); return -1; }
        if (out) *out = QString::fromLocal8Bit(p.readAllStandardOutput());
        return p.exitCode();
    }
    static int ps(const QString& cmd) {
        return run("powershell", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-Command", cmd});
    }

    void push(QJsonObject o) { o["m"] = mode_; undo_.append(o); }

    // --- электропитание ---
    void power() {
        static const QRegularExpression re("[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}");
        const QString high = "8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c";
        QString out;
        run("powercfg", {"/getactivescheme"}, &out);
        QString old = re.match(out).captured(0);
        if (old.isEmpty() || old.compare(high, Qt::CaseInsensitive) == 0) {
            log_("  • Схема питания: уже максимальная производительность");
            return;
        }
        QString tmp;
        if (run("powercfg", {"/setactive", high}) != 0) {  // на части ПК схемы нет — создаём копию
            QString o2;
            run("powercfg", {"/duplicatescheme", high}, &o2);
            tmp = re.match(o2).captured(0);
            if (tmp.isEmpty() || run("powercfg", {"/setactive", tmp}) != 0) {
                log_("  ✖ Не удалось переключить схему питания");
                return;
            }
        }
        push({{"t", "power"}, {"old", old}, {"tmp", tmp}});
        log_("  • Схема питания: максимальная производительность");
    }

    // --- службы ---
    void services(const QStringList& names) {
        for (const QString& n : names) {
            QString out;
            run("sc", {"query", n}, &out);
            if (!out.contains("RUNNING")) continue;
            if (run("sc", {"stop", n}) == 0) {
                push({{"t", "svc"}, {"name", n}});
                log_("  • Остановлена служба " + n);
            } else {
                log_("  ✖ Не удалось остановить службу " + n);
            }
        }
    }

    // --- реестр (DWORD) ---
    void dword(const QString& path, const QString& name, quint32 val) {
        QSettings s(path, QSettings::NativeFormat);
        bool had = s.contains(name);
        qint64 old = had ? s.value(name).toLongLong() : 0;
        if (had && quint32(old) == val) return;
        s.setValue(name, val);
        s.sync();
        if (s.status() != QSettings::NoError) { log_("  ✖ Нет доступа к реестру: " + name); return; }
        push({{"t", "reg"}, {"path", path}, {"name", name}, {"had", had}, {"old", old}});
        log_("  • Реестр: " + name + " = " + QString::number(val));
    }

    // --- алгоритм Нейгла (TcpAckFrequency/TCPNoDelay) на активных адаптерах ---
    void nagle() {
        QSettings root(kIfaces, QSettings::NativeFormat);
        auto real = [](const QString& s) { return !s.isEmpty() && s != "0.0.0.0"; };
        int n = 0;
        for (const QString& g : root.childGroups()) {
            QSettings k(kIfaces + g, QSettings::NativeFormat);
            bool hasIp = real(k.value("DhcpIPAddress").toString());
            for (const QString& s : k.value("IPAddress").toStringList()) if (real(s)) hasIp = true;
            if (!hasIp) continue;
            dword(kIfaces + g, "TcpAckFrequency", 1);
            dword(kIfaces + g, "TCPNoDelay", 1);
            ++n;
        }
        log_(QString("  • Отключён алгоритм Нейгла (адаптеров: %1)").arg(n));
    }

    // --- быстрый DNS (Cloudflare) на физических адаптерах ---
    void dns() {
        static const QStringList skip = {"vethernet", "vmware", "virtualbox", "hyper-v", "loopback", "bluetooth"};
        for (const QNetworkInterface& i : QNetworkInterface::allInterfaces()) {
            auto f = i.flags();
            if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning) || (f & QNetworkInterface::IsLoopBack)) continue;
            if (i.type() != QNetworkInterface::Ethernet && i.type() != QNetworkInterface::Wifi) continue;
            QString human = i.humanReadableName().toLower();
            bool bad = false;
            for (const QString& s : skip) if (human.contains(s)) bad = true;
            bool v4 = false;
            for (const auto& e : i.addressEntries()) if (e.ip().protocol() == QAbstractSocket::IPv4Protocol) v4 = true;
            if (bad || !v4) continue;

            QString old = QSettings(kIfaces + i.name(), QSettings::NativeFormat).value("NameServer").toString().trimmed();
            QString cmd = QString("Set-DnsClientServerAddress -InterfaceIndex %1 -ServerAddresses ('1.1.1.1','1.0.0.1')").arg(i.index());
            if (ps(cmd) == 0) {
                push({{"t", "dns"}, {"idx", i.index()}, {"old", old}});
                log_("  • DNS 1.1.1.1 на адаптере " + i.humanReadableName());
            } else {
                log_("  ✖ Не удалось сменить DNS на " + i.humanReadableName());
            }
        }
    }

    // --- приоритеты / закрытие фоновых программ ---
    bool setPrio(DWORD pid, const QString& exe, DWORD cls) {
        HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!h) return false;
        DWORD old = GetPriorityClass(h);
        bool ok = old && old != cls && SetPriorityClass(h, cls);
        CloseHandle(h);
        if (ok) push({{"t", "prio"}, {"pid", int(pid)}, {"exe", exe}, {"old", int(old)}});
        return ok;
    }

    void background(const QStringList& list, bool closeThem) {
        QSet<QString> want;
        for (const QString& s : list) if (!s.trimmed().isEmpty()) want.insert(s.trimmed().toLower());
        int n = 0;
        for (const auto& p : procs()) {
            if (!want.contains(p.second.toLower())) continue;
            if (closeThem) {
                HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, p.first);
                if (h) { if (TerminateProcess(h, 0)) ++n; CloseHandle(h); }
            } else if (setPrio(p.first, p.second, BELOW_NORMAL_PRIORITY_CLASS)) {
                ++n;
            }
        }
        if (n) log_(QString(closeThem ? "  • Закрыто фоновых процессов: %1 (не восстанавливаются)"
                                      : "  • Понижен приоритет фоновых процессов: %1").arg(n));
    }

    // --- отмена одной записи ---
    void undoOne(const QJsonObject& r) {
        const QString t = r["t"].toString();
        if (t == "power") {
            run("powercfg", {"/setactive", r["old"].toString()});
            if (!r["tmp"].toString().isEmpty()) run("powercfg", {"/delete", r["tmp"].toString()});
            log_("  • Схема питания возвращена");
        } else if (t == "svc") {
            run("sc", {"start", r["name"].toString()});
            log_("  • Запущена служба " + r["name"].toString());
        } else if (t == "reg") {
            QSettings s(r["path"].toString(), QSettings::NativeFormat);
            if (r["had"].toBool()) s.setValue(r["name"].toString(), quint32(r["old"].toInteger()));
            else s.remove(r["name"].toString());
            s.sync();
            log_("  • Реестр восстановлен: " + r["name"].toString());
        } else if (t == "dns") {
            QString old = r["old"].toString();
            int idx = r["idx"].toInt();
            QString cmd;
            if (old.isEmpty()) {
                cmd = QString("Set-DnsClientServerAddress -InterfaceIndex %1 -ResetServerAddresses").arg(idx);
            } else {
                QStringList a = old.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts);
                for (QString& x : a) x = "'" + x + "'";
                cmd = QString("Set-DnsClientServerAddress -InterfaceIndex %1 -ServerAddresses (%2)").arg(idx).arg(a.join(","));
            }
            ps(cmd);
            run("ipconfig", {"/flushdns"});
            log_("  • DNS возвращён");
        } else if (t == "prio") {
            DWORD pid = DWORD(r["pid"].toInt());
            for (const auto& p : procs()) {   // проверяем, что PID не переиспользован другим процессом
                if (p.first == pid && p.second.compare(r["exe"].toString(), Qt::CaseInsensitive) == 0) {
                    HANDLE h = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
                    if (h) { SetPriorityClass(h, DWORD(r["old"].toInt())); CloseHandle(h); }
                    break;
                }
            }
        }
    }

    // --- хранение журнала отката ---
    QString stateFile() const {
        QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dir);
        return dir + "/state.json";
    }
    void save() {
        QJsonObject o;
        o["undo"] = undo_;
        o["modes"] = QJsonArray::fromStringList(QStringList(modes_.begin(), modes_.end()));
        QFile f(stateFile());
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(QJsonDocument(o).toJson());
    }
    void load() {
        QFile f(stateFile());
        if (!f.open(QIODevice::ReadOnly)) return;
        QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        undo_ = o["undo"].toArray();
        for (const QJsonValue& v : o["modes"].toArray()) modes_.insert(v.toString());
    }

    Log log_;
    QJsonArray undo_;
    QSet<QString> modes_;
    QString mode_;
};
