#pragma once
#include <winsock2.h>
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>

#include <functional>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>

// Запущена ли программа с правами администратора
inline bool isElevated() {
    HANDLE t = nullptr;
    bool r = false;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) {
        TOKEN_ELEVATION e{};
        DWORD n = sizeof(e);
        if (GetTokenInformation(t, TokenElevation, &e, sizeof(e), &n)) r = e.TokenIsElevated != 0;
        CloseHandle(t);
    }
    return r;
}

// Применяет твики и записывает, как их отменить. Журнал отката хранится на диске,
// поэтому после сбоя или перезагрузки всё можно вернуть при следующем запуске.
class Optimizer {
public:
    using Log = std::function<void(const QString&)>;

    struct Options {
        QStringList bg;         // фоновые программы
        bool closeBg = false;   // закрывать, а не понижать приоритет
        bool deepNic = false;   // глубокая настройка сетевой карты (сеть пропадёт на пару секунд)
    };

    explicit Optimizer(Log log) : log_(std::move(log)) {
        stateFile_ = pickStateFile();
        load();
    }

    // Запуск системной утилиты без окна консоли
    static int sh(const QString& prog, const QStringList& args, QString* out = nullptr) { return run(prog, args, out); }

    // Для Tweaks Center
    static QList<QNetworkInterface> physical() { return physicalIfaces(); }
    static QString stateDir() { return QFileInfo(pickStateFile()).absolutePath(); }

    // Менял ли временный режим это значение реестра (для пометок в Tweaks Center)
    bool touchesReg(const QString& path, const QString& name) const {
        for (const QJsonValue& v : undo_) {
            const QJsonObject o = v.toObject();
            const QString t = o["t"].toString();
            if ((t == "reg" || t == "regs") && o["name"].toString() == name && o["path"].toString().startsWith(path)) return true;
        }
        return false;
    }
    bool touchesPower() const {
        for (const QJsonValue& v : undo_)
            if (v.toObject()["t"].toString() == "power") return true;
        return false;
    }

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
    void applyFps(const Options& o) {
        begin("fps");
        log_("▶ Режим FPS: включаю");
        power();
        dword("HKEY_CURRENT_USER\\System\\GameConfigStore", "GameDVR_Enabled", 0);
        dword("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR", "AppCaptureEnabled", 0);
        dword("HKEY_CURRENT_USER\\Software\\Microsoft\\GameBar", "AutoGameModeEnabled", 1);
        dword("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", "EnableTransparency", 0);
        dword("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\PushNotifications", "ToastEnabled", 0);
        dword(kSysProfile, "SystemResponsiveness", 0);
        dword(kGames, "GPU Priority", 8);
        dword(kGames, "Priority", 6);
        strv(kGames, "Scheduling Category", "High");
        strv(kGames, "SFIO Priority", "High");
        mouseAccel();
        services({"SysMain", "WSearch", "DiagTrack", "MapsBroker", "WerSvc", "dmwappushservice"});
        background(o);
        save();
        log_("✔ Режим FPS включён");
    }

    // ---------------- Режим пинга ----------------
    void applyPing(const Options& o) {
        begin("ping");
        log_("▶ Режим пинга: включаю");
        services({"wuauserv", "DoSvc", "BITS", "UsoSvc"});
        dword(kSysProfile, "NetworkThrottlingIndex", 0xFFFFFFFFu);
        nagle();
        dns();
        run("ipconfig", {"/flushdns"});
        log_("  • DNS-кэш очищен");
        if (o.deepNic) deepNic();
        background(o);
        save();
        log_("✔ Режим пинга включён (настройки TCP применяются к новым соединениям)");
    }

