// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "oot3d/presentation_asset.h"
#include <QDir>
#include <QSettings>
#include <QKeySequence>
#include <QStringList>

namespace OOT3D::ReleaseDefaults {
inline const QString VersionKey = QStringLiteral("SariaUI/defaults_version");
// Include profiles from pre-release builds. Later migrations must not repeat this reset.
inline constexpr int HUDResetVersion = 9;
inline constexpr int Version = 10;

// F1 owns the shared layout, including the copies of the vitals on pause pages.
// F3 can choose whether to show HD counters, but cannot move them.
inline bool AuthoredHUD(const QString& key) {
    return key.startsWith(QStringLiteral("HUD/")) ||
           key.startsWith(QStringLiteral("HDNumbers/")) ||
           key.startsWith(QStringLiteral("PauseScreen/banner_vitals/")) ||
           key.startsWith(QStringLiteral("PauseScreen/items_hearts/")) ||
           key.startsWith(QStringLiteral("PauseScreen/items_magic/")) ||
           key.startsWith(QStringLiteral("PauseScreen/items_rupees/"));
}

inline bool IsUnconfiguredEditor(const QSettings& settings) {
    // The initial test build wrote only these fifteen migration placeholders.
    // Repair that exact unfinished layout, preserving any actual editor edits.
    const QStringList parts{QStringLiteral("dungeon_floors"), QStringLiteral("dungeon_items"),
        QStringLiteral("dungeon_location_paper"), QStringLiteral("dungeon_location_title"),
        QStringLiteral("map")};
    for (const auto& key : settings.allKeys()) {
        const auto path = key.split(QLatin1Char('/'));
        if (path.size() != 3 || path[0] != QStringLiteral("PauseScreen") ||
            !parts.contains(path[1])) return false;
        if (path[2] != QStringLiteral("x") && path[2] != QStringLiteral("y") &&
            path[2] != QStringLiteral("scale")) return false;
        bool ok = false;
        const double value = settings.value(key).toDouble(&ok);
        if (!ok || value != (path[2] == QStringLiteral("scale") ? 1.0 : 0.0)) return false;
    }
    return true;
}

inline bool Apply(QSettings& settings, const QString& resource, bool runtime, bool player = true) {
    const int previous_version = settings.value(VersionKey, 0).toInt();
    if (previous_version >= Version) return true;
    QSettings defaults(resource, QSettings::IniFormat);
    if (defaults.status() != QSettings::NoError || defaults.allKeys().isEmpty()) return false;
    const bool replace_placeholder = !runtime && IsUnconfiguredEditor(settings);
    QVariantMap values;
    for (const auto& key : defaults.allKeys()) values.insert(key, defaults.value(key));
    if (player) {
        QSettings choices(QStringLiteral(":/oot3d/defaults/player.ini"), QSettings::IniFormat);
        choices.beginGroup(runtime ? QStringLiteral("runtime") : QStringLiteral("presentation"));
        for (const auto& key : choices.allKeys()) {
            // Older F3 drafts can contain personal HUD overrides. Fresh profiles inherit F1.
            if (!runtime && (key.startsWith(QStringLiteral("UserHUD/")) ||
                (AuthoredHUD(key) && key != QStringLiteral("HDNumbers/enabled")))) continue;
            auto value=choices.value(key);
            if(runtime && key.startsWith(QStringLiteral("UI/Shortcuts/")) && key.endsWith(QStringLiteral("/KeySeq")))
                value=QKeySequence::fromString(value.toString(),QKeySequence::PortableText).toString(QKeySequence::NativeText);
            values.insert(key,value);
        }
        if (choices.status() != QSettings::NoError) return false;
    }
    if (player && !runtime && previous_version < HUDResetVersion) {
        // Replace both layers together. Clearing only the personal offsets
        // would leave the old base positions, scales and anchor versions.
        for (const auto& key : settings.allKeys()) {
            if (AuthoredHUD(key) || (key.startsWith(QStringLiteral("UserHUD/")) &&
                                     key != QStringLiteral("UserHUD/classic_file_select")))
                settings.remove(key);
        }
    }
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const auto& key = it.key();
        if (replace_placeholder || !settings.contains(key) ||
            (runtime && previous_version == 0 &&
             settings.value(key + QStringLiteral("/default"), false).toBool())) {
            settings.setValue(key, it.value());
            // Qt's /default=true means ignore the stored value and use its
            // upstream fallback. Our portable baseline must be read literally.
            if (runtime) settings.setValue(key + QStringLiteral("/default"), false);
        }
    }
    // Correct only the original shipped map column; retain customized poses.
    if (!runtime && previous_version == 1 &&
        settings.value("PausePrompts/map_move/x").toDouble() == 301 &&
        settings.value("PausePrompts/map_return/x").toDouble() == 69.5 &&
        settings.value("PausePrompts/map_move/button/x").toDouble() == 0 &&
        settings.value("PausePrompts/map_return/button/x").toDouble() == 0) {
        settings.setValue("PausePrompts/map_return/x", 69);
    }
    // Adopt an updated default only where the previous shipped value is still in use.
    const auto update_default = [&](const QString& key, float old_value) {
        if (values.contains(key) && settings.value(key).toFloat() == old_value)
            settings.setValue(key, values.value(key));
    };
    // Center the original shard only if neither horizontal placement was customized.
    if (!runtime && previous_version < 10 && settings.value("HUD/dpad/group/x").toFloat() == -17.1f &&
        settings.value("UserHUD/dpad/x").toFloat() == 0 && settings.value("UserHUD/shard_agony/x").toFloat() == 0)
        update_default(QStringLiteral("HUD/shard_agony/x"), -26.6f);
    if (player && !runtime && previous_version < 3) {
        update_default(QStringLiteral("FileSelect/0/x"), 360.6f);
        update_default(QStringLiteral("FileSelect/0/y"), 211.2f);
        update_default(QStringLiteral("FileSelect/1/x"), 360.6f);
        update_default(QStringLiteral("FileSelect/1/y"), 224.4f);
        update_default(QStringLiteral("HUD/overall_scale"), .867184042930603f);
        update_default(QStringLiteral("HUD/magic/height"), 2.02f);
        update_default(QStringLiteral("HUD/magic/contour_width"), 1.09f);
        update_default(QStringLiteral("HUD/magic/contour_height"), 1.09f);
        update_default(QStringLiteral("HUD/carrots/opacity"), .74f);
        update_default(QStringLiteral("HUD/carrots/shadow_opacity"), .8f);
        update_default(QStringLiteral("PauseScreen/dungeon_floors/x"), 42.4f);
    }
    // Upgrade previous Days One defaults without overwriting custom values.
    if (!runtime && previous_version < 4) {
        update_default(QStringLiteral("HDText/border_map"), 16);
        update_default(QStringLiteral("HDNumbers/spacing"), -2.6f);
        update_default(QStringLiteral("HDNumbers/rupees/spacing"), -2.6f);
        update_default(QStringLiteral("HDNumbers/timers/spacing"), -2.6f);
        update_default(QStringLiteral("HDNumbers/ammo/spacing"), -3.1f);
        update_default(QStringLiteral("HDNumbers/scores/spacing"), -1.8f);
        update_default(QStringLiteral("HDNumbers/skulltula/spacing"), -1.4f);
    }
    if (!runtime && previous_version < 5) {
        update_default(QStringLiteral("HDText/border_num"), 12);
        update_default(QStringLiteral("HDNumbers/ammo/spacing"), -1.5f);
    }
    // Move untouched layout values to the current editor preset once.
    if (!runtime && previous_version < 6) {
        update_default(QStringLiteral("HUD/a_button/x"), -88.3f);
        update_default(QStringLiteral("HUD/buttons/b/x"), 245.4f);
        update_default(QStringLiteral("HUD/buttons/b/y"), 28.5f);
        update_default(QStringLiteral("HUD/magic/contour_height"), 1.18f);
        update_default(QStringLiteral("HUD/magic/contour_width"), 1.18f);
        update_default(QStringLiteral("HUD/rupees/contour_opacity"), 0.05f);
        update_default(QStringLiteral("HUD/rupees/digit_outline_thickness"), 1.09f);
        update_default(QStringLiteral("HUD/rupees/number_gap"), 2.6f);
        update_default(QStringLiteral("HUD/rupees/scale"), 0.84f);
        update_default(QStringLiteral("HUD/rupees/y"), 0.0f);
        update_default(QStringLiteral("HUD/timer/scale"), 0.86f);
        update_default(QStringLiteral("HDNumbers/ammo/items_screen/scale"), 1.38f);
        update_default(QStringLiteral("HDNumbers/ammo/items_screen/x"), 4.4f);
        update_default(QStringLiteral("HDNumbers/ammo/items_screen/y"), 3.8f);
        update_default(QStringLiteral("HDNumbers/ammo/scale"), 1.38f);
        update_default(QStringLiteral("HDNumbers/ammo/x"), -0.2f);
        update_default(QStringLiteral("HDNumbers/ammo/y"), 0.8f);
        update_default(QStringLiteral("HDNumbers/rupees/scale"), 1.28f);
        update_default(QStringLiteral("HDNumbers/rupees/x"), -1.2f);
        update_default(QStringLiteral("HDNumbers/rupees/y"), -3.2f);
        update_default(QStringLiteral("PauseScreen/dungeon_map/y"), 31.8f);
        update_default(QStringLiteral("PauseScreen/parchments/2/y"), 32.0f);
        update_default(QStringLiteral("PauseScreen/parchments/3/y"), -68.2f);
        update_default(QStringLiteral("PauseScreen/transition_seconds"), 4.f / 30.f);
        update_default(QStringLiteral("PauseScreen/transition_seconds"), .108f);
        update_default(QStringLiteral("PauseScreen/world_parchments/0/spacing"), 128.6f);
        update_default(QStringLiteral("PauseScreen/world_parchments/0/y"), -6.2f);
        update_default(QStringLiteral("PauseScreen/world_parchments/1/x"), 130.4f);
        update_default(QStringLiteral("PauseScreen/world_parchments/1/y"), -18.2f);
        update_default(QStringLiteral("PauseScreen/world_parchments/2/scale"), 1.06f);
        update_default(QStringLiteral("PauseScreen/world_parchments/2/x"), -155.8f);
        update_default(QStringLiteral("PauseScreen/world_parchments/2/y"), -17.0f);
    }
    if (player && !runtime && previous_version < 8) {
        // Sky bloom shares the old on/off preference. Only migrate the 1.0.0 intensity.
        update_default(QStringLiteral("Graphics/bloom_intensity"), 45);
    }
    settings.setValue(VersionKey, Version);
    settings.sync();
    return settings.status() == QSettings::NoError;
}

inline bool Prepare(const QString& config_dir, bool player = true) {
    if (!QDir().mkpath(config_dir) || !QDir().mkpath(EditorDirectory(config_dir, player))) return false;
    QSettings runtime(config_dir + QStringLiteral("/qt-config.ini"), QSettings::IniFormat);
    QSettings presentation(EditorFile(config_dir, player), QSettings::IniFormat);
    return Apply(runtime, QStringLiteral(":/oot3d/defaults/runtime.ini"), true, player) &&
           Apply(presentation, QStringLiteral(":/oot3d/defaults/presentation.ini"), false, player);
}
} // namespace OOT3D::ReleaseDefaults
