#include "SidePanels.h"
#include "AppLookAndFeel.h"
#include "AppIcons.h"
#include "../Core/StylePresets.h"
#include "../Core/PresetStore.h"
#include <algorithm>
#include <memory>
#include <vector>

namespace ms
{

namespace
{

//==============================================================================
// 画廊尺寸常量（与「添加效果」画廊保持同一套版式）
//==============================================================================
constexpr int galleryWidth        = 760;
constexpr int galleryPadX         = 24;
constexpr int galleryPadTop       = 20;
constexpr int galleryHeaderHeight = 40;
constexpr int galleryTabsGap      = 14;
constexpr int galleryTabHeight    = 28;
constexpr int galleryContentTop   = galleryPadTop + galleryHeaderHeight + galleryTabsGap + galleryTabHeight + 16;
constexpr int galleryBottomPad    = 24;
constexpr int sectionHeaderHeight = 24;
constexpr int sectionHeaderGap    = 10;
constexpr int sectionGap          = 24;
constexpr int emptyStateHeight    = 64;

constexpr int gridColumns   = 3;
constexpr int gridGap       = 12;
constexpr int gridCardWidth = (galleryWidth - galleryPadX * 2 - gridGap * (gridColumns - 1)) / gridColumns;
constexpr int cardHeight    = 64;

int measureTextWidth (const juce::Font& font, const juce::String& text)
{
    return juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, text));
}

juce::String backgroundModeLabel (Theme::BackgroundMode mode)
{
    switch (mode)
    {
        case Theme::BackgroundMode::none:   return "无背景";
        case Theme::BackgroundMode::image:  return "背景图";
        case Theme::BackgroundMode::video:  return "视频背景";
        case Theme::BackgroundMode::gradient:
        default:                            return "自定义颜色";
    }
}

/** 卡片左侧的迷你配色预览：背景渐变 + 主色 / 次色圆点。 */
void drawThemePreviewTile (juce::Graphics& g, juce::Rectangle<float> tile,
                           juce::Colour backgroundTop, juce::Colour backgroundBottom,
                           juce::Colour accent, juce::Colour accent2)
{
    const float radius = 10.0f;
    const juce::Graphics::ScopedSaveState saveState (g);

    juce::Path clip;
    clip.addRoundedRectangle (tile, radius);
    g.reduceClipRegion (clip);

    g.setGradientFill (juce::ColourGradient (backgroundTop, tile.getCentreX(), tile.getY(),
                                             backgroundBottom, tile.getCentreX(), tile.getBottom(), false));
    g.fillRect (tile);

    // 主色柔光铺底，提升深色背景下的层次
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.35f), tile.getCentreX(), tile.getBottom(),
                                             accent.withAlpha (0.0f), tile.getCentreX(), tile.getY(), false));
    g.fillRect (tile);

    g.setColour (accent2);
    g.fillEllipse (tile.getRight() - tile.getWidth() * 0.52f,
                   tile.getY() + tile.getHeight() * 0.44f,
                   tile.getWidth() * 0.34f, tile.getWidth() * 0.34f);

    g.setColour (accent);
    g.fillEllipse (tile.getX() + tile.getWidth() * 0.20f,
                   tile.getY() + tile.getHeight() * 0.22f,
                   tile.getWidth() * 0.44f, tile.getWidth() * 0.44f);

    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRect (tile.withHeight (tile.getHeight() * 0.5f));

    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawRoundedRectangle (tile.reduced (0.5f), radius, 1.0f);
}

//==============================================================================
// 预设卡片按钮（配色预览磁贴 + 名称 + 说明），已保存预设卡片右侧附带删除按钮
//==============================================================================
class PresetCard final : public juce::Button
{
public:
    enum class Kind
    {
        style,        // 内置一键风格
        saveCurrent,  // 把当前外观保存为预设
        savedPreset   // 已保存预设
    };