    // Высокий приоритет процессам игры + пометка трафика (QoS DSCP 46)
    void boostGame(const QStringList& exes) {
        mode_ = "game";
        QSet<QString> want;
        for (const QString& e : exes) want.insert(e.toLower());
        int n = 0;
        for (const auto& p : procs())
            if (want.contains(p.second.toLower()) && setPrio(p.first, p.second, HIGH_PRIORITY_CLASS)) ++n;
        if (n) log_(QString("  • Высокий приоритет игре (процессов: %1)").arg(n));
        else log_("  • Приоритет игры не изменён (процесс защищён античитом или не найден)");

        QStringList cmds, names;
        for (const QString& e : exes) {
            QString nm = "VB_" + e;
            nm.replace(QRegularExpression("[^A-Za-z0-9_.-]"), "_");
            QString ee = e;
            ee.replace("'", "''");
            cmds << QString("New-NetQosPolicy -Name '%1' -AppPathNameMatchCondition '%2' -DSCPAction 46 -NetworkProfile All").arg(nm, ee);
            names << nm;
        }
        if (!cmds.isEmpty() && ps(cmds.join(";")) == 0) {
            for (const QString& nm : names) push({{"t", "qos"}, {"name", nm}});
            log_("  • QoS: трафик игры помечен как приоритетный (роутер может это учитывать)");
        }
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
    static inline const QString kGames = kSysProfile + "\\Tasks\\Games";
    static inline const QString kIfaces =
        "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\";

    void begin(const QString& m) { mode_ = m; modes_.insert(m); }

    // Системные утилиты запускаем по полному пути (защита от подмены через PATH)
    static QString exePath(const QString& p) {
        const QString sys = qEnvironmentVariable("SystemRoot", "C:\\Windows") + "\\System32\\";
        if (p == "powershell") return sys + "WindowsPowerShell\\v1.0\\powershell.exe";
        return sys + p + ".exe";
    }
    static int run(const QString& prog, const QStringList& args, QString* out = nullptr) {
        QProcess p;
        p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* a) { a->flags |= CREATE_NO_WINDOW; });
        p.start(exePath(prog), args);
        if (!p.waitForFinished(30000)) { p.kill(); return -1; }
        if (out) *out = QString::fromLocal8Bit(p.readAllStandardOutput());
        return p.exitCode();
    }
    static int ps(const QString& cmd, QString* out = nullptr) {
        return run("powershell", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-Command", cmd}, out);
    }

    void push(QJsonObject o) { o["m"] = mode_; undo_.append(o); }

    // --- электропитание: Ultimate Performance, иначе High Performance ---
    void power() {
        static const QRegularExpression re("[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}");
        const QString ultimate = "e9a42b02-d5df-448d-aa00-03f14749eb61";
        const QString high = "8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c";
        QString out;
        run("powercfg", {"/getactivescheme"}, &out);
        const QString old = re.match(out).captured(0);
        if (old.isEmpty() || old.compare(ultimate, Qt::CaseInsensitive) == 0 || old.compare(high, Qt::CaseInsensitive) == 0) {
            log_("  • Схема питания: уже максимальная производительность");
            return;
        }
        QString tmp;
        auto activate = [&](const QString& base) {
            if (run("powercfg", {"/setactive", base}) == 0) return true;
            QString o2;
            run("powercfg", {"/duplicatescheme", base}, &o2);
            QString g = re.match(o2).captured(0);
            if (g.isEmpty() || run("powercfg", {"/setactive", g}) != 0) return false;
            tmp = g;
            return true;
        };
        QString used = "Ultimate Performance";
        if (!activate(ultimate)) {
            used = "High Performance";
            if (!activate(high)) { log_("  ✖ Не удалось переключить схему питания"); return; }
        }
        push({{"t", "power"}, {"old", old}, {"tmp", tmp}});
        log_("  • Схема питания: " + used);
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
                log_("  • Служба " + n + " защищена системой — пропускаю");
            }
        }
    }

    // --- реестр ---
    void dword(const QString& path, const QString& name, quint32 val) {
        QSettings s(path, QSettings::NativeFormat);
        bool had = s.contains(name);
        qint64 old = had ? s.value(name).toLongLong() : 0;
        if (had && quint32(old) == val) return;
        s.setValue(name, qint32(val));  // DWORD пишем как знаковое 32-битное
        s.sync();
        if (s.status() != QSettings::NoError) { log_("  ✖ Нет доступа к реестру: " + name); return; }
        push({{"t", "reg"}, {"path", path}, {"name", name}, {"had", had}, {"old", old}});
        log_("  • Реестр: " + name + " = " + QString::number(val));
    }
    void strv(const QString& path, const QString& name, const QString& val) {
        QSettings s(path, QSettings::NativeFormat);
        bool had = s.contains(name);
        QString old = had ? s.value(name).toString() : QString();
        if (had && old == val) return;
        s.setValue(name, val);
        s.sync();
        if (s.status() != QSettings::NoError) { log_("  ✖ Нет доступа к реестру: " + name); return; }
        push({{"t", "regs"}, {"path", path}, {"name", name}, {"had", had}, {"old", old}});
        log_("  • Реестр: " + name + " = " + val);
    }

    // --- отключение ускорения мыши (на время сессии, в реестр не пишется) ---
    void mouseAccel() {
        int old[3] = {0, 0, 0};
        if (!SystemParametersInfoW(SPI_GETMOUSE, 0, old, 0) || old[2] == 0) return;
        int off[3] = {0, 0, 0};
        if (SystemParametersInfoW(SPI_SETMOUSE, 0, off, SPIF_SENDCHANGE)) {
            push({{"t", "mouse"}, {"a", old[0]}, {"b", old[1]}, {"c", old[2]}});
            log_("  • Ускорение мыши отключено (точность указателя)");
        }
    }

    // --- физические сетевые адаптеры ---
    static QList<QNetworkInterface> physicalIfaces() {
        static const QStringList skip = {"vethernet", "vmware", "virtualbox", "hyper-v", "loopback", "bluetooth"};
        QList<QNetworkInterface> r;
        for (const QNetworkInterface& i : QNetworkInterface::allInterfaces()) {
            auto f = i.flags();
            if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning) || (f & QNetworkInterface::IsLoopBack)) continue;
            if (i.type() != QNetworkInterface::Ethernet && i.type() != QNetworkInterface::Wifi) continue;
            const QString human = i.humanReadableName().toLower();
            bool bad = false;
            for (const QString& s : skip) if (human.contains(s)) bad = true;
            bool v4 = false;
            for (const auto& e : i.addressEntries()) if (e.ip().protocol() == QAbstractSocket::IPv4Protocol) v4 = true;
            if (!bad && v4) r << i;
        }
        return r;
    }

    // --- алгоритм Нейгла ---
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

    // --- быстрый DNS (Cloudflare) ---
    void dns() {
        for (const QNetworkInterface& i : physicalIfaces()) {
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

    // --- глубокая настройка сетевой карты: без модерации прерываний и энергосбережения ---
    void deepNic() {
        for (const QNetworkInterface& i : physicalIfaces()) {
            QString n = i.humanReadableName();
            n.replace("'", "''");
            QString cmd = QString(
                "$ErrorActionPreference='SilentlyContinue';$n='%1';$r=@{};"
                "foreach($k in '*InterruptModeration','*EEE','EnableGreenEthernet'){"
                "$p=Get-NetAdapterAdvancedProperty -Name $n -RegistryKeyword $k;"
                "if($p -and $p.RegistryValue -and $p.RegistryValue[0] -ne '0'){$r[$k]=[string]$p.RegistryValue[0];"
                "Set-NetAdapterAdvancedProperty -Name $n -RegistryKeyword $k -RegistryValue 0 -NoRestart}};"
                "$pm=Get-NetAdapterPowerManagement -Name $n;"
                "if($pm -and [string]$pm.AllowComputerToTurnOffDevice -eq 'Enabled'){$r['_pm']='1';"
                "Set-NetAdapterPowerManagement -Name $n -AllowComputerToTurnOffDevice Disabled};"
                "if($r.Count -gt 0){Restart-NetAdapter -Name $n};$r|ConvertTo-Json -Compress").arg(n);
            QString out;
            ps(cmd, &out);
            QJsonObject old = QJsonDocument::fromJson(out.trimmed().toUtf8()).object();
            if (old.isEmpty()) {
                log_("  • Сетевая карта " + i.humanReadableName() + ": менять нечего");
            } else {
                push({{"t", "nic"}, {"name", i.humanReadableName()}, {"old", old}});
                log_("  • Сетевая карта " + i.humanReadableName() + ": энергосбережение и модерация прерываний выключены");
            }
        }
    }

    // --- приоритеты / закрытие / сброс памяти фоновых программ ---
    bool setPrio(DWORD pid, const QString& exe, DWORD cls) {
        HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!h) return false;
        DWORD old = GetPriorityClass(h);
        bool ok = old && old != cls && SetPriorityClass(h, cls);
        CloseHandle(h);
        if (ok) push({{"t", "prio"}, {"pid", int(pid)}, {"exe", exe}, {"old", int(old)}});
        return ok;
    }

    void background(const Options& o) {
        QSet<QString> want;
        for (const QString& s : o.bg) if (!s.trimmed().isEmpty()) want.insert(s.trimmed().toLower());
        int n = 0;
        for (const auto& p : procs()) {
            if (!want.contains(p.second.toLower())) continue;
            if (o.closeBg) {
                HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, p.first);
                if (h) { if (TerminateProcess(h, 0)) ++n; CloseHandle(h); }
            } else if (setPrio(p.first, p.second, BELOW_NORMAL_PRIORITY_CLASS)) {
                ++n;
                HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_SET_QUOTA, FALSE, p.first);
                if (h) { EmptyWorkingSet(h); CloseHandle(h); }  // вернуть память системе
            }
        }
        if (n) log_(QString(o.closeBg ? "  • Закрыто фоновых процессов: %1 (не восстанавливаются)"
                                      : "  • Фоновые процессы: %1 (приоритет понижен, память освобождена)").arg(n));
    }

    // --- проверка записей журнала: выполняем только то, что могли записать мы сами ---
    static bool valid(const QJsonObject& r) {
        static const QRegularExpression guid("^[0-9a-fA-F]{8}(-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}$");
        static const QRegularExpression ident("^[A-Za-z0-9_.-]{1,80}$");
        static const QRegularExpression regName("^[A-Za-z0-9_ *.-]{1,64}$");
        static const QRegularExpression dnsRe("^[0-9a-fA-F.:,; ]{0,200}$");
        static const QRegularExpression exeRe("^[^\\\\/:*?\"<>|]{1,128}$");
        static const QRegularExpression digits("^[0-9]{1,5}$");
        static const QStringList okPrefix = {
            "HKEY_CURRENT_USER\\System\\GameConfigStore",
            "HKEY_CURRENT_USER\\Software\\Microsoft\\",
            "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile",
            "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\"};
        static const QStringList nicKeys = {"*InterruptModeration", "*EEE", "EnableGreenEthernet", "_pm"};
        const QString t = r["t"].toString();
        if (t == "power") return guid.match(r["old"].toString()).hasMatch() && (r["tmp"].toString().isEmpty() || guid.match(r["tmp"].toString()).hasMatch());
        if (t == "svc" || t == "qos") return ident.match(r["name"].toString()).hasMatch();
        if (t == "reg" || t == "regs") {
            const QString p = r["path"].toString();
            bool ok = !p.contains("..") && regName.match(r["name"].toString()).hasMatch();
            bool pre = false;
            for (const QString& x : okPrefix) if (p.startsWith(x)) pre = true;
            return ok && pre;
        }
        if (t == "dns") return r["idx"].toInt() > 0 && dnsRe.match(r["old"].toString()).hasMatch();
        if (t == "prio") return r["pid"].toInt() > 0 && exeRe.match(r["exe"].toString()).hasMatch();
        if (t == "mouse") return true;
        if (t == "nic") {
            QJsonObject o = r["old"].toObject();
            for (const QString& k : o.keys()) if (!nicKeys.contains(k) || !digits.match(o[k].toString()).hasMatch()) return false;
            return !r["name"].toString().isEmpty();
        }
        return false;
    }

    // --- отмена одной записи ---
    void undoOne(const QJsonObject& r) {
        if (!valid(r)) return;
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
            if (r["had"].toBool()) s.setValue(r["name"].toString(), qint32(quint32(r["old"].toInteger())));
            else s.remove(r["name"].toString());
            s.sync();
            log_("  • Реестр восстановлен: " + r["name"].toString());
        } else if (t == "regs") {
            QSettings s(r["path"].toString(), QSettings::NativeFormat);
            if (r["had"].toBool()) s.setValue(r["name"].toString(), r["old"].toString());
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
            for (const auto& p : procs()) {  // PID мог достаться другому процессу — сверяем имя
                if (p.first == pid && p.second.compare(r["exe"].toString(), Qt::CaseInsensitive) == 0) {
                    HANDLE h = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
                    if (h) { SetPriorityClass(h, DWORD(r["old"].toInt())); CloseHandle(h); }
                    break;
                }
            }
        } else if (t == "mouse") {
            int a[3] = {r["a"].toInt(), r["b"].toInt(), r["c"].toInt()};
            SystemParametersInfoW(SPI_SETMOUSE, 0, a, SPIF_SENDCHANGE);
            log_("  • Ускорение мыши возвращено");
        } else if (t == "nic") {
            QString n = r["name"].toString();
            n.replace("'", "''");
            QString cmd = "$ErrorActionPreference='SilentlyContinue';$n='" + n + "';";
            QJsonObject o = r["old"].toObject();
            for (const QString& k : o.keys()) {
                if (k == "_pm") cmd += "Set-NetAdapterPowerManagement -Name $n -AllowComputerToTurnOffDevice Enabled;";
                else cmd += QString("Set-NetAdapterAdvancedProperty -Name $n -RegistryKeyword '%1' -RegistryValue %2 -NoRestart;").arg(k, o[k].toString());
            }
            cmd += "Restart-NetAdapter -Name $n";
            ps(cmd);
            log_("  • Настройки сетевой карты возвращены");
        } else if (t == "qos") {
            ps("Remove-NetQosPolicy -Name '" + r["name"].toString() + "' -Confirm:$false");
        }
    }

    // --- журнал отката: в ProgramData (недоступно обычным программам), запасной вариант — AppData ---
    static QString pickStateFile() {
        QStringList dirs;
        const QString pd = qEnvironmentVariable("ProgramData");
        if (!pd.isEmpty()) dirs << pd + "/2RXOptimizer";
        dirs << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        for (const QString& d : dirs) {
            if (!QDir().mkpath(d)) continue;
            QFile t(d + "/.w");
            if (t.open(QIODevice::WriteOnly)) { t.close(); t.remove(); return d + "/state.json"; }
        }
        return dirs.last() + "/state.json";
    }
    void save() {
        QJsonObject o;
        o["undo"] = undo_;
        o["modes"] = QJsonArray::fromStringList(QStringList(modes_.begin(), modes_.end()));
        QFile f(stateFile_);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(QJsonDocument(o).toJson());
    }
    void load() {
        loadFrom(stateFile_);
        // журнал старой версии (Violet Boost): подхватываем незавершённые изменения и удаляем файл
        const QString pd = qEnvironmentVariable("ProgramData");
        if (!pd.isEmpty()) {
            const QString legacy = pd + "/VioletBoost/state.json";
            if (QFile::exists(legacy)) { loadFrom(legacy); QFile::remove(legacy); }
        }
    }
    void loadFrom(const QString& path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return;
        QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        for (const QJsonValue& v : o["undo"].toArray()) if (valid(v.toObject())) undo_.append(v);
        for (const QJsonValue& v : o["modes"].toArray()) modes_.insert(v.toString());
    }

    Log log_;
    QString stateFile_;
    QJsonArray undo_;
    QSet<QString> modes_;
    QString mode_;
};
