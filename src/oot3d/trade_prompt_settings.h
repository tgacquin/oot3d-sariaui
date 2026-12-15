// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <QSettings>
#include "oot3d/pause_prompt_layout.h"

namespace OOT3D::PausePrompts {
// A trade-test profile shares these editor keys with the normal development profile.
class TradePromptSettings {
public:
    explicit TradePromptSettings(QSettings& settings) : settings(settings) {}

    void Load(Layout& layout) {
        const auto read=[&](const char* key,float& value,float lo,float hi) {
            bool ok=false;
            const float stored=settings.value(Path(key),value).toFloat(&ok);
            if(ok && std::isfinite(stored))value=std::clamp(stored,lo,hi);
        };
        read("x",layout.trade.x,-400,400);
        read("y",layout.trade.y,-240,240);
        read("scale",layout.trade.scale,.1f,4);
        read("scale_x",layout.trade_scale_x,.1f,4);
        read("scale_y",layout.trade_scale_y,.1f,4);
        auto& shadow=layout.trade_shadow;
        read("shadow/width",shadow.width,.1f,4);
        read("shadow/height",shadow.height,.1f,4);
        read("shadow/opacity",shadow.opacity,0,1);
        read("shadow/x",shadow.x,-400,400);
        read("shadow/y",shadow.y,-240,240);
        previous=layout;
    }

    void Save(const Layout& layout) {
        bool changed=false;
        const auto write=[&](const char* key,float value,float old_value) {
            if(value==old_value)return;
            settings.setValue(Path(key),value);
            changed=true;
        };
        write("x",layout.trade.x,previous.trade.x);
        write("y",layout.trade.y,previous.trade.y);
        write("scale",layout.trade.scale,previous.trade.scale);
        write("scale_x",layout.trade_scale_x,previous.trade_scale_x);
        write("scale_y",layout.trade_scale_y,previous.trade_scale_y);
        const auto& shadow=layout.trade_shadow;
        const auto& old=previous.trade_shadow;
        write("shadow/width",shadow.width,old.width);
        write("shadow/height",shadow.height,old.height);
        write("shadow/opacity",shadow.opacity,old.opacity);
        write("shadow/x",shadow.x,old.x);
        write("shadow/y",shadow.y,old.y);
        if(changed) {
            settings.sync();
            if(settings.status()==QSettings::NoError)previous=layout;
        }
    }

private:
    static QString Path(const char* key) {return QStringLiteral("PausePrompts/trade/")+QString::fromLatin1(key);}
    QSettings& settings;
    Layout previous{};
};
}