    PresetCard (Kind kindToUse, const juce::String& title, const juce::String& description,
                juce::Colour backgroundTop, juce::Colour backgroundBottom,
                juce::Colour accentColour, juce::Colour accent2Colour,
                std::function<void()> onDelete = {})
        : juce::Button (title),
          kind (kindToUse),
          baseTitle (title),
          descriptionText (description),
          topColour (backgroundTop),
          bottomColour (backgroundBottom),
          accent (accentColour),
          accent2 (accent2Colour)
    {
        setWantsKeyboardFocus (false);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setClickingTogglesState (false);

        if (onDelete != nullptr)
        {
            deleteButton = std::make_unique<IconButton> ("删除", IconGlyph::trash, IconButton::Style::ghost);
            deleteButton->setIconSize (14.0f);
            deleteButton->setTooltip ("删除预设「" + title + "」");
            deleteButton->onClick = std::move (onDelete);
            addAndMakeVisible (*deleteButton);
        }
    }

    void resized() override
    {
        if (deleteButton != nullptr)
            deleteButton->setBounds (getRight() - 34, (getHeight() - 28) / 2, 28, 28);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

        if (bounds.isEmpty())
            return;

        const float radius = 12.0f;

        auto top = juce::Colour (0xff131f35);
        auto bottom = juce::Colour (0xff0e1729);
        const float tint = kind == Kind::saveCurrent ? 0.08f : 0.12f;
        top = top.interpolatedWith (accent, tint);
        bottom = bottom.interpolatedWith (accent, tint * 0.6f);

        if (down)
        {
            top = top.darker (0.12f);
            bottom = bottom.darker (0.12f);
        }
        else if (highlighted)
        {
            top = top.brighter (0.07f);
            bottom = bottom.brighter (0.05f);
        }

        g.setGradientFill (juce::ColourGradient (top, bounds.getCentreX(), bounds.getY(),
                                                 bottom, bounds.getCentreX(), bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, radius);

        // 顶部柔和高光
        {
            const juce::Graphics::ScopedSaveState saveState (g);
            juce::Path clip;
            clip.addRoundedRectangle (bounds, radius);
            g.reduceClipRegion (clip);

            const auto highlightHeight = bounds.getHeight() * 0.55f;
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.05f),
                                                     bounds.getCentreX(), bounds.getY(),
                                                     juce::Colours::white.withAlpha (0.0f),
                                                     bounds.getCentreX(), bounds.getY() + highlightHeight, false));
            g.fillRect (bounds.withHeight (highlightHeight));
        }

        // 描边
        const auto border = highlighted ? accent.withAlpha (0.65f)
                            : kind == Kind::saveCurrent ? accent.withAlpha (0.42f)
                                                        : juce::Colour (0xff233350);
        g.setColour (border);
        g.drawRoundedRectangle (bounds, radius, highlighted ? 1.3f : 1.0f);

        // 配色预览磁贴
        const auto tile = juce::Rectangle<float> (36.0f, 36.0f)
                              .withX (bounds.getX() + 11.0f)
                              .withY (bounds.getCentreY() - 18.0f);
        drawThemePreviewTile (g, tile, topColour, bottomColour, accent, accent2);

        // 名称与说明
        const float textX = tile.getRight() + 11.0f;
        const float rightReserve = deleteButton != nullptr ? 42.0f : 36.0f;
        const float textWidth = juce::jmax (0.0f, bounds.getRight() - rightReserve - textX);

        g.setColour (juce::Colours::white);
        g.setFont (uiFont (13.0f, true));
        g.drawText (baseTitle, juce::Rectangle<float> (textX, bounds.getY() + 12.0f, textWidth, 20.0f),
                    juce::Justification::centredLeft, true);

        g.setColour (ui::textMuted());
        g.setFont (uiFont (10.5f));
        g.drawText (descriptionText, juce::Rectangle<float> (textX, bounds.getY() + 34.0f, textWidth, 16.0f),
                    juce::Justification::centredLeft, true);

        // 右侧应用指示：悬停时点亮为实心箭头圆标（已保存预设由删除按钮占据右侧）
        if (deleteButton == nullptr)
        {
            const float badgeSize = 18.0f;
            const auto badge = juce::Rectangle<float> (badgeSize, badgeSize)
                                   .withCentre ({ bounds.getRight() - 12.0f - badgeSize * 0.5f, bounds.getCentreY() });
            const auto centre = badge.getCentre();
            const float r = badgeSize * 0.5f;

            juce::Path arrow;
            arrow.startNewSubPath (centre.x - r * 0.22f, centre.y - r * 0.34f);
            arrow.lineTo (centre.x + r * 0.34f, centre.y);
            arrow.lineTo (centre.x - r * 0.22f, centre.y + r * 0.34f);
            arrow.closeSubPath();

            if (highlighted)
            {
                g.setColour (accent);
                g.fillEllipse (badge);
                g.setColour (juce::Colour (0xff06202b));
                g.fillPath (arrow);
            }
            else
            {
                g.setColour (ui::textMuted().withAlpha (0.65f));
                g.drawEllipse (badge.reduced (0.8f), 1.2f);
                g.setColour (ui::textMuted());
                g.fillPath (arrow);
            }
        }
    }

