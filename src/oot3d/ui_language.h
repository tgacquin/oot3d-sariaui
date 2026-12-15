// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <atomic>
#include <string_view>

namespace OOT3D::UILanguage {
// Snapshot at boot; changing the next-boot preference must not mix languages
// in an already-running game. These are CFG IDs, not QM language indices.
inline std::atomic<unsigned> active{1};
inline std::atomic<bool> europe{false};
inline unsigned Index(unsigned language) {return language==2?1:language==5?2:europe && language==3?3:europe && language==4?4:0;}
using Labels = std::array<std::string_view, 5>; // English, French, Spanish, German, Italian
constexpr unsigned MessageIndex(unsigned slot) {
    switch (slot) {
    case 4: case 5: return 1;
    case 6: case 7: return 2;
    case 3: return 3;
    case 8: return 4;
    default: return 0;
    }
}
inline std::string_view Pick(std::string_view en, std::string_view fr, std::string_view es,
                             std::string_view de, std::string_view it) {
    return Labels{en, fr, es, de, it}[Index(active)];
}
inline unsigned MessageLanguage() {
    if (europe) {
        constexpr unsigned message_indices[]{2, 4, 6, 3, 8};
        return message_indices[Index(active)];
    }
    return active==2?5:active==5?7:1;
}
inline std::u16string_view Menu(unsigned language) {
    if(europe) {
        constexpr std::u16string_view menus[]{u"02_EU_ENGLISH",u"04_EU_FRENCH",u"06_EU_SPANISH",u"03_EU_GERMAN",u"08_EU_ITALIAN"};
        return menus[Index(language)];
    }
    return language==2?u"05_US_FRENCH":language==5?u"07_US_SPANISH":u"01_US_ENGLISH";
}
inline std::string_view Suffix(unsigned language) {
    if (europe) {
        constexpr std::string_view suffixes[]{"euen", "eufr", "eusp", "euge", "euit"};
        return suffixes[Index(language)];
    }
    return language==2?"usfr":language==5?"ussp":"usen";
}
inline auto Join() {return Pick("Join room","Rejoindre","Unirse","Beitreten","Unisciti");}
inline auto Host(bool stop) {return stop?Pick("Stop hosting","Fermer le salon","Cerrar sala","Raum schließen","Chiudi stanza"):
    Pick("Host room","Créer un salon","Crear sala","Raum erstellen","Crea stanza");}
inline auto Randomizer(bool on) {return on?Pick("Randomizer on","Aléatoire : oui","Aleatorio: sí","Zufall: an","Casuale: sì"):
    Pick("Randomizer off","Aléatoire : non","Aleatorio: no","Zufall: aus","Casuale: no");}
}
