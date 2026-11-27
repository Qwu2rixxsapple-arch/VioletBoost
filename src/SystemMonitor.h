#pragma once
#include <winsock2.h>
#include <windows.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <pdh.h>
#include <pdhmsg.h>

#include <atomic>
#include <cmath>
#include <map>
#include <thread>
#include <string>
#include <vector>

#include <QGuiApplication>
#include <QNetworkInterface>
#include <QScreen>
#include <QSettings>
#include <QStorageInfo>
#include <QSysInfo>
#include <QThread>

#include "Theme.h"

inline QString fmtBytes(double b) {
    const char* u[] = {"Б", "КБ", "МБ", "ГБ", "ТБ"};
    int i = 0;
    while (b >= 1024.0 && i < 4) { b /= 1024.0; ++i; }
    return QString::number(b, 'f', i >= 3 ? 1 : 0) + " " + u[i];
}

inline QString fmtRate(double b) {
    if (b >= 1048576.0) return QString::number(b / 1048576.0, 'f', 1) + " МБ/с";
    if (b >= 1024.0) return QString::number(b / 1024.0, 'f', 0) + " КБ/с";
    return QString::number(b, 'f', 0) + " Б/с";
}

inline QString regStr(const QString& path, const QString& key) {
    QSettings s(path, QSettings::NativeFormat);
    return s.value(key).toString().trimmed();
}

// Фоновый замер пинга до 1.1.1.1 (ICMP): задержка, джиттер, потери за последние ~40 замеров
class PingProbe {
public:
    PingProbe() { th_ = std::thread([this] { loop(); }); }
    ~PingProbe() {
        run_ = false;
        if (th_.joinable()) th_.join();
    }
    double last() const { return last_; }
    double jitter() const { return jit_; }
    double loss() const { return loss_; }

private:
    void loop() {
        HANDLE h = IcmpCreateFile();
        if (h == INVALID_HANDLE_VALUE) return;
        const IPAddr ip = inet_addr("1.1.1.1");
        char payload[32] = {0};
        char reply[256];
        double prev = -1;
        int hist[40] = {0}, idx = 0, cnt = 0, lost = 0;
        while (run_) {
            DWORD n = IcmpSendEcho(h, ip, payload, sizeof(payload), nullptr, reply, sizeof(reply), 1000);
            bool ok = false;
            double ms = 0;
            if (n > 0) {
                const ICMP_ECHO_REPLY* r = reinterpret_cast<const ICMP_ECHO_REPLY*>(reply);
                if (r->Status == IP_SUCCESS) { ok = true; ms = r->RoundTripTime; }
            }
            if (cnt < 40) ++cnt; else lost -= hist[idx];
            hist[idx] = ok ? 0 : 1;
            lost += hist[idx];
            idx = (idx + 1) % 40;
            loss_ = 100.0 * lost / cnt;
            if (ok) {
                last_ = ms;
                if (prev >= 0) jit_ = jit_ * 0.8 + 0.2 * std::fabs(ms - prev);
                prev = ms;
            } else {
                last_ = -1;
            }
            for (int i = 0; i < 10 && run_; ++i) Sleep(100);
        }
        IcmpCloseHandle(h);
    }
    std::atomic<bool> run_{true};
    std::atomic<double> last_{-1}, jit_{0}, loss_{0};
    std::thread th_;
};

class SystemMonitor {
public:
    struct Sample {
        double ping = -1, jitter = 0, loss = 0;
        double cpu = 0, gpu = 0, ram = 0, down = 0, up = 0;
        quint64 ramUsed = 0, ramTotal = 0, vramUsed = 0;
    };

    SystemMonitor() {
        if (PdhOpenQueryW(nullptr, 0, &q_) == ERROR_SUCCESS) {
            if (PdhAddEnglishCounterW(q_, L"\\GPU Engine(*)\\Utilization Percentage", 0, &gpuC_) != ERROR_SUCCESS) gpuC_ = nullptr;
            if (PdhAddEnglishCounterW(q_, L"\\GPU Adapter Memory(*)\\Dedicated Usage", 0, &vramC_) != ERROR_SUCCESS) vramC_ = nullptr;
            PdhCollectQueryData(q_);
        }
    }
    ~SystemMonitor() { if (q_) PdhCloseQuery(q_); }

    bool gpuAvailable() const { return gpuC_ != nullptr; }