private:
    Kind kind;
    juce::String baseTitle;
    juce::String descriptionText;
    juce::Colour topColour;
    juce::Colour bottomColour;
    juce::Colour accent;
    juce::Colour accent2;
    std::unique_ptr<IconButton> deleteButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetCard)
};

//==============================================================================
// 页签胶囊（全部 / 一键风格 / 我的预设），与「添加效果」画廊同款
//==============================================================================
class GalleryTabPill final : public juce::Button
{
public:
    GalleryTabPill (const juce::String& text, int count)
        : juce::Button (text + " " + juce::String (count)), title (text), countText (juce::String (count))
    {
        setWantsKeyboardFocus (false);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    int getPreferredWidth() const
    {
        const auto titleWidth = measureTextWidth (uiFont (12.5f, true), title);
        const auto countWidth = measureTextWidth (uiFont (11.0f, true), countText);
        return titleWidth + countWidth + 34;
    }

    void setActive (bool shouldBeActive)
    {
        if (active == shouldBeActive)
            return;

        active = shouldBeActive;
        repaint();
    }

    bool isActive() const noexcept { return active; }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

        if (bounds.isEmpty())
            return;

        const float radius = bounds.getHeight() * 0.5f;

        if (active)
        {
            juce::ColourGradient fill (juce::Colour (0xff1e5673), bounds.getX(), bounds.getY(),
                                       juce::Colour (0xff153a54), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill (fill);
            g.fillRoundedRectangle (bounds, radius);
            g.setColour (ui::accent().withAlpha (0.85f));
            g.drawRoundedRectangle (bounds, radius, 1.2f);
        }
        else
        {
            g.setColour (down ? juce::Colour (0xff101c30)
                              : (highlighted ? juce::Colour (0xff142036) : juce::Colour (0xff0d1626)));
            g.fillRoundedRectangle (bounds, radius);
            g.setColour (highlighted ? juce::Colour (0xff3d6d8f) : juce::Colour (0xff263550));
            g.drawRoundedRectangle (bounds, radius, 1.0f);
        }

        const auto titleFont = uiFont (12.5f, active);
        const auto countFont = uiFont (11.0f, active);
        const float titleWidth = juce::GlyphArrangement::getStringWidth (titleFont, title);
        const float countWidth = juce::GlyphArrangement::getStringWidth (countFont, countText);
        const float textX = bounds.getX() + 13.0f;

        g.setFont (titleFont);
        g.setColour (active ? juce::Colour (0xffeffdff) : (highlighted ? juce::Colours::white : ui::textSecondary()));
        g.drawText (title, juce::Rectangle<float> (textX, bounds.getY(), titleWidth + 4.0f, bounds.getHeight()),
                    juce::Justification::centredLeft, false);

        g.setFont (countFont);
        g.setColour (active ? juce::Colour (0xccbde9f2) : ui::textMuted());
        g.drawText (countText, juce::Rectangle<float> (textX + titleWidth + 5.0f, bounds.getY(),
                                                       countWidth + 4.0f, bounds.getHeight()),
                    juce::Justification::centredLeft, false);
    }

private:
    juce::String title;
    juce::String countText;
    bool active = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GalleryTabPill)
};

