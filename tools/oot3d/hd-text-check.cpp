// SPDX-License-Identifier: GPL-2.0-or-later
#include "oot3d/hd_text_artwork.h"
#include "oot3d/hd_text_config.h"
#include "common/cityhash.h"
#include <QCoreApplication>
#include <QFile>
#include <QDir>
#include <QSettings>
#include <QTemporaryDir>
#include <bit>
#include <cassert>
#include <iostream>

using namespace OOT3D;
using namespace HDText;
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);
    assert(argc==2 || argc==3);
    QTemporaryDir temp;
    QSettings settings(temp.filePath("settings.ini"),QSettings::IniFormat);
    constexpr unsigned old_square = 1u << 3;
    constexpr unsigned retired = old_square | (1u << 10);
    assert(!(Mask(settings) & retired));
    assert(Mask(settings) & (1u << DungeonFloors));
    settings.setValue("HDText/categories", 1u << Map);
    settings.setValue("HDText/category_count", int(DungeonFloors));
    assert(Mask(settings) == ((1u << Map) | (1u << DungeonFloors)));
    SaveMask(settings, 1u << Map);
    assert(Mask(settings) == (1u << Map));
    // Existing profiles may have enabled every category, including both retired bits.
    settings.setValue("HDText/categories", 4095u);
    settings.setValue("HDText/category_count", 12);
    settings.setValue("HDText/border_square", 17);
    settings.setValue("HDText/border_save_choices", 16);
    assert(Mask(settings) == (4095u & ~retired));
    settings.setValue("HDText/categories", retired);
    assert(Mask(settings) == 0);
    SaveMask(settings, retired | (1u << 11));
    assert(settings.value("HDText/categories").toUInt() == (1u << 11));
    assert(Mask(settings) == (1u << DungeonFloors));
    Save(settings);
    assert(!settings.contains("HDText/border_square"));
    assert(!settings.contains("HDText/border_save_choices"));
    settings.clear();
    assert(ReadResolution(settings)==DefaultResolution);
    for (int i=0;i<int(Resolutions.size());++i) {
        resolution_index=i;
        Save(settings);
        assert(ReadResolution(settings)==i);
        resolution_index=DefaultResolution;
        Load(settings);
        assert(resolution_index==i);
    }
    settings.setValue("HDText/resolution",1.25);
    assert(ReadResolution(settings)==DefaultResolution);
    settings.clear();
    settings.setValue("HDText/categories",1u<<Area);
    assert(Mask(settings)==((1u<<Area)|(1u<<PauseLabels)));
    SaveMask(settings,1u<<Area);
    assert(Mask(settings)==(1u<<Area));
    settings.clear();
    settings.setValue("HDText/categories",0);
    assert(Mask(settings)==0);
    settings.clear();
    settings.setValue("Graphics/font_mode",HDFont::Heavy);
    Load(settings);
    assert(Active(Standard) && HDFont::CurrentMode()==HDFont::Heavy && prefer_pack);
    assert(MayReplace(false) && !MayReplace(true));
    prefer_pack=false; assert(MayReplace(true));
    master=false; borders[Numbers]=0; Apply(); Save(settings);
    assert(!MayReplace(false) && !MayReplace(true));
    assert(!HDFont::enabled && !Active(Numbers));
    Load(settings); master=true; Apply();
    assert(HDFont::CurrentMode()==HDFont::Heavy && borders[Numbers]==0);
    borders[Numbers]=authored_border[Numbers];
    // USA and EUR use the same dedicated copy_nintendo.cmb sheet. Only
    // Standard may replace it, including when a custom pack is underneath.
    {
        constexpr HDFont::Descriptor credits{1,256,64,5};
        constexpr auto key=0xe05602e40f00dec3ULL;
        constexpr auto standard=1u<<Standard;
        assert(CandidateBytes(credits)==32768 && SheetMask(credits,key)==standard);
        assert(!SheetMask(credits,key^1) && !SheetMask({1,256,32,5},key));
        const std::vector<std::uint8_t> opaque(32768,255);
        assert(RenderSheet(credits,key,opaque,All & ~standard,false,NumberUse::Sheet).empty());
        const auto text=RenderSheet(credits,key,opaque,standard,false,NumberUse::Sheet);
        assert(text.size()==1024*256*4);
        assert(text==RenderSheet(credits,key,opaque,standard,false,NumberUse::Sheet,true));
        // The title model supplies the fade. Neither line should peak at opaque white.
        std::array<unsigned,2> ink{};
        for(int y=0;y<256;++y) for(int x=0;x<1024;++x) {
            const auto* pixel=text.data()+4*((255-y)*1024+x);
            if (!pixel[3]) continue;
            assert(x>=68 && x<948 && ((y>=30 && y<100) || (y>=136 && y<212)));
            assert(pixel[3]<=168);
            if (pixel[3]==168) {
                assert(pixel[0]>=253 && pixel[1]==255 && pixel[2]>=251 && pixel[2]<=253);
                ++ink[y>=128];
            }
        }
        assert(ink[0]>5000 && ink[1]>5000);
        // Measure the bowl without the upright. Each d should share the
        // lowercase height and baseline of the o on its own line.
        const auto bounds=[&](int left,int right,int top) {
            int first=256,last=-1;
            for(int y=top;y<top+128;++y) for(int x=left;x<right;++x) {
                if(text[4*((255-y)*1024+x)+3]<=84) continue;
                first=std::min(first,y);
                last=y;
            }
            assert(first<=last);
            return std::pair{first,last};
        };
        assert(bounds(848,876,0)==bounds(892,932,0)); // Nintendo
        const auto lower_o=bounds(120,159,128);
        assert(bounds(164,193,128)==lower_o && bounds(475,504,128)==lower_o); // Codeveloped
        for (float scale:Resolutions) {
            const auto scaled=ResizeForUpload(text,256,64,scale,true);
            assert(scaled.size()==size_t(256*64*4*scale*scale));
        }
    }
    // soft_number has three score cells and a blank fourth quarter. Check
    // the replacement independently of the ROM and any texture pack.
    {
        const HDFont::Descriptor score{1,256,32,13};
        const auto mask=1u<<Numbers;
        assert(CandidateBytes(score)==8192 && SheetMask(score,ArcheryScoreHash)==mask);
        assert(!SheetMask(score,ArcheryScoreHash^1));
        const std::vector<std::uint8_t> blank(8192);
        auto labels=RenderSheet(score,ArcheryScoreHash,blank,mask,false,NumberUse::Sheet,true);
        assert(labels.size()==1024*128*4);
        for (int cell=0;cell<4;++cell) {
            int strokes=0;
            bool previous=false,outline=false;
            for (int x=cell*256;x<(cell+1)*256;++x) {
                bool white=false;
                for (int y=0;y<128;++y) {
                    const auto* px=labels.data()+4*(y*1024+x);
                    assert((px[1]==1 && px[3]==0)==(cell==3));
                    white |= px[0]>220 && px[3]>220;
                    outline |= px[0]<20 && px[3]>220;
                }
                if (white && !previous) ++strokes;
                previous=white;
            }
            assert(strokes==(cell==3?0:cell==2?3:2) && outline==(cell!=3));
        }
        borders[Numbers]=0;
        assert(labels!=RenderSheet(score,ArcheryScoreHash,blank,mask,false,NumberUse::Sheet,true));
        borders[Numbers]=authored_border[Numbers];
    }
    QFile file(QFile::decodeName(argv[1]));
    assert(file.open(QIODevice::ReadOnly));
    const auto raw=file.readAll().mid(72);
    std::span bytes{reinterpret_cast<const std::uint8_t*>(raw.constData()),size_t(raw.size())};
    const auto hash=Common::CityHash64(raw.constData(),raw.size());
    const HDFont::Descriptor desc{1,256,128,4};
    assert(CandidateBytes(desc)==bytes.size());
    assert(SheetMask(desc,hash)==(1u<<Numbers));
    assert(SheetMask(desc,hash^1)==0);
    auto standard=RenderSheet(desc,hash,bytes,1u<<Numbers,false,NumberUse::Sheet);
    assert(RenderSheet(desc,hash,bytes,old_square,false,NumberUse::Sheet).empty());
    assert(RenderSheet(desc,hash,bytes,old_square|(1u<<Numbers),false,NumberUse::Sheet)==standard);
    auto routed=RenderSheet(desc,hash,bytes,1u<<Numbers,true,NumberUse::HUD);
    constexpr int width=256*4,height=128*4;
    assert(standard.size()==width*height*4 && routed.size()==standard.size());
    const auto row=[&](const auto& pixels,int y){return pixels.begin()+(height-1-y)*width*4;};
    auto counters=RenderSheet(desc,hash,bytes,1u<<Numbers,true,NumberUse::MediumAmmoDigits);
    assert(counters!=routed);
    // Compare the lower vertical strokes after the counter draw has chosen
    // its atlas row and applied its color. The 1 should read as heavily as the 4.
    for (const auto [x,y] : {std::pair{0,60},std::pair{0,84},std::pair{128,60},std::pair{0,108}}) {
        const auto scan=row(counters,y*4+54);
        auto stem=[&](int digit) {
            int width=0;
            for (int i=0;i<12*4;++i) {
                const auto px=scan+4*((x+digit*12)*4+i);
                if (std::max(px[0],px[1])*px[3]>=128*255) ++width;
            }
            return width;
        };
        assert(stem(1)==stem(4) && stem(4)>0);
    }
    // Read the native 01:11 timer cells from each bank. The digits must match
    // the rupee glyphs, and the two separator dots must stay distinct.
    for (const auto [bank_x,bank_y] : {std::pair{0,60},std::pair{0,84},std::pair{128,60},std::pair{0,108}}) {
        int dots=0, widest=0, original_width=0, dot_height=0, outline_width=0, outline_height=0;
        bool previous=false;
        for(int y=0;y<20*4;++y) {
            const auto width_at=[&](const auto& image) {
                const auto px=row(image,bank_y*4+y)+4*(bank_x+120)*4;
                int count=0;
                for(int x=0;x<8*4;++x)if(std::max(px[4*x],px[4*x+1])*px[4*x+3]>=128*255)++count;
                return count;
            };
            const int dot=width_at(counters);
            if(dot && !previous)++dots;
            if(dot && dots==1)++dot_height;
            if(y<11*4) {
                const auto* px=counters.data()+((height-1-bank_y*4-y)*width+(bank_x+120)*4)*4;
                int span=0;
                for(int x=0;x<8*4;++x)span+=px[x*4+3]>=128;
                outline_width=std::max(outline_width,span);
                outline_height+=span>0;
            }
            previous=dot!=0;
            widest=std::max(widest,dot);
            original_width=std::max(original_width,width_at(routed));
        }
        assert(dots==2 && widest>original_width);
        assert(std::abs(widest-dot_height)<=1 && std::abs(outline_width-outline_height)<=1);
    }
    for (int y=0;y<15*4;++y) for (const auto [src,dst] : {std::pair{24,63},std::pair{42,87}}) {
        const auto ammo=row(routed,src*4+y);
        assert(std::equal(ammo,ammo+120*4*4,row(counters,dst*4+y)));
    }
    assert(row(routed,4*4)[252*4*4+3]==255);
    assert(!std::equal(row(routed,8*4),row(routed,8*4)+120*4*4,row(standard,8*4)));
    // The plain sheet keeps native or pack artwork throughout the old square
    // banks. HUD draws still use their dedicated ammo and counter rows.
    const auto overlay=RenderSheet(desc,hash,bytes,1u<<Numbers,false,NumberUse::Sheet,true);
    const auto is_pack=[&](int x,int y) {
        auto pixel=row(overlay,y)+4*x;
        return pixel[0]==0 && pixel[1]==1 && pixel[2]==0 && pixel[3]==0;
    };
    assert(overlay.size()==standard.size());
    for (int y=0;y<60*4;++y) for (int x=0;x<width;++x) assert(is_pack(x,y));
    bool clear=false, ink=false;
    for (int y=60*4;y<80*4;++y) for (int x=0;x<12*4;++x) {
        const auto px=row(overlay,y)+4*x;
        assert(!is_pack(x,y));
        assert(std::equal(px,px+4,row(standard,y)+4*x) ||
               (px[3]==0 && row(standard,y)[4*x+3]==0));
        clear |= px[3]==0;
        ink |= px[3]==255;
    }
    assert(clear && ink);
    borders[Numbers]=0;
    const auto bare=RenderSheet(desc,hash,bytes,1u<<Numbers,false,NumberUse::Sheet);
    borders[Numbers]=authored_border[Numbers];
    int extra_coverage=0;
    for(int y=60*4;y<80*4;++y)for(int x=0;x<12*4;++x)
        extra_coverage+=row(standard,y)[4*x+3]-row(bare,y)[4*x+3];
    assert(extra_coverage>0);
    // Save and post-save sheets must always use the game's original artwork.
    constexpr std::array native_buttons{
        0x6d393ff8076fabf7ull,
        0xebfd04b0de72c7baull,
        0xa8f7c53fdef17704ull,
        0x299141e102169c45ull,
        0xf5f14d7bdc00c9c2ull,
        0x863b9391ffac02f6ull,
        0x019203ede050edbcull,
        0x93b88bfaef6d7e10ull,
        0x1c9e4575bf1ef0f8ull,
        0x52ecf9110962e751ull,
        0x6b97ae27a64d124eull,
    };
    for (auto key : native_buttons) {
        for (unsigned width : {256u, 512u})
            assert(SheetMask({1,width,256,13},key)==0);
    }
    if (argc==3) {
        QDir dir(QFile::decodeName(argv[2]));
        unsigned checked=0, categories_seen=0, badge_sheets=0;
        for (const auto& name : dir.entryList({"*.raw"},QDir::Files)) {
            // File names encode the descriptor, independently of the embedded table.
            const auto fields=name.chopped(4).split('-');
            assert(fields.size()==4);
            HDFont::Descriptor d{1,fields[0].toUInt(),fields[1].toUInt(),fields[2].toUInt()};
            QFile input(dir.filePath(name)); assert(input.open(QIODevice::ReadOnly));
            auto data=input.readAll();
            auto key=Common::CityHash64(data.constData(),data.size());
            assert(key==fields[3].toULongLong(nullptr,16));
            if (std::find(native_buttons.begin(), native_buttons.end(), key) != native_buttons.end())
                continue;
            auto mask=SheetMask(d,key); assert(mask);
            std::span native{reinterpret_cast<const std::uint8_t*>(data.constData()),size_t(data.size())};
            auto result=RenderSheet(d,key,native,mask,false,NumberUse::Sheet);
            assert(result.size()==d.width*d.height*64 && std::any_of(result.begin(),result.end(),[](auto c){return c!=0;}));
            // Check each localized Days One cell independently. A nonempty sheet
            // can still hide a missing name, digit or separator.
            auto check_label = [&](int left, int top, int w, int h, bool heading = false) {
                assert(left + w <= d.width && top + h <= d.height);
                bool face = false, rim = false;
                for (int y = top * 4; y < (top + h) * 4; ++y) {
                    for (int x = left * 4; x < (left + w) * 4; ++x) {
                        const auto* px = result.data() + 4 * ((d.height * 4 - 1 - y) * d.width * 4 + x);
                        if (px[3] < 240) continue;
                        face |= heading ? (px[0] == 70 && px[1] == 53 && px[2] == 35) : px[0] > 230;
                        rim |= px[0] < 20;
                    }
                }
                assert(face && rim == !heading);
            };
            if (mask & (1u << Map)) {
                assert(borders[Map] == 15 && authored_border[Map] == 15);
                for (int i = 0; i < 12; ++i)
                    check_label(i < 4 ? 320 : 416, (i < 4 ? i : i - 4) * 32, 96, 32);
            }
            if (mask & (1u << Heading)) {
                assert(borders[Heading] == 0 && authored_border[Heading] == 0);
                check_label(152, 176, 96, 9, true);
                // Keep accents and baselines clear of the native heading crop.
                for (int y : {176 * 4, 185 * 4 - 3, 185 * 4 - 2, 185 * 4 - 1}) {
                    for (int x = 152 * 4; x < 248 * 4; ++x) {
                        const auto offset = 4 * ((d.height * 4 - 1 - y) * d.width * 4 + x);
                        assert(result[offset + 3] == 0);
                    }
                }
            }
            if ((mask & (1u << Numbers)) && d.width == 512) {
                assert(borders[Numbers] == 13 && authored_border[Numbers] == 13);
                for (int i = 0; i < 12; ++i)
                    check_label(336 + (i % 10) * 12, i < 10 ? 208 : 232, 12, 21);
            }
            if (mask & (1u << Prompts)) {
                assert(d.width == 256 && d.height == 256);
                assert(borders[Prompts] == 15 && authored_border[Prompts] == 15);
                const auto prompts = RenderSheet(d, key, native, 1u << Prompts, false, NumberUse::Sheet, true);
                const auto pixel = [&](int x, int y) {
                    return prompts.data() + 4 * ((d.height * 4 - 1 - y) * d.width * 4 + x);
                };
                // The action words and the 1–8 strip share the same outlined lettering.
                for (int col = 0; col < 4; ++col) {
                    const int left = col == 3 ? 207 : col * 64;
                    const int right = col == 3 ? 241 : left + 64;
                    const int rows = col == 3 ? 8 : col == 2 ? 5 : 9;
                    for (int row = 0; row < rows; ++row) {
                        const int top = 94 + row * 18;
                        bool face = false, rim = false;
                        for (int y = top * 4; y < (top + 18) * 4; ++y) {
                            for (int x = left * 4; x < right * 4; ++x) {
                                const auto* p = pixel(x, y);
                                // The action mesh insets both UV edges by half a native texel.
                                // Leave that space plus a filtering sample around localized words.
                                if (col < 3 && (x < left * 4 + 3 || x >= right * 4 - 3))
                                    assert(p[3] == 0);
                                face |= p[0] > 230 && p[3] > 240;
                                rim |= p[0] < 20 && p[3] > 240;
                            }
                        }
                        assert(face && rim);
                    }
                }
                // Leave the pack's clock, Game Over and adjacent artwork untouched.
                for (auto [x,y] : {std::pair{240, 36}, std::pair{60, 70}, std::pair{206, 96}}) {
                    const auto* p = pixel(x * 4, y * 4);
                    assert(p[1] == 1 && p[3] == 0);
                }
            }
            if (mask & (1u << DungeonFloors)) {
                assert(d.width == 512 && d.height == 256 && d.format == 13);
                const auto floors = RenderSheet(d, key, native, 1u << DungeonFloors, false, NumberUse::Sheet, true);
                for (float scale : Resolutions) {
                    const auto image = scale == HDFont::Scale ? floors :
                        ResizeForUpload(floors, d.width, d.height, scale, true);
                    const int width = d.width * scale, height = d.height * scale;
                    auto pixel = [&](int x, int y) {
                        return image.data() + 4 * ((height - 1 - y) * width + x);
                    };
                    for (int row = 0; row < 10; ++row) {
                        bool face = false, outline = false;
                        for (int y = row * 22 * scale; y < (row + 1) * 22 * scale; ++y) {
                            for (int x = 64 * scale; x < 96 * scale; ++x) {
                                const auto* p = pixel(x, y);
                                face |= p[0] > 200 && p[3] > 200;
                                outline |= p[0] < 30 && p[3] > 200;
                            }
                        }
                        assert(face && outline);
                    }
                    // The neighboring stone, dungeon title and small key belong to the texture pack.
                    for (auto [x, y] : {std::pair{63, 10}, std::pair{96, 96}, std::pair{500, 55}, std::pair{80, 220}}) {
                        const auto* p = pixel(x * scale, y * scale);
                        assert(p[1] == 1 && p[3] == 0);
                    }
                }
            }
            if (mask & (1u<<PauseLabels)) {
                ++badge_sheets;
                auto badges=RenderSheet(d,key,native,1u<<PauseLabels,false,NumberUse::Sheet,true);
                for (float scale : Resolutions) {
                    const auto image = scale==HDFont::Scale ? badges :
                        ResizeForUpload(badges,d.width,d.height,scale,true);
                    unsigned w=d.width*scale,h=d.height*scale;
                    assert(image.size()==w*h*4);
                    const auto pixel=[&](int x,int y) {
                        return image.data()+4*((h-1-unsigned(y*scale))*w+unsigned(x*scale));
                    };
                    // The map, items and gear plaques carry red, blue and green.
                    for (auto [cx,top,channel] : {std::tuple{192,32,0},std::tuple{52,0,2},std::tuple{64,32,1}}) {
                        int colored=0;
                        for (int y=top+3;y<top+26;++y) for (int x=cx-28;x<cx+28;++x) {
                            auto px=pixel(x,y);
                            colored+=px[3]>150 && px[channel]>px[(channel+1)%3]+60 &&
                                     px[channel]>px[(channel+2)%3]+60;
                        }
                        assert(colored>100);
                    }
                    auto untouched=pixel(160,178);
                    assert(untouched[1]==1 && untouched[3]==0);
                    auto erased=pixel(52,30);
                    assert(erased[1]==0 && erased[3]==0);
                }
                borders[PauseLabels]=0;
                auto bare=RenderSheet(d,key,native,1u<<PauseLabels,false,NumberUse::Sheet,true);
                assert(badges!=bare);
                const auto blue=4*((d.height*4-1-24*4)*d.width*4+12*4);
                assert(bare[blue+2]>140 && bare[blue+3]>150);
                assert(std::equal(badges.begin()+blue,badges.begin()+blue+4,bare.begin()+blue));
                borders[PauseLabels]=authored_border[PauseLabels];
            }
            categories_seen |= mask; ++checked;
        }
        // Some ROM exports only contain CTXB sheets and omit model textures.
        assert((categories_seen | (1u<<Standard))==All && badge_sheets==5 && checked>0);
        std::cout<<"Rendered "<<checked<<" distinct atlas textures across all "<<std::popcount(categories_seen)<<" artwork categories.\n";
    }
    std::cout<<"HUD text migration, persistence, number layers, zero border and backdrop passed.\n";
}