    Sample poll() {
        Sample s;

        // CPU
        FILETIME i, k, u;
        GetSystemTimes(&i, &k, &u);
        auto t = [](const FILETIME& f) { return (quint64(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
        quint64 idle = t(i), total = t(k) + t(u);  // kernel уже включает idle
        if (prevTotal_ && total > prevTotal_) {
            double dt = double(total - prevTotal_), di = double(idle - prevIdle_);
            s.cpu = qBound(0.0, 100.0 * (dt - di) / dt, 100.0);
        }
        prevTotal_ = total; prevIdle_ = idle;

        s.ping = ping_.last();
        s.jitter = ping_.jitter();
        s.loss = ping_.loss();

        // RAM
        MEMORYSTATUSEX m{};
        m.dwLength = sizeof(m);
        GlobalMemoryStatusEx(&m);
        s.ramTotal = m.ullTotalPhys;
        s.ramUsed = m.ullTotalPhys - m.ullAvailPhys;
        s.ram = m.dwMemoryLoad;

        // Сеть (только физические адаптеры, чтобы не считать VPN/виртуальные дважды)
        quint64 in = 0, out = 0;
        PMIB_IF_TABLE2 tbl = nullptr;
        if (GetIfTable2(&tbl) == NO_ERROR) {
            for (ULONG n = 0; n < tbl->NumEntries; ++n) {
                const MIB_IF_ROW2& r = tbl->Table[n];
                if (r.Type == IF_TYPE_SOFTWARE_LOOPBACK || r.OperStatus != IfOperStatusUp) continue;
                if (!r.InterfaceAndOperStatusFlags.HardwareInterface) continue;
                in += r.InOctets; out += r.OutOctets;
            }
            FreeMibTable(tbl);
        }
        quint64 now = GetTickCount64();
        if (prevTick_ && now > prevTick_) {
            double dt = double(now - prevTick_) / 1000.0;
            if (in >= prevIn_) s.down = double(in - prevIn_) / dt;
            if (out >= prevOut_) s.up = double(out - prevOut_) / dt;
        }
        prevTick_ = now; prevIn_ = in; prevOut_ = out;

        // GPU (счётчики PDH — работают на любых видеокартах под Windows 10 1709+)
        if (q_ && (gpuC_ || vramC_)) {
            PdhCollectQueryData(q_);
            if (gpuC_) {
                std::map<std::wstring, double> byType;
                forEachItem(gpuC_, [&](const wchar_t* name, double v) {
                    std::wstring n(name);
                    auto pos = n.find(L"engtype_");
                    byType[pos == std::wstring::npos ? L"" : n.substr(pos + 8)] += v;
                });
                double mx = 0;
                for (auto& kv : byType) mx = qMax(mx, kv.second);
                s.gpu = qBound(0.0, mx, 100.0);
            }
            if (vramC_) {
                double sum = 0;
                forEachItem(vramC_, [&](const wchar_t*, double v) { sum += v; });
                s.vramUsed = quint64(sum);
            }
        }
        return s;
    }

    static QString cpuName() {
        return regStr("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString");
    }

    static QString gpuName() {
        const QString cls = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\";
        for (int n = 0; n < 10; ++n) {
            QString d = regStr(cls + QString("%1").arg(n, 4, 10, QChar('0')), "DriverDesc");
            if (!d.isEmpty()) return d;
        }
        return "Видеокарта";
    }

private:
    template <typename F>
    static void forEachItem(PDH_HCOUNTER c, F fn) {
        DWORD size = 0, count = 0;
        if (PdhGetFormattedCounterArrayW(c, PDH_FMT_DOUBLE, &size, &count, nullptr) != PDH_MORE_DATA) return;
        std::vector<char> buf(size);
        auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
        if (PdhGetFormattedCounterArrayW(c, PDH_FMT_DOUBLE, &size, &count, items) != ERROR_SUCCESS) return;
        for (DWORD i = 0; i < count; ++i) {
            DWORD st = items[i].FmtValue.CStatus;
            if (st != PDH_CSTATUS_VALID_DATA && st != PDH_CSTATUS_NEW_DATA) continue;
            fn(items[i].szName, items[i].FmtValue.doubleValue);
        }
    }

    PDH_HQUERY q_ = nullptr;
    PDH_HCOUNTER gpuC_ = nullptr, vramC_ = nullptr;
    PingProbe ping_;
    quint64 prevTotal_ = 0, prevIdle_ = 0, prevTick_ = 0, prevIn_ = 0, prevOut_ = 0;
};

// ---------- Полные характеристики железа (HTML для вкладки «Железо») ----------

inline QString hardwareHtml() {
    using Rows = QList<QPair<QString, QString>>;
    auto sec = [](const QString& title, const Rows& rows) {
        QString h = QString("<h3 style='color:%1;margin:16px 0 4px 0'>%2</h3><table cellpadding='4' width='100%'>")
                        .arg(pal().accent, title.toHtmlEscaped());
        for (const auto& r : rows)
            h += QString("<tr><td width='30%' style='color:%1'>%2</td><td>%3</td></tr>")
                     .arg(pal().sub, r.first.toHtmlEscaped(), r.second.toHtmlEscaped());
        return h + "</table>";
    };

    QString html = QString("<div style='color:%1'>").arg(pal().text);

    // ОС и плата
    const QString bios = "HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\BIOS";
    html += sec("Система", {
        {"Операционная система", QSysInfo::prettyProductName() + " (" + QSysInfo::currentCpuArchitecture() + ")"},
        {"Сборка", QSysInfo::kernelVersion()},
        {"Имя компьютера", QSysInfo::machineHostName()},
        {"Производитель", regStr(bios, "SystemManufacturer")},
        {"Модель", regStr(bios, "SystemProductName")},
        {"Материнская плата", regStr(bios, "BaseBoardManufacturer") + " " + regStr(bios, "BaseBoardProduct")},
        {"BIOS", regStr(bios, "BIOSVendor") + " " + regStr(bios, "BIOSVersion") + " (" + regStr(bios, "BIOSReleaseDate") + ")"},
    });

    // CPU
    DWORD len = 0;
    GetLogicalProcessorInformation(nullptr, &len);
    int physical = 0;
    if (len) {
        std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> v(len / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
        if (GetLogicalProcessorInformation(v.data(), &len))
            for (auto& e : v) if (e.Relationship == RelationProcessorCore) ++physical;
    }
    const QString cp = "HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    QSettings cs(cp, QSettings::NativeFormat);
    html += sec("Процессор", {
        {"Модель", SystemMonitor::cpuName()},
        {"Ядра / потоки", QString("%1 / %2").arg(physical).arg(QThread::idealThreadCount())},
        {"Базовая частота", QString::number(cs.value("~MHz").toInt()) + " МГц"},
        {"Идентификатор", regStr(cp, "Identifier")},
    });

    // RAM
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof(m);
    GlobalMemoryStatusEx(&m);
    html += sec("Оперативная память", {
        {"Всего", fmtBytes(double(m.ullTotalPhys))},
        {"Доступно", fmtBytes(double(m.ullAvailPhys))},
        {"Файл подкачки (всего)", fmtBytes(double(m.ullTotalPageFile))},
    });

    // GPU
    Rows gpu;
    const QString cls = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\";
    for (int n = 0; n < 10; ++n) {
        QSettings s(cls + QString("%1").arg(n, 4, 10, QChar('0')), QSettings::NativeFormat);
        QString d = s.value("DriverDesc").toString();
        if (d.isEmpty()) continue;
        QVariant mv = s.value("HardwareInformation.qwMemorySize");
        qulonglong bytes = 0;
        if (mv.typeId() == QMetaType::QByteArray) {
            QByteArray a = mv.toByteArray();
            if (a.size() >= 8) memcpy(&bytes, a.constData(), 8);
        } else {
            bytes = mv.toULongLong();
        }
        gpu << qMakePair(QString("Видеокарта"), d + (bytes ? " — " + fmtBytes(double(bytes)) : QString()));
        gpu << qMakePair(QString("Драйвер"), s.value("DriverVersion").toString() + " (" + s.value("DriverDate").toString() + ")");
    }
    if (gpu.isEmpty()) gpu << qMakePair(QString("Видеокарта"), QString("не определена"));
    for (QScreen* sc : QGuiApplication::screens())
        gpu << qMakePair(QString("Монитор"), QString("%1 — %2×%3 @ %4 Гц")
                                                .arg(sc->name()).arg(sc->size().width()).arg(sc->size().height())
                                                .arg(sc->refreshRate(), 0, 'f', 0));
    html += sec("Графика", gpu);

    // Диски
    Rows disks;
    for (const QStorageInfo& d : QStorageInfo::mountedVolumes()) {
        if (!d.isValid() || !d.isReady() || d.bytesTotal() <= 0) continue;
        double used = double(d.bytesTotal() - d.bytesAvailable());
        disks << qMakePair(d.rootPath() + " " + d.name(),
                           QString("%1, занято %2 из %3 (%4 %)")
                               .arg(QString(d.fileSystemType()), fmtBytes(used), fmtBytes(double(d.bytesTotal())))
                               .arg(int(100.0 * used / double(d.bytesTotal()))));
    }
    html += sec("Накопители", disks);

    // Сеть
    Rows net;
    for (const QNetworkInterface& n : QNetworkInterface::allInterfaces()) {
        if (n.flags().testFlag(QNetworkInterface::IsLoopBack) || !n.flags().testFlag(QNetworkInterface::IsUp)) continue;
        QStringList ips;
        for (const auto& e : n.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol) ips << e.ip().toString();
        net << qMakePair(n.humanReadableName(), n.hardwareAddress() + (ips.isEmpty() ? "" : "  •  " + ips.join(", ")));
    }
    html += sec("Сетевые адаптеры", net);

    html += "<p style='color:" + pal().sub + "'>Температуры и обороты вентиляторов Windows не отдаёт без драйвера "
            "сторонних утилит, поэтому здесь они не показываются.</p></div>";
    return html;
}
