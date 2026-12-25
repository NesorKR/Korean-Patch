#include <Geode/Geode.hpp>
#include <Geode/modify/ButtonSprite.hpp>

#include "../../core/TranslationContext.hpp"
#include "../../core/UntranslatedScanner.hpp"

#include <algorithm>

using namespace geode::prelude;

namespace {
void clampButtonLabelWidth(ButtonSprite* btn) {
    if (!btn || !btn->m_label || !btn->m_BGSprite) {
        return;
    }

    auto bgSize = btn->m_BGSprite->getContentSize();
    if (btn->m_absolute) {
        float maxTextWidth = std::max(
            10.f,
            (btn->m_width > 0.f ? std::min(btn->m_width, bgSize.width - 12.f) : bgSize.width - 16.f)
        );
        if (btn->m_label->getScaledContentSize().width > maxTextWidth) {
            float baseScale = btn->m_scale > 0.f ? btn->m_scale : 1.f;
            btn->m_label->limitLabelWidth(maxTextWidth, baseScale, 0.1f);
        }
        float maxTextHeight = std::max(8.f, bgSize.height - 6.f);
        float labelH = btn->m_label->getScaledContentSize().height;
        if (labelH > maxTextHeight && labelH > 0.f) {
            btn->m_label->setScale(btn->m_label->getScale() * (maxTextHeight / labelH));
        }
        return;
    }

    auto labelSize = btn->m_label->getScaledContentSize();
    float requiredW = std::max(btn->m_minWidth, labelSize.width) + 16.f;
    float requiredH = btn->m_height > 0.f
        ? btn->m_height
        : std::max(btn->m_label->getContentSize().height + 4.f, labelSize.height + 8.f);

    if (bgSize.width < requiredW - 0.5f || bgSize.height < requiredH - 0.5f) {
        cocos2d::CCSize newSize{
            std::max(bgSize.width, requiredW),
            std::max(bgSize.height, requiredH)
        };
        btn->m_BGSprite->setContentSize(newSize);
        btn->setContentSize(newSize);
        cocos2d::CCPoint center{newSize.width * 0.5f, newSize.height * 0.5f};
        btn->m_BGSprite->setPosition(center);
        btn->m_label->setPosition({
            center.x + btn->m_textOffset.x,
            center.y + btn->m_textOffset.y
        });
    } else if (btn->m_height > 0.f) {
        float maxTextHeight = std::max(8.f, bgSize.height - 6.f);
        if (labelSize.height > maxTextHeight && labelSize.height > 0.f) {
            btn->m_label->setScale(btn->m_label->getScale() * (maxTextHeight / labelSize.height));
        }
    }
}
} // namespace

// Translation and font replacement happen uniformly inside CCLabelBMFont hooks;
// ButtonSprite keeps the original font name for GD's own offset checks and only clamps button layout.
class $modify(KPButtonSpriteHook, ButtonSprite) {
    bool init(
        char const* caption,
        int width,
        int minWidth,
        float scale,
        bool absolute,
        char const* font,
        char const* bg,
        float height
    ) {
        if (kp::TranslationContext::inHook(kp::HookChannel::ButtonSprite)) {
            return ButtonSprite::init(caption, width, minWidth, scale, absolute, font, bg, height);
        }

        kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::ButtonSprite);
        if (!ButtonSprite::init(caption, width, minWidth, scale, absolute, font, bg, height)) {
            return false;
        }

        clampButtonLabelWidth(this);
        kp::UntranslatedScanner::get().requestScan();
        return true;
    }

    void setString(char const* text) {
        if (kp::TranslationContext::inHook(kp::HookChannel::ButtonSprite)) {
            ButtonSprite::setString(text);
            return;
        }

        {
            kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::ButtonSprite);
            ButtonSprite::setString(text);
        }

        clampButtonLabelWidth(this);
        kp::UntranslatedScanner::get().requestScan();
    }
};
