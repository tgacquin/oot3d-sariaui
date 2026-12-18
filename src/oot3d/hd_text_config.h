// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/hd_text.h"
#include <QString>
namespace OOT3D::HDText {
inline QString BorderKey(int i) { return QStringLiteral("HDText/border_") + QString::fromLatin1(ids[i]); }
template<class Settings> int LegacyMode(const Settings& s) {
    return s.value("Graphics/font_mode", s.value("Graphics/hd_font",false).toBool()
        ? HDFont::Heavy : HDFont::Original).toInt();
}
template<class Settings> unsigned Mask(const Settings& s) {
    unsigned mask = s.value("HDText/categories",LegacyMode(s)==HDFont::Original ? All & ~1u : All).toUInt() & All;
    if (mask && s.contains("HDText/categories") && !s.contains("HDText/category_count"))
        mask |= 1u << PauseLabels;
    // Older profiles inherit their map label preference until the first save.
    if ((mask & (1u << Map)) && s.value("HDText/category_count", 0).toUInt() <= DungeonFloors)
        mask |= 1u << DungeonFloors;
    return mask;
}
template<class Settings> void SaveMask(Settings& s, unsigned mask) {
    s.setValue("HDText/categories",mask & All);
    s.setValue("HDText/category_count",int(Count));
}
template<class Settings> int ReadResolution(const Settings& s) {
    return ResolutionIndex(s.value("HDText/resolution", Resolutions.back()).toFloat());
}
template<class Settings> void Load(const Settings& s) {
    master=s.value("HDText/enabled",true).toBool();
    prefer_pack=s.value("HDText/prefer_custom_textures",true).toBool();
    categories=Mask(s);
    resolution_index=ReadResolution(s);
    weight=std::clamp(s.value("HDText/weight",std::max(1,LegacyMode(s))).toInt(),1,2);
    for (int i=1;i<Count;++i) {
        if (!(All & (1u << i))) continue;
        borders[i]=std::clamp(s.value(BorderKey(i),authored_border[i]).toInt(),0,40);
    }
    Apply();
}
template<class Settings> void Save(Settings& s) {
    s.setValue("HDText/enabled",master.load());
    s.setValue("HDText/prefer_custom_textures",prefer_pack.load());
    SaveMask(s,categories.load());
    s.setValue("HDText/resolution",Resolutions[resolution_index.load()]);
    s.setValue("HDText/weight",weight.load());
    s.remove("HDText/border_square");
    s.remove("HDText/border_save_choices");
    for (int i=1;i<Count;++i)
        if (All & (1u << i)) s.setValue(BorderKey(i),borders[i].load());
}
}