//==============================================================================
// 风格与预设画廊
//==============================================================================
class PresetGalleryComponent final : public juce::Component
{
public:
    PresetGalleryComponent (PresetStore& storeToUse, Theme& themeToUse, VisualizerRenderer& rendererToUse,
                            std::function<void (const juce::String&)> onAppliedCallback,
                            std::function<void (const juce::String&)> onStatusCallback)
        : presetStore (storeToUse),
          theme (themeToUse),
          renderer (rendererToUse),
          onApplied (std::move (onAppliedCallback)),
          onStatusMessage (std::move (onStatusCallback))
    {
        rebuild();
    }

    void paint (juce::Graphics& g) override
    {
        ui::drawPageBackground (g, (float) getWidth(), (float) getHeight());

        // —— 头部：图标胶囊 + 标题 + 副标题 + 当前层数 ——
        const auto iconTile = juce::Rectangle<float> (36.0f, 36.0f).withPosition ((float) galleryPadX, (float) galleryPadTop);
        g.setColour (ui::accentViolet().withAlpha (0.16f));
        g.fillRoundedRectangle (iconTile, 10.0f);
        g.setColour (ui::accentViolet().withAlpha (0.55f));
        g.drawRoundedRectangle (iconTile.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (ui::accentViolet());
        g.fillPath (createIconPath (IconGlyph::sparkle, iconTile.reduced (9.0f)));

        g.setColour (ui::textPrimary());
        g.setFont (uiFont (17.0f, true));
        g.drawText ("风格与预设", galleryPadX + 48, galleryPadTop - 3, 260, 24, juce::Justification::centredLeft, false);

        g.setColour (ui::textMuted());
        g.setFont (uiFont (11.5f));
        g.drawText ("一键风格与已保存预设集中管理 · 点击卡片立即应用", galleryPadX + 48, galleryPadTop + 21,
                    480, 16, juce::Justification::centredLeft, false);

        {
            const auto layerCount = (int) renderer.getLayers().size();
            const auto countLabel = "当前 " + juce::String (layerCount) + " 层";
            const auto countFont = uiFont (11.5f, true);
            const auto textWidth = juce::GlyphArrangement::getStringWidth (countFont, countLabel);
            const auto pill = juce::Rectangle<float> (textWidth + 42.0f, 26.0f)
                                  .withRightX ((float) galleryWidth - galleryPadX)
                                  .withY ((float) galleryPadTop + 5.0f);

            ui::drawPill (g, pill, juce::Colours::white.withAlpha (0.05f),
                          layerCount > 0 ? ui::accent().withAlpha (0.45f) : juce::Colours::white.withAlpha (0.09f));

            g.setColour (layerCount > 0 ? ui::accent() : ui::textMuted());
            g.fillEllipse (pill.getX() + 12.0f, pill.getCentreY() - 2.5f, 5.0f, 5.0f);

            g.setColour (layerCount > 0 ? ui::textPrimary() : ui::textSecondary());
            g.setFont (countFont);
            g.drawText (countLabel, pill.withTrimmedLeft (22.0f).withTrimmedRight (6.0f),
                        juce::Justification::centred, false);
        }

        // —— 分区标题 ——
        const auto paintSection = [&] (juce::Rectangle<int> rect, const juce::String& title, int count,
                                       const juce::String& hint)
        {
            if (rect.isEmpty())
                return;

            const auto titleFont = uiFont (12.5f, true);
            const auto titleWidth = juce::GlyphArrangement::getStringWidth (titleFont, title);

            g.setColour (ui::textPrimary());
            g.setFont (titleFont);
            g.drawText (title, rect.withWidth ((int) titleWidth + 8), juce::Justification::centredLeft, false);

            const auto badgeText = juce::String (count) + " 个";
            const auto badgeFont = uiFont (10.5f);
            const auto badgeWidth = juce::GlyphArrangement::getStringWidth (badgeFont, badgeText) + 16.0f;
            const auto badge = juce::Rectangle<float> (badgeWidth, 18.0f)
                                   .withX ((float) rect.getX() + titleWidth + 9.0f)
                                   .withY ((float) rect.getCentreY() - 9.0f);

            ui::drawPill (g, badge, juce::Colours::white.withAlpha (0.06f), juce::Colours::white.withAlpha (0.09f));
            g.setColour (ui::textSecondary());
            g.setFont (badgeFont);
            g.drawText (badgeText, badge, juce::Justification::centred, false);

            if (hint.isNotEmpty())
            {
                g.setColour (ui::textMuted());
                g.setFont (uiFont (11.0f));
                g.drawText (hint, rect, juce::Justification::centredRight, false);
            }
        };

        paintSection (styleHeaderRect, "一键风格", (int) StylePresets::presetCount,
                      "点击卡片立即应用配色与图层组合");
        paintSection (presetHeaderRect, "我的预设", (int) savedPresets.size(),
                      hasSavedPresetCards ? "点击卡片立即应用 · 点击垃圾桶删除"
                                          : "保存当前外观后即可在这里一键切换");

        if (! emptyStateRect.isEmpty())
        {
            ui::drawInset (g, emptyStateRect.toFloat(), 10.0f);
            auto textArea = emptyStateRect.reduced (16, 8);

            g.setColour (ui::textSecondary());
            g.setFont (uiFont (12.0f, true));
            g.drawText ("还没有保存的预设", textArea.removeFromTop (20), juce::Justification::centredLeft, false);

            g.setColour (ui::textMuted());
            g.setFont (uiFont (10.5f));
            g.drawText ("点击左侧「保存当前为预设」，把当前主题与图层组合存下来",
                        textArea, juce::Justification::centredLeft, true);
        }
    }

private:
    struct CardEntry
    {
        PresetCard::Kind kind = PresetCard::Kind::style;
        int styleIndex = -1;
        juce::String presetName;
        std::unique_ptr<PresetCard> card;
        bool visible = true;
        juce::Rectangle<int> bounds;
    };

    //==========================================================================
    void rebuild()
    {
        removeAllChildren();
        cards.clear();
        tabPills.clear();
        savedPresets = presetStore.listPresets();
        activeTab = juce::jlimit (0, 2, activeTab);
        buildTabs();
        buildCards();
        switchTab (activeTab);
    }

    void buildTabs()
    {
        const int styleCount = (int) StylePresets::presetCount;
        const int presetCount = savedPresets.size();

        tabPills.push_back (std::make_unique<GalleryTabPill> ("全部", styleCount + presetCount));
        tabPills.push_back (std::make_unique<GalleryTabPill> ("一键风格", styleCount));
        tabPills.push_back (std::make_unique<GalleryTabPill> ("我的预设", presetCount));

        const auto safeThis = juce::Component::SafePointer<PresetGalleryComponent> (this);

        for (int i = 0; i < (int) tabPills.size(); ++i)
        {
            auto* pill = tabPills[(size_t) i].get();
            addAndMakeVisible (*pill);
            pill->onClick = [safeThis, i]
            {
                if (safeThis != nullptr)
                    safeThis->switchTab (i);
            };
        }
    }

    void buildCards()
    {
        const auto safeThis = juce::Component::SafePointer<PresetGalleryComponent> (this);

        // 内置一键风格
        for (int i = 0; i < (int) StylePresets::presetCount; ++i)
        {
            const auto info = StylePresets::getInfo ((StylePresets::Preset) i);

            juce::StringArray layerNames;

            for (const auto& layer : info.layers)
                layerNames.add (layer.name);

            auto card = std::make_unique<PresetCard> (
                PresetCard::Kind::style, info.name, info.description,
                info.backgroundTop, info.backgroundBottom, info.accent, info.accent2);
            card->setTooltip ("一键应用「" + juce::String (info.name) + "」：" + layerNames.joinIntoString (" / "));
            addAndMakeVisible (*card);

            CardEntry entry;
            entry.kind = PresetCard::Kind::style;
            entry.styleIndex = i;
            entry.card = std::move (card);
            cards.push_back (std::move (entry));

            const int cardIndex = (int) cards.size() - 1;
            cards[(size_t) cardIndex].card->onClick = [safeThis, cardIndex]
            {
                if (safeThis != nullptr)
                    safeThis->onCardClicked ((size_t) cardIndex);
            };
        }

        // 保存当前外观
        {
            auto card = std::make_unique<PresetCard> (
                PresetCard::Kind::saveCurrent, "保存当前为预设", "当前外观存为命名预设",
                theme.backgroundTop, theme.backgroundBottom, ui::accent(), ui::accentViolet());
            card->setTooltip ("把当前主题与全部图层保存为命名预设");
            addAndMakeVisible (*card);

            CardEntry entry;
            entry.kind = PresetCard::Kind::saveCurrent;
            entry.card = std::move (card);
            cards.push_back (std::move (entry));

            const int cardIndex = (int) cards.size() - 1;
            cards[(size_t) cardIndex].card->onClick = [safeThis, cardIndex]
            {
                if (safeThis != nullptr)
                    safeThis->onCardClicked ((size_t) cardIndex);
            };
        }

        // 已保存预设
        for (const auto& name : savedPresets)
        {
            Theme preview;
            int layerCount = 0;

            if (! presetStore.loadPresetPreview (name, preview, layerCount))
                continue;

            const auto description = juce::String (layerCount) + " 层 · " + backgroundModeLabel (preview.backgroundMode);
            auto card = std::make_unique<PresetCard> (
                PresetCard::Kind::savedPreset, name, description,
                preview.backgroundTop, preview.backgroundBottom, preview.accent, preview.accent2,
                [safeThis, name]
                {
                    if (safeThis != nullptr)
                        safeThis->deletePreset (name);
                });
            card->setTooltip ("点击应用预设「" + name + "」：" + description);
            addAndMakeVisible (*card);

            CardEntry entry;
            entry.kind = PresetCard::Kind::savedPreset;
            entry.presetName = name;
            entry.card = std::move (card);
            cards.push_back (std::move (entry));

            const int cardIndex = (int) cards.size() - 1;
            cards[(size_t) cardIndex].card->onClick = [safeThis, cardIndex]
            {
                if (safeThis != nullptr)
                    safeThis->onCardClicked ((size_t) cardIndex);
            };
        }
    }

    //==========================================================================
    void switchTab (int tab)
    {
        activeTab = juce::jlimit (0, 2, tab);

        for (int i = 0; i < (int) tabPills.size(); ++i)
            tabPills[(size_t) i]->setActive (i == activeTab);

        layoutItems();
    }

    void layoutItems()
    {
        const bool showStyles = activeTab == 0 || activeTab == 1;
        const bool showPresets = activeTab == 0 || activeTab == 2;

        int tabX = galleryPadX;

        for (auto& pill : tabPills)
        {
            const int pillWidth = pill->getPreferredWidth();
            pill->setBounds (tabX, galleryTabTop, pillWidth, galleryTabHeight);
            tabX += pillWidth + 8;
        }

        styleHeaderRect = {};
        presetHeaderRect = {};
        emptyStateRect = {};

        std::vector<size_t> styleIndices;
        std::vector<size_t> presetIndices;

        for (size_t i = 0; i < cards.size(); ++i)
        {
            auto& entry = cards[i];
            const bool visible = entry.kind == PresetCard::Kind::style ? showStyles : showPresets;
            entry.visible = visible;
            entry.card->setVisible (visible);

            if (! visible)
                continue;

            if (entry.kind == PresetCard::Kind::style)
                styleIndices.push_back (i);
            else
                presetIndices.push_back (i);
        }

        int y = galleryContentTop;
        bool hasSectionBefore = false;

        const auto layoutGrid = [&] (const std::vector<size_t>& indices)
        {
            for (size_t rowStart = 0; rowStart < indices.size(); rowStart += (size_t) gridColumns)
            {
                const auto rowEnd = juce::jmin (indices.size(), rowStart + (size_t) gridColumns);

                for (size_t k = rowStart; k < rowEnd; ++k)
                {
                    const int col = (int) (k - rowStart);
                    auto& entry = cards[indices[k]];
                    entry.bounds = { galleryPadX + col * (gridCardWidth + gridGap), y, gridCardWidth, cardHeight };
                    entry.card->setBounds (entry.bounds);
                }

                y += cardHeight + gridGap;
            }
        };

        if (showStyles && ! styleIndices.empty())
        {
            styleHeaderRect = { galleryPadX, y, galleryWidth - galleryPadX * 2, sectionHeaderHeight };
            y += sectionHeaderHeight + sectionHeaderGap;
            layoutGrid (styleIndices);
            hasSectionBefore = true;
        }

        hasSavedPresetCards = false;

        for (size_t idx : presetIndices)
            if (cards[idx].kind == PresetCard::Kind::savedPreset)
                hasSavedPresetCards = true;

        if (showPresets)
        {
            if (hasSectionBefore)
                y += sectionGap - gridGap;

            presetHeaderRect = { galleryPadX, y, galleryWidth - galleryPadX * 2, sectionHeaderHeight };
            y += sectionHeaderHeight + sectionHeaderGap;

            if (presetIndices.empty())
            {
                emptyStateRect = { galleryPadX, y, galleryWidth - galleryPadX * 2, emptyStateHeight };
                y += emptyStateHeight + gridGap;
            }
            else
            {
                const bool showEmptyHint = ! hasSavedPresetCards;

                for (size_t rowStart = 0; rowStart < presetIndices.size(); rowStart += (size_t) gridColumns)
                {
                    const auto rowEnd = juce::jmin (presetIndices.size(), rowStart + (size_t) gridColumns);

                    for (size_t k = rowStart; k < rowEnd; ++k)
                    {
                        const int col = (int) (k - rowStart);
                        auto& entry = cards[presetIndices[k]];
                        entry.bounds = { galleryPadX + col * (gridCardWidth + gridGap), y, gridCardWidth, cardHeight };
                        entry.card->setBounds (entry.bounds);
                    }

                    if (showEmptyHint && rowStart == 0)
                    {
                        // 仅有一张「保存当前」卡片时，右侧两列显示空状态提示
                        const int emptyX = galleryPadX + gridCardWidth + gridGap;
                        emptyStateRect = { emptyX, y, galleryWidth - galleryPadX - emptyX, cardHeight };
                    }

                    y += cardHeight + gridGap;
                }
            }
        }

        setSize (galleryWidth, juce::jmax (y - gridGap + galleryBottomPad, 240));
        repaint();
    }

    //==========================================================================
    void onCardClicked (size_t index)
    {
        if (index >= cards.size())
            return;

        auto& entry = cards[index];

        switch (entry.kind)
        {
            case PresetCard::Kind::style:
                applyStyle (entry.styleIndex);
                break;

            case PresetCard::Kind::saveCurrent:
                saveCurrentPreset();
                break;

            case PresetCard::Kind::savedPreset:
                applySavedPreset (entry.presetName);
                break;
        }
    }

    void applyStyle (int presetIndex)
    {
        if (presetIndex < 0 || presetIndex >= (int) StylePresets::presetCount)
            return;

        const auto preset = (StylePresets::Preset) presetIndex;
        const auto info = StylePresets::getInfo (preset);
        StylePresets::apply (preset, theme, renderer);

        if (onApplied != nullptr)
            onApplied ("已应用风格预设：" + juce::String (info.name) + "（背景已切换为自定义颜色）。");

        dismissDialog();
    }

    void applySavedPreset (const juce::String& name)
    {
        if (presetStore.loadPreset (name, theme, renderer))
        {
            if (onApplied != nullptr)
                onApplied ("已加载预设：" + name);

            dismissDialog();
        }
        else if (onStatusMessage != nullptr)
        {
            onStatusMessage ("加载预设失败：" + name);
        }
    }

    juce::String askPresetName (const juce::String& suggested)
    {
        juce::Component::SafePointer<PresetGalleryComponent> safeThis (this);
        juce::AlertWindow nameWindow ("保存预设", "把当前外观保存为命名预设（同名将覆盖）：",
                                      juce::AlertWindow::NoIcon, this);
        nameWindow.addTextEditor ("name", suggested);
        nameWindow.addButton ("保存", 1, juce::KeyPress (juce::KeyPress::returnKey));
        nameWindow.addButton ("取消", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        if (nameWindow.runModalLoop() != 1 || safeThis == nullptr)
            return {};

        return nameWindow.getTextEditorContents ("name").trim();
    }

    bool confirmOverwrite (const juce::String& name)
    {
        return juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon,
                                                   "覆盖已有预设",
                                                   "已存在同名预设「" + name + "」，是否覆盖？",
                                                   "覆盖", "取消", this);
    }

    void saveCurrentPreset()
    {
        auto suggested = juce::String ("我的预设");

        if (savedPresets.contains (suggested))
        {
            int suffix = 2;

            while (savedPresets.contains (suggested + " " + juce::String (suffix)))
                ++suffix;

            suggested = suggested + " " + juce::String (suffix);
        }

        const auto name = askPresetName (suggested);

        if (name.isEmpty())
            return;

        if (savedPresets.contains (name) && ! confirmOverwrite (name))
            return;

        if (! presetStore.savePreset (name, theme, renderer))
        {
            if (onStatusMessage != nullptr)
                onStatusMessage ("保存预设失败：" + name);

            return;
        }

        // 当前卡片可能正是触发保存的按钮，异步重建避免在回调中销毁自身
        const auto safeThis = juce::Component::SafePointer<PresetGalleryComponent> (this);
        juce::MessageManager::callAsync ([safeThis, name]
        {
            if (safeThis == nullptr)
                return;

            safeThis->rebuild();

            if (safeThis->onStatusMessage != nullptr)
                safeThis->onStatusMessage ("已保存预设：" + name);
        });
    }

    void deletePreset (const juce::String& name)
    {
        const auto safeThis = juce::Component::SafePointer<PresetGalleryComponent> (this);
        const bool confirmed = juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon,
                                                                   "删除预设",
                                                                   "确定删除预设「" + name + "」吗？",
                                                                   "删除", "取消", this);

        if (! confirmed || safeThis == nullptr)
            return;

        if (! presetStore.deletePreset (name))
        {
            if (onStatusMessage != nullptr)
                onStatusMessage ("删除预设失败：" + name);

            return;
        }

        juce::MessageManager::callAsync ([safeThis, name]
        {
            if (safeThis == nullptr)
                return;

            safeThis->rebuild();

            if (safeThis->onStatusMessage != nullptr)
                safeThis->onStatusMessage ("已删除预设：" + name);
        });
    }

