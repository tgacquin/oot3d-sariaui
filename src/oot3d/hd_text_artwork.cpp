// SPDX-License-Identifier: GPL-2.0-or-later
#include "oot3d/hd_text_artwork.h"
#include "oot3d/hd_text.h"
#include "video_core/texture/texture_decode.h"
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QtEndian>
#include <unordered_map>

namespace OOT3D::HDText {
namespace {
constexpr int Scale = HDFont::Scale;
constexpr std::uint64_t CounterSheetHash = 0x8bb3ca4167a3a3daULL; // num_all00.ctxb
struct Sprite {
    QPoint position;
    int offset, length;
};
struct Layer {
    Category category;
    QRegion clear;
    Sprite ink, face;
    bool routed_only;
    Sprite background{};
};
struct Sheet {
    unsigned width, height, format, mask{};
    std::vector<Layer> layers;
};
struct Library {
    QByteArray bytes;
    std::unordered_map<std::uint64_t,Sheet> sheets;
    Library() {
        QFile file(":/oot3d/text/artwork.bin");
        if (!file.open(QIODevice::ReadOnly)) return;
        bytes = file.readAll();
        if (bytes.size() < 4) return;
        const auto length = qFromLittleEndian<quint32>(bytes.constData());
        if (length > bytes.size() - 4) return;
        const auto table = QJsonDocument::fromJson(QByteArray::fromRawData(bytes.constData()+4,length)).object();
        const auto sprite = [length](QJsonArray a) -> Sprite {
            return {{a[0].toInt(),a[1].toInt()},int(length)+4+a[2].toInt(),a[3].toInt()};
        };
        for (auto it=table.begin(); it!=table.end(); ++it) {
            const auto a=it.value().toArray();
            Sheet sheet{unsigned(a[0].toInt()),unsigned(a[1].toInt()),unsigned(a[2].toInt())};
            for (auto value : a[3].toArray()) {
                const auto obj=value.toObject();
                const auto id=obj["type"].toString();
                if (id.isEmpty()) continue;
                const auto found=std::find(ids.begin(),ids.end(),id);
                if (found==ids.end()) continue;
                const auto cat=static_cast<Category>(found-ids.begin());
                Layer layer{cat,{},sprite(obj["ink"].toArray()),sprite(obj["face"].toArray()),obj["routed"].toBool()};
                if (obj.contains("background"))
                    layer.background = sprite(obj["background"].toArray());
                for (auto box : obj["clear"].toArray()) {
                    const auto rect=box.toArray();
                    const QRect cell(rect[0].toInt()*Scale,rect[1].toInt()*Scale,
                                     rect[2].toInt()*Scale,rect[3].toInt()*Scale);
                    layer.clear |= cell;
                }
                sheet.mask |= 1u << cat;
                sheet.layers.push_back(std::move(layer));
            }
            sheets.emplace(it.key().toULongLong(nullptr,16),std::move(sheet));
        }
        sheets.emplace(ArcheryScoreHash,Sheet{256,32,13,1u<<Numbers,{}});
    }
    QImage Decode(const Sprite& s) const {
        if (s.offset<0 || s.length<=0 || s.offset>bytes.size()-s.length) return {};
        return QImage::fromData(reinterpret_cast<const uchar*>(bytes.constData()+s.offset),s.length,"PNG");
    }
};
const Library& Art() { static const Library art; return art; }

bool Paint(QPainter& p, const Layer& layer) {
    const auto border=borders[layer.category].load();
    const bool baked=border==authored_border[layer.category];
    const auto& sprite=baked ? layer.ink : layer.face;
    const auto image=Art().Decode(sprite);
    if (image.isNull()) return false;
    p.save();
    p.setClipRegion(layer.clear);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(layer.clear.boundingRect(),Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    if (!baked && layer.background.length) {
        const auto background = Art().Decode(layer.background);
        if (background.isNull()) { p.restore(); return false; }
        p.drawImage(layer.background.position,background);
    }
    if (!baked && border>0) {
        QImage shadow=image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        QPainter color(&shadow);
        color.setCompositionMode(QPainter::CompositionMode_SourceIn);
        color.fillRect(shadow.rect(),Qt::black);
        color.end();
        const double radius=Scale*border/10.;
        const int samples=std::max(12,int(std::ceil(radius*7)));
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        for (int i=0;i<samples;++i) {
            const double angle=6.283185307179586*i/samples;
            p.drawImage(QPointF(sprite.position)+QPointF(radius*std::cos(angle),radius*std::sin(angle)),shadow);
        }
    }
    p.drawImage(sprite.position,image);
    p.restore();
    return true;
}

// Build the floating score cells from the same white Days One bank used by
// the HUD. Paint once per cached sheet so custom outlines follow the counters.
bool PaintArcheryScores(QPainter& painter,QRegion& selected_cells) {
    const auto bank=Art().sheets.find(CounterSheetHash);
    if (bank==Art().sheets.end()) return false;
    const auto& layers=bank->second.layers;
    const auto digits=std::find_if(layers.begin(),layers.end(),[](const Layer& l) {
        return l.category==Numbers && l.routed_only;
    });
    if (digits==layers.end()) return false;
    QImage row(120*Scale,15*Scale,QImage::Format_ARGB32_Premultiplied);
    row.fill(Qt::transparent);
    QPainter source(&row);
    source.translate(0,-24*Scale);
    if (!Paint(source,*digits)) return false;
    source.end();

    const QRect labels(0,0,192*Scale,32*Scale);
    selected_cells |= labels;
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(labels,Qt::transparent);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    // The native 64x32 cells have a 26px high outline. Tighten the narrower
    // leading 1 and keep the fourth (unused) cell untouched.
    const auto digit=[&](int value,int center) {
        painter.drawImage(QRectF((center-11)*Scale,3.25*Scale,22*Scale,27.5*Scale),
                          row,QRectF(value*12*Scale,0,12*Scale,15*Scale));
    };
    digit(3,23); digit(0,41);
    digit(6,87); digit(0,105);
    digit(1,142); digit(0,158); digit(0,176);
    return true;
}

void PaintMediumAmmoDigits(QImage& sheet) {
    // All four tall counter banks use 12-wide cells. Align the medium ammo row
    // with the native baseline, preserving its digit shapes and outline.
    struct Bank { int x,y,ammo_y; Qt::GlobalColor color; };
    constexpr Bank banks[]={{0,60,24,Qt::white},{0,84,42,Qt::green},{128,60,24,Qt::red},{0,108,24,Qt::yellow}};
    constexpr int width=120*Scale;
    for (const auto bank : banks) {
        // Draw the separator at its final proportions so its outline is equally
        // thick on all sides. Each timer color uses the same native 8px advance.
        const QRect cell((bank.x+120)*Scale,bank.y*Scale,8*Scale,20*Scale);
        {
            QPainter painter(&sheet);
            painter.setClipRect(cell);
            painter.setCompositionMode(QPainter::CompositionMode_Source);
            painter.fillRect(cell,Qt::transparent);
            painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            const auto dots=[&](QColor color,double radius) {
                painter.setBrush(color);
                for(double y : {7.75,14.0})
                    painter.drawEllipse(QPointF(cell.x()+4*Scale,cell.y()+y*Scale),radius*Scale,radius*Scale);
            };
            const double border=borders[Numbers].load()/10.;
            // Match the 75% face weight of the baked Days One counters.
            constexpr double radius=1.35 - 2.2 * .25 / 2;
            if(border>0)dots(Qt::black,radius+border);
            dots(bank.color,radius);
        }
        for (int y=0;y<20*Scale;++y) {
            auto* dst=sheet.scanLine(bank.y*Scale+y)+4*bank.x*Scale;
            const int glyph_y=y-3*Scale;
            if (glyph_y<0 || glyph_y>=15*Scale) {
                std::fill_n(dst,4*width,0);
                continue;
            }
            std::copy_n(sheet.constScanLine(bank.ammo_y*Scale+glyph_y),4*width,dst);
            if (bank.x==128 || bank.y==108) {
                // Red and yellow faces share the white bank's coverage.
                for (int x=0;x<width;++x) {
                    if (bank.x==128) dst[4*x+1]=std::min<unsigned char>(dst[4*x+1],8);
                    dst[4*x+2]=std::min<unsigned char>(dst[4*x+2],6);
                }
            }
        }
    }
}
}

std::vector<std::uint8_t> ResizeForUpload(std::span<const std::uint8_t> rgba,
    unsigned native_width, unsigned native_height, float scale, bool overlay) {
    const unsigned width = native_width * Scale, height = native_height * Scale;
    if (rgba.size() != size_t(width) * height * 4 || !width || !height) return {};
    const QImage source(rgba.data(), width, height, width * 4, QImage::Format_RGBA8888);
    auto output = source.convertToFormat(QImage::Format_ARGB32_Premultiplied)
                      .scaled(qRound(native_width * scale), qRound(native_height * scale),
                              Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                      .convertToFormat(QImage::Format_RGBA8888);
    if (overlay) {
        // Filtering transparent texels erases the pack-selection tag. Restore it
        // from the source cell at each output texel's center, including at 1.5x.
        for (int y = 0; y < output.height(); ++y) {
            const auto* src = source.constScanLine((2*y+1) * height / (2*output.height()));
            auto* dst = output.scanLine(y);
            for (int x = 0; x < output.width(); ++x, dst += 4) {
                const auto* center = src + 4 * ((2*x+1) * width / (2*output.width()));
                if (center[3] == 0 && center[1] == 1)
                    std::copy_n(center, 4, dst);
            }
        }
    }
    return {output.constBits(), output.constBits()+output.sizeInBytes()};
}

unsigned CandidateBytes(const HDFont::Descriptor& d) {
    if (d.width==256) {
        if (d.format==13 && d.height==32) return d.width*d.height;
        if (d.format==4 && (d.height==256 || d.height==128)) return d.width*d.height*2;
        if (d.format==5 && (d.height==32 || d.height==64)) return d.width*d.height*2;
        if (d.format==0 && d.height==512) return d.width*d.height*4;
    }
    if (d.format==13 && d.height==256 && (d.width==256 || d.width==512)) return d.width*d.height;
    return 0;
}

unsigned SheetMask(const HDFont::Descriptor& d, std::uint64_t hash) {
    const auto& sheets=Art().sheets;
    const auto it=sheets.find(hash);
    if (it==sheets.end()) return 0;
    const auto& s=it->second;
    return s.width==d.width && s.height==d.height && s.format==d.format ? s.mask : 0;
}

std::vector<std::uint8_t> RenderSheet(const HDFont::Descriptor& d, std::uint64_t hash,
    std::span<const std::uint8_t> tiled, unsigned selected, bool backdrop, NumberUse numbers, bool overlay) {
    if (!(selected & SheetMask(d,hash)) || tiled.size()!=CandidateBytes(d)) return {};
    const auto& sheet=Art().sheets.at(hash);
    Pica::Texture::TextureInfo info{};
    info.width=d.width; info.height=d.height;
    info.format=Pica::TexturingRegs::TextureFormat(d.format);
    info.SetDefaultStride();
    QImage base(d.width,d.height,QImage::Format_RGBA8888);
    for (unsigned y=0;y<d.height;++y) {
        auto* line=base.scanLine(y);
        for (unsigned x=0;x<d.width;++x) {
            const auto px=Pica::Texture::LookupTexture(tiled.data(),x,y,info);
            *line++=px.r(); *line++=px.g(); *line++=px.b(); *line++=px.a();
        }
    }
    QImage out=base.scaled(d.width*Scale,d.height*Scale,Qt::IgnoreAspectRatio,Qt::SmoothTransformation)
                   .convertToFormat(QImage::Format_RGBA8888);
    QPainter painter(&out);
    QRegion selected_cells;
    if (hash==ArcheryScoreHash && !PaintArcheryScores(painter,selected_cells)) return {};
    for (const auto& layer : sheet.layers) {
        if ((layer.routed_only && numbers==NumberUse::Sheet) || !(selected & (1u<<layer.category))) continue;
        if (!Paint(painter,layer)) return {};
        if (overlay) selected_cells |= layer.clear;
    }
    if (backdrop) {
        const QRect swatch(251*Scale,3*Scale,2*Scale,2*Scale);
        painter.fillRect(swatch,Qt::white);
        if (overlay) selected_cells |= swatch;
    }
    painter.end();
    if (numbers==NumberUse::MediumAmmoDigits && (selected & (1u<<Numbers)) && hash==CounterSheetHash)
        PaintMediumAmmoDigits(out);
    out=out.mirrored(false,true);
    if (overlay) {
        // Mark untouched cells in straight RGBA, after premultiplication.
        // Transparent pixels inside a selected cell erase the pack's old text.
        const QRegion untouched=QRegion(out.rect()).subtracted(selected_cells);
        for (const QRect& rect : untouched) for (int y=rect.top(); y<=rect.bottom(); ++y) {
            auto* row=reinterpret_cast<quint32*>(out.scanLine(out.height()-1-y));
            std::fill_n(row+rect.x(),rect.width(),qToLittleEndian<quint32>(0x00000100));
        }
    }
    return {out.constBits(),out.constBits()+out.sizeInBytes()};
}
}
