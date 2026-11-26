#pragma once
#include <QList>
#include <QString>
#include <QStringList>

// Игровой профиль: имена процессов игры и какие режимы включать автоматически
struct Profile {
    QString name;
    QStringList exes;
    bool fps = true;
    bool ping = true;
    bool custom = false;
};

inline QList<Profile> defaultProfiles() {
    return {
        {"Counter-Strike 2", {"cs2.exe"}, true, true},
        {"Fortnite", {"FortniteClient-Win64-Shipping.exe"}, true, true},
        {"Valorant", {"VALORANT-Win64-Shipping.exe"}, true, true},
        {"GTA V", {"GTA5.exe", "GTA5_Enhanced.exe"}, true, false},
        {"Apex Legends", {"r5apex.exe", "r5apex_dx12.exe"}, true, true},
        {"Dota 2", {"dota2.exe"}, true, true},
        {"Call of Duty: Warzone", {"cod.exe"}, true, true},
        {"PUBG", {"TslGame.exe"}, true, true},
        {"Rainbow Six Siege", {"RainbowSix.exe", "RainbowSix_Vulkan.exe"}, true, true},
        {"League of Legends", {"League of Legends.exe"}, true, true},
    };
}