    void dismissDialog()
    {
        if (auto* dialog = findParentComponentOfClass<juce::DialogWindow>())
            dialog->exitModalState (0);
    }

    //==========================================================================
    PresetStore& presetStore;
    Theme& theme;
    VisualizerRenderer& renderer;
    std::function<void (const juce::String&)> onApplied;
    std::function<void (const juce::String&)> onStatusMessage;

    std::vector<std::unique_ptr<GalleryTabPill>> tabPills;
    std::vector<CardEntry> cards;
    juce::StringArray savedPresets;

    int activeTab = 0;
    bool hasSavedPresetCards = false;

    static constexpr int galleryTabTop = galleryPadTop + galleryHeaderHeight + galleryTabsGap;

    juce::Rectangle<int> styleHeaderRect;
    juce::Rectangle<int> presetHeaderRect;
    juce::Rectangle<int> emptyStateRect;

    juce::TooltipWindow tooltipWindow { this, 650 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetGalleryComponent)
};

} // namespace

std::unique_ptr<juce::Component> createPresetGallery (
    PresetStore& presetStore,
    Theme& theme,
    VisualizerRenderer& renderer,
    std::function<void (const juce::String& statusMessage)> onApplied,
    std::function<void (const juce::String& statusMessage)> onStatusMessage)
{
    return std::make_unique<PresetGalleryComponent> (presetStore, theme, renderer,
                                                     std::move (onApplied), std::move (onStatusMessage));
}

} // namespace ms
