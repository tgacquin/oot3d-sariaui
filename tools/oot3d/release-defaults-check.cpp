// SPDX-License-Identifier: GPL-2.0-or-later
#include "oot3d/release_defaults.h"
#include "oot3d/user_hud_config.h"
#include "oot3d/world_map_assets.h"
#include "oot3d/pause_prompts.h"
#include "common/file_util.h"
#include <QFile>
#include <QCoreApplication>
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>

static void Check(bool condition) {
    if (!condition) std::abort();
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    Q_INIT_RESOURCE(release_defaults);
    QTemporaryDir temporary;
    Check(temporary.isValid());
    const auto root = temporary.path();
    using namespace OOT3D::ReleaseDefaults;
    // Developer launches share edits in either direction, while the emulator,
    // randomizer data and second player keep their own local profiles.
    const auto usa = root + "/user/config";
    const auto pal = root + "/user-pal/config";
    Check(Prepare(pal, false));
    Check(EditorFile(pal + "/", false) == EditorFile(usa, false));
    Check(EditorFile(pal, true) != EditorFile(usa, true));
    Check(EditorFile(root + "/user-player2-pal/config", false) ==
          EditorFile(root + "/user-player2/config", false));
    Check(EditorFile(root + "/user-player2-pal/config", false) != EditorFile(usa, false));
    Check(EditorDirectory(root + "/other-pal/config", false) == root + "/other-pal/config");
    QSettings pal_local(pal + "/oot3d-editor.ini", QSettings::IniFormat);
    pal_local.setValue("Randomizer/seed", "regional");
    pal_local.sync();
    QSettings pal_editor(EditorFile(pal, false), QSettings::IniFormat);
    Check(!pal_editor.contains("Randomizer/seed"));
    pal_editor.setValue("HDNumbers/rupees/scale", 1.12f);
    pal_editor.sync();
    Check(Prepare(usa, false));
    QSettings usa_editor(EditorFile(usa, false), QSettings::IniFormat);
    Check(usa_editor.value("HDNumbers/rupees/scale").toFloat() == 1.12f);
    usa_editor.setValue("PauseScreen/dungeon_map/y", 33.f);
    usa_editor.sync();
    Check(Prepare(pal, false));
    pal_editor.sync();
    Check(pal_editor.value("PauseScreen/dungeon_map/y").toFloat() == 33.f);
    Check(pal_local.value("Randomizer/seed").toString() == "regional");
    Check(QFile::exists(pal + "/qt-config.ini") && QFile::exists(usa + "/qt-config.ini"));

    Check(Prepare(root + "/fresh", false));
    QSettings qt(root + "/fresh/qt-config.ini", QSettings::IniFormat);
    QSettings editor(root + "/fresh/oot3d-editor.ini", QSettings::IniFormat);
    Check(qt.value("Renderer/resolution_factor").toInt() == 3);
    Check(!qt.value("Renderer/resolution_factor/default").toBool());
    Check(!qt.value("Audio/enable_audio_stretching").toBool());
    Check(!qt.value("Audio/enable_audio_stretching/default").toBool());
    Check(editor.value("Interpolation/target_fps").toInt() == 60);
    Check(editor.value("Interpolation/cpu_vertices").toBool());
    Check(!qt.value("Renderer/use_hw_shader").toBool());
    Check(qt.value("Renderer/use_disk_shader_cache").toBool());
    Check(qt.value("Renderer/use_shader_jit").toBool());
    Check(!editor.value("Interpolation/match_refresh_rate").toBool());
    Check(editor.value("Graphics/widescreen").toBool());
    Check(editor.value("Graphics/actor_draw_distance").toFloat() == 3.75f);
    Check(editor.value("PauseScreen/dungeon_floor_line/width").toInt() == 42);
    Check(editor.value("PauseScreen/dungeon_floors/grow_selected").toBool());
    Check(editor.value("Graphics/font_mode").toInt() == 1);
    Check(editor.value("TitleScreen/press_start/x").toFloat() == 400);
    Check(editor.value("FileSelect/name_entry/custom/enabled").toBool());
    Check(editor.value("PauseScreen/horizontal").toBool());
    Check(editor.value("HDNumbers/enabled").toBool());
    Check(!editor.contains("HDNumbers/timers/backdrop/enabled"));
    Check(!editor.contains("HDNumbers/timers/shadow/enabled"));
    Check(editor.contains("HUD/magic/one_row_y") && editor.contains("HUD/magic/two_row_y"));
    for (const auto& key : editor.allKeys()) {
        Check(!key.startsWith("Randomizer/") && !key.startsWith("UserHUD/") &&
              !key.startsWith("UserCamera/"));
    }
    for (const auto& key : qt.allKeys()) {
        Check(!key.startsWith("WebService/") && !key.startsWith("Controls/") &&
              !key.startsWith("Data Storage/") && !key.startsWith("UI/"));
    }

    // F3 writes are embedded only for fresh player profiles. Compare the
    // actual selected values so authoring a new release never breaks this test.
    Check(Prepare(root + "/player",true));
    QSettings player_editor(root + "/player/oot3d-editor.ini",QSettings::IniFormat);
    struct Change { const char* key; float previous; float authored; };
    constexpr Change changes[] = {
        {"FileSelect/0/x", 360.6f, 395.3f}, {"FileSelect/1/x", 360.6f, 395.3f},
        {"FileSelect/0/y", 211.2f, 212.2f}, {"FileSelect/1/y", 224.4f, 224.f},
        {"HUD/overall_scale", .867184042930603f, .944643497467041f},
        {"HUD/padding/left", -3, -1}, {"HUD/padding/top", -2, -1},
        {"HUD/a_button/x", -84.3f, -78.3f}, {"HUD/buttons/b/x", 249.8f, 256.2f},
        {"HUD/buttons/item_y", -109.6f, -111}, {"HUD/buttons/items/x", 1.4f, .6f},
        {"HUD/buttons/native_counts/x", -3.2f, 1.0920007228851318f},
        {"HUD/buttons/hd_counts/x", -3.2f, 3.2320003509521484f},
        {"HUD/dpad/group/x", -23.8f, -17.1f}, {"HUD/rupees/y", 1, 1.7f},
        {"HUD/magic/height", 2.02f, 2.14f},
        {"HUD/magic/contour_width", 1.09f, 1.31f}, {"HUD/magic/contour_height", 1.09f, 1.31f},
        {"HUD/carrots/opacity", .74f, 1.f}, {"HUD/carrots/shadow_opacity", .8f, .4f},
        {"PauseScreen/dungeon_floors/x", 42.4f, 39.f},
    };
    Check(!player_editor.contains("HUD/buttons/counts/x"));
    player_editor.setValue("HUD/buttons/counts/x", -3.2f);
    player_editor.setValue(VersionKey, 2);
    for (const auto& change : changes) {
        Check(player_editor.value(change.key).toFloat() == change.authored);
        player_editor.setValue(change.key, change.previous);
    }
    player_editor.sync();
    Check(Prepare(root + "/player", true));
    player_editor.sync();
    Check(!player_editor.contains("HUD/buttons/counts/x"));
    for (const auto& change : changes)
        Check(player_editor.value(change.key).toFloat() == change.authored);
    Check(player_editor.value("FileSelect/0/scale").toFloat() == .74f);
    Check(player_editor.value("FileSelect/1/scale").toFloat() == .74f);
    player_editor.setValue(VersionKey, 2);
    player_editor.setValue("FileSelect/1/x", 370);
    player_editor.sync();
    Check(Prepare(root + "/player", true));
    player_editor.sync();
    Check(player_editor.value("FileSelect/1/x").toInt() == 370);
    for (const auto& key : player_editor.allKeys()) Check(!key.startsWith("UserHUD/"));
    for (const auto& key : editor.allKeys()) {
        if ((key.startsWith("HUD/") || key.startsWith("HDNumbers/")) && key != "HDNumbers/enabled")
            Check(player_editor.value(key)==editor.value(key));
    }
    QSettings player_qt(root + "/player/qt-config.ini",QSettings::IniFormat);
    QSettings choices(":/oot3d/defaults/player.ini",QSettings::IniFormat);
    for (const auto& group : {QStringLiteral("presentation"),QStringLiteral("runtime")}) {
        choices.beginGroup(group);
        auto& destination=group=="presentation" ? player_editor : player_qt;
        for(const auto& key:choices.allKeys()) {
            if(key.startsWith("UI/Shortcuts/") && key.endsWith("/KeySeq"))
                Check(QKeySequence::fromString(destination.value(key).toString(),QKeySequence::NativeText)==
                      QKeySequence::fromString(choices.value(key).toString(),QKeySequence::PortableText));
            else Check(destination.value(key)==choices.value(key));
        }
        choices.endGroup();
    }
    Check(!editor.value("Audio/short_menu_sounds",true).toBool());
    Check(player_editor.value("Audio/short_menu_sounds").toBool() ==
          choices.value("presentation/Audio/short_menu_sounds", false).toBool());
    Check(player_editor.value("HDNumbers/enabled").toBool() ==
          choices.value("presentation/HDNumbers/enabled", editor.value("HDNumbers/enabled")).toBool());
    player_editor.setValue("Audio/short_menu_sounds",true);
    player_editor.setValue("Graphics/bloom",!player_editor.value("Graphics/bloom").toBool());
    const bool selected_bloom=player_editor.value("Graphics/bloom").toBool();
    player_editor.sync();
    Check(Prepare(root + "/player",true));
    player_editor.sync();
    Check(player_editor.value("Graphics/bloom").toBool()==selected_bloom);
    Check(player_editor.value("Audio/short_menu_sounds").toBool());

    // Version 3 shipped in 1.0.0. Versions 7 and 8 were previews.
    Check(player_editor.value("Graphics/bloom_intensity").toInt() == 50);
    for (const int version : {3, 7, 8}) {
        const auto path = root + "/bloom-" + QString::number(version);
        QSettings profile(EditorFile(path, true), QSettings::IniFormat);
        for (const bool enabled : {false, true}) {
            for (const int intensity : {0, 45, 72}) {
                profile.setValue(VersionKey, version);
                profile.setValue("Graphics/bloom", enabled);
                profile.setValue("Graphics/bloom_intensity", intensity);
                profile.setValue("UserHUD/buttons/group_x", 13);
                profile.sync();
                Check(Prepare(path, true));
                profile.sync();
                Check(profile.value("Graphics/bloom").toBool() == enabled);
                Check(profile.value("Graphics/bloom_intensity").toInt() == (version < 8 && intensity == 45 ? 50 : intensity));
                Check(!profile.contains("UserHUD/buttons/group_x"));
            }
        }
        profile.setValue("Graphics/bloom_intensity", 45);
        profile.sync();
        Check(Prepare(path, true));
        profile.sync();
        Check(profile.value("Graphics/bloom_intensity").toInt() == 45);
    }

    // The new shard default must not repeat the HUD reset or move customized columns.
    for (float offset : {0.f, 6.8f}) {
        const auto path = root + "/shard-" + QString::number(offset);
        QSettings profile(EditorFile(path, true), QSettings::IniFormat);
        profile.setValue(VersionKey, 9);
        profile.setValue("HUD/dpad/group/x", -17.1f);
        profile.setValue("HUD/shard_agony/x", -26.6f);
        profile.setValue("UserHUD/shard_agony/x", offset);
        profile.setValue("UserHUD/buttons/group_x", 13);
        profile.sync();
        Check(Prepare(path, true));
        profile.sync();
        Check(profile.value("HUD/shard_agony/x").toFloat() == (offset == 0 ? -17.1f : -26.6f));
        Check(profile.value("UserHUD/shard_agony/x").toFloat() == offset);
        Check(profile.value("UserHUD/buttons/group_x").toInt() == 13);
    }

    // Adopt the new button baseline without changing the player's relative scale.
    for (int offset : {0, 15}) {
        const auto path = root + "/button-scale-" + QString::number(offset);
        QSettings profile(EditorFile(path, true), QSettings::IniFormat);
        profile.setValue(VersionKey, 10);
        profile.setValue("UserHUD/buttons/group_scale", offset);
        profile.sync();
        Check(Prepare(path, true));
        profile.sync();
        Check(profile.value("HUD/buttons/group_scale").toFloat() == -5.f);
        Check(profile.value("UserHUD/buttons/group_scale", -1).toInt() == offset);
    }

    // Compare every embedded HUD key on upgrade with a clean player profile.
    // Include the initial release (3), preview builds and unversioned users.
    for (int version = 0; version < HUDResetVersion; ++version) {
        const auto path = root + "/upgrade-" + QString::number(version);
        QSettings upgraded(path + "/oot3d-editor.ini", QSettings::IniFormat);
        if (version) upgraded.setValue(VersionKey, version);
        for (const auto& key : player_editor.allKeys())
            if (AuthoredHUD(key)) upgraded.setValue(key, -88);
        const auto offsets = OOT3D::UserHUD::HUDSettings(OOT3D::UserHUD::Layout{}, -1);
        for (const auto& key : offsets.keys()) upgraded.setValue(key, 9);
        upgraded.setValue("HUD/obsolete/x", 77);
        upgraded.setValue("UserHUD/area_title_y", 50);
        upgraded.setValue("UserHUD/classic_file_select", true);
        upgraded.setValue("HDText/resolution", 2);
        upgraded.setValue("HDText/prefer_custom_textures", false);
        upgraded.setValue("Randomizer/seed", "keep");
        upgraded.setValue("UserCamera/distance", 1.25);
        upgraded.setValue("PauseScreen/transition_seconds", .108f);
        upgraded.sync();
        Check(Prepare(path, true));
        upgraded.sync();
        for (const auto& key : player_editor.allKeys())
            if (AuthoredHUD(key)) Check(upgraded.value(key) == player_editor.value(key));
        Check(!upgraded.contains("HUD/obsolete/x"));
        for (const auto& key : upgraded.allKeys())
            Check(!key.startsWith("UserHUD/") || key == "UserHUD/classic_file_select");
        Check(upgraded.value("UserHUD/classic_file_select").toBool());
        Check(upgraded.value("HDText/resolution").toInt() == 2);
        Check(!upgraded.value("HDText/prefer_custom_textures").toBool());
        Check(upgraded.value("Randomizer/seed").toString() == "keep");
        Check(upgraded.value("UserCamera/distance").toFloat() == 1.25f);
        if (version < 6) Check(upgraded.value("PauseScreen/transition_seconds").toFloat() ==
                               player_editor.value("PauseScreen/transition_seconds").toFloat());
        upgraded.setValue("UserHUD/buttons/group_x", 13);
        upgraded.setValue("UserHUD/hd_numbers", 0);
        upgraded.sync();
        Check(Prepare(path, true));
        upgraded.sync();
        Check(upgraded.value("UserHUD/buttons/group_x").toInt() == 13);
        Check(upgraded.value("UserHUD/hd_numbers").toInt() == 0);
    }

    // Only the developer editor keeps its custom counter positions on upgrade.
    for (bool player : {false, true}) {
        const auto path = root + (player ? "/numbers-player" : "/numbers-editor");
        Check(Prepare(path, player));
        QSettings numbers(path + "/oot3d-editor.ini", QSettings::IniFormat);
        constexpr Change layout[] = {
            {"HUD/rupees/scale", .84f, .78f}, {"HDNumbers/rupees/scale", 1.28f, 1.24f},
            {"HDNumbers/rupees/y", -3.2f, -2.f}, {"HUD/rupees/number_gap", 2.6f, 3.2f},
            {"HDNumbers/ammo/items_screen/scale", 1.38f, 1.24f},
            {"PauseScreen/dungeon_map/y", 31.8f, 34.8f},
        };
        numbers.setValue(VersionKey, 5);
        numbers.setValue("Graphics/bloom_intensity", 45);
        for (const auto& change : layout) {
            Check(numbers.value(change.key).toFloat() == change.authored);
            numbers.setValue(change.key, change.previous);
        }
        numbers.setValue("HDNumbers/rupees/x", 7.f);
        numbers.setValue("UserHUD/rupees/scale", 9);
        numbers.sync();
        Check(Prepare(path, player));
        numbers.sync();
        for (const auto& change : layout)
            Check(numbers.value(change.key).toFloat() == change.authored);
        Check(numbers.value("HDNumbers/rupees/x").toFloat() == (player ? .4f : 7.f));
        Check(numbers.value("Graphics/bloom_intensity").toInt() == (player ? 50 : 45));
        Check(player ? !numbers.contains("UserHUD/rupees/scale") : numbers.value("UserHUD/rupees/scale").toInt() == 9);
        constexpr Change lettering[] = {
            {"HDText/border_num", 13, 13}, {"HDText/border_map", 16, 15},
            {"HDNumbers/rupees/spacing", -2.6f, -1.5f}, {"HDNumbers/timers/spacing", -2.6f, -1.5f},
            {"HDNumbers/ammo/spacing", -3.1f, -2.5f}, {"HDNumbers/skulltula/spacing", -1.4f, -1.5f},
            {"HDNumbers/scores/spacing", -1.8f, -1.5f},
        };
        numbers.setValue(VersionKey, 3);
        for (const auto& change : lettering) {
            Check(numbers.value(change.key).toFloat() == change.authored);
            numbers.setValue(change.key, change.previous);
        }
        numbers.setValue("HDNumbers/spacing", 2.f);
        numbers.setValue("HDText/border_heading", 4);
        numbers.sync();
        Check(Prepare(path, player));
        numbers.sync();
        for (const auto& change : lettering)
            Check(numbers.value(change.key).toFloat() == change.authored);
        Check(numbers.value("HDNumbers/spacing").toFloat() == (player ? -1.5f : 2.f));
        Check(numbers.value("HDText/border_heading").toInt() == 4);
        for (bool custom : {false, true}) {
            numbers.setValue(VersionKey, 4);
            numbers.setValue("HDNumbers/ammo/spacing", custom ? -2.f : -1.5f);
            numbers.setValue("HDText/border_num", custom ? 15 : 12);
            numbers.sync();
            Check(Prepare(path, player));
            numbers.sync();
            Check(numbers.value("HDNumbers/ammo/spacing").toFloat() == (custom && !player ? -2.f : -2.5f));
            Check(numbers.value("HDText/border_num").toInt() == (custom ? 15 : 13));
        }
    }

    // Actual asset loaders must restore authored geometry without local files.
    FileUtil::UpdateUserPath(FileUtil::UserPath::ConfigDir, (root + "/fresh/").toStdString());
    OOT3D::WorldMap::LoadOutline();
    const auto outline = OOT3D::WorldMap::GetOutline();
    Check(outline && OOT3D::WorldMap::Valid(*outline) && outline->cut.hole.size() == 32);
    const auto boundary = OOT3D::WorldMap::Boundary(*outline);
    unsigned soft = 0, opaque = 0, transparent = 0;
    for (unsigned y = 0; y < 240; ++y) for (unsigned x = 0; x < 320; ++x) {
        const float a = OOT3D::WorldMap::Alpha(boundary, outline->feather, x + .5f, y + .5f);
        soft += a > 0 && a < 1; opaque += a == 1; transparent += a == 0;
    }
    Check(soft > 1000 && opaque > 1000 && transparent > 1000);
    auto pixels = std::make_shared<OOT3D::MapFrame::SourcePixels>(); pixels->fill(~0u);
    OOT3D::MapFrame::source_image.store(std::shared_ptr<const OOT3D::MapFrame::SourcePixels>(pixels));
    OOT3D::MapFrame::LoadCutout();
    Check(OOT3D::MapFrame::GetCutImage() && OOT3D::MapFrame::has_saved_cutout);
    Check(OOT3D::MapFrame::saved_cutout.hole.size() == 20);
    Check(!QFile::exists(root + "/fresh/oot3d-world-map-outline.json"));
    Check(!QFile::exists(root + "/fresh/oot3d-map-cutout.json"));
    auto custom = *outline; custom.feather = 2;
    Check(OOT3D::WorldMap::ApplyOutline(custom));
    OOT3D::WorldMap::LoadOutline();
    Check(OOT3D::WorldMap::GetOutline()->feather == 2); // Local edit wins.

    // Both authored map icons share a column, including viewport fitting with
    // long labels. Changing language must translate the pair together.
    using namespace OOT3D::PausePrompts;
    Layout layout; Assets artwork;
    for (unsigned i : {MapMove, MapReturn}) {
        const QString key = QString("PausePrompts/%1/").arg(Names[i]);
        layout.prompts[i].group = {editor.value(key + "x").toFloat(),
            editor.value(key + "y").toFloat(), editor.value(key + "scale").toFloat()};
        artwork.widths[i] = 200;
        artwork.glyphs[i][0] = {1, i == MapMove ? 198u : 40u, 0};
    }
    for (bool wide : {false, true}) {
        OOT3D::Widescreen::enabled = wide; OOT3D::Widescreen::supported_layout = true;
        const auto g = MakeGeometry(layout, artwork, Page::Map, 0, true, false);
        Check(std::abs(g.icons.positions[0] - g.icons.positions[12]) < .0001f);
        for (unsigned q = 0; q < g.text.count; ++q)
            Check(g.text.positions[q * 12 + 3] <= 400 - SafeLeft() + .001f);
    }

    // Upgrading the first player beta corrects its column without resetting
    // deliberate choices that happen to match upstream renderer defaults.
    qt.setValue(VersionKey, 1); qt.setValue("Renderer/resolution_factor", 1);
    qt.setValue("Renderer/resolution_factor/default", true); qt.sync();
    editor.setValue(VersionKey, 1); editor.setValue("PausePrompts/map_return/x", 69.5); editor.sync();
    Check(Prepare(root + "/fresh", false)); qt.sync(); editor.sync();
    Check(qt.value("Renderer/resolution_factor").toInt() == 1);
    Check(editor.value("PausePrompts/map_return/x").toInt() == 69);

    // Reproduce the broken beta's emitted Qt defaults and migration placeholders.
    QDir().mkpath(root + "/old-beta");
    QSettings old_qt(root + "/old-beta/qt-config.ini", QSettings::IniFormat);
    QSettings old_editor(root + "/old-beta/oot3d-editor.ini", QSettings::IniFormat);
    old_qt.setValue("Renderer/resolution_factor", 1);
    old_qt.setValue("Renderer/resolution_factor/default", true);
    old_qt.setValue("Audio/enable_audio_stretching", true);
    old_qt.setValue("Audio/enable_audio_stretching/default", true);
    old_qt.setValue("Controls/profile", "preserve me");
    old_qt.sync();
    old_editor.setValue("PauseScreen/map/x", 0);
    old_editor.setValue("PauseScreen/map/y", 0);
    old_editor.setValue("PauseScreen/map/scale", 1);
    old_editor.sync();
    Check(Prepare(root + "/old-beta", false));
    old_qt.sync(); old_editor.sync();
    Check(old_qt.value("Renderer/resolution_factor").toInt() == 3);
    Check(!old_qt.value("Audio/enable_audio_stretching").toBool());
    Check(old_qt.value("Controls/profile").toString() == "preserve me");
    Check(old_editor.value("PauseScreen/map/x") == editor.value("PauseScreen/map/x"));

    // Preserve intentional pre-existing settings, including F2 overrides.
    QDir().mkpath(root + "/edited");
    QSettings edited_qt(root + "/edited/qt-config.ini", QSettings::IniFormat);
    QSettings edited(root + "/edited/oot3d-editor.ini", QSettings::IniFormat);
    edited_qt.setValue("Renderer/resolution_factor", 5);
    edited_qt.setValue("Renderer/resolution_factor/default", false);
    edited_qt.sync();
    edited.setValue("PauseScreen/map/x", 0);
    edited.setValue("HUD/hearts/x", 42);
    edited.setValue("UserHUD/hearts/x", 13);
    edited.setValue("Randomizer/seed", "keep existing");
    edited.sync();
    Check(Prepare(root + "/edited", false));
    edited_qt.sync(); edited.sync();
    Check(edited_qt.value("Renderer/resolution_factor").toInt() == 5);
    Check(edited.value("PauseScreen/map/x").toInt() == 0);
    Check(edited.value("HUD/hearts/x").toInt() == 42);
    Check(edited.value("UserHUD/hearts/x").toInt() == 13);
    Check(edited.value("Randomizer/seed").toString() == "keep existing");

    // A later deliberate choice matching an upstream default must survive relaunch.
    qt.setValue("Renderer/resolution_factor", 1);
    qt.setValue("Renderer/resolution_factor/default", true);
    qt.setValue("Audio/enable_audio_stretching", true);
    qt.setValue("Audio/enable_audio_stretching/default", true);
    qt.sync();
    editor.setValue("Interpolation/target_fps", 90);
    editor.sync();
    Check(Prepare(root + "/fresh", false));
    qt.sync(); editor.sync();
    Check(qt.value("Renderer/resolution_factor").toInt() == 1);
    Check(qt.value("Audio/enable_audio_stretching").toBool());
    Check(editor.value("Interpolation/target_fps").toInt() == 90);
    std::cout << "Embedded release-default checks passed\n";
}
