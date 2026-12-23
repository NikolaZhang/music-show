#include <JuceHeader.h>
#include <cmath>
#include <algorithm>
#include <array>
#include <functional>
#include <vector>
#if JUCE_WINDOWS
 #include <dxgi.h>
#endif
#include "UI/AppLookAndFeel.h"
#include "UI/AppIcons.h"
#include "UI/MainComponent.h"
#include "UI/AppearanceDialog.h"
#include "UI/ExportDialog.h"
#include "Audio/AudioEngine.h"
#include "Core/SpectrumAnalyzer.h"
#include "Export/VideoExporter.h"
#include "Visual/LayerRegistry.h"
#include "Visual/DanmakuPattern.h"
#include "Visual/DanmakuEngine.h"
#include "Visual/DanmakuGame.h"
#include "Visual/CharacterSprite.h"
#include "Visual/Layers/DanmakuLayer.h"
#include "Visual/Layers/BuiltinLayers.h"
#include "Core/DanmakuStore.h"
#include "Core/PresetStore.h"
#include "Core/StylePresets.h"
#include "Core/EffectPresetStore.h"
#include "Core/VideoBackground.h"
#include "Core/PlaylistStore.h"
#include "UI/DanmakuDialog.h"
#include "UI/SidePanels.h"

namespace
{

void runUiSelfTest (const juce::File& outputFile)
{
    // 默认 LookAndFeel 通常在 MessageManager 初始化时才安装，这里显式安装以便离屏截图与真实界面一致
    ms::AppLookAndFeel lookAndFeel;
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

    {
        ms::MainComponent component;
        component.setSize (1360, 860);

        auto image = component.createComponentSnapshot (component.getLocalBounds(), true, 1.0f);

        // 注意：File::createOutputStream 在文件已存在时不会截断，必须先删除旧文件
        outputFile.deleteFile();

        if (auto stream = outputFile.createOutputStream())
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }
    }

    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void runEffectPresetSelfTest (const juce::File& outputDir)
{
    outputDir.createDirectory();
    const auto storageDir = outputDir.getChildFile ("effect_presets_data");
    ms::EffectPresetStore::setStorageDirectoryOverride (storageDir);

    juce::String log;
    int failures = 0;

    const auto check = [&log, &failures] (bool condition, const juce::String& label)
    {
        log << (condition ? "PASS " : "FAIL ") << label << "\n";

        if (! condition)
            ++failures;
    };

    const auto writePng = [&outputDir] (const juce::Image& image, const juce::String& fileName)
    {
        auto file = outputDir.getChildFile (fileName);
        file.deleteFile();

        if (auto stream = file.createOutputStream())
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }
    };

    // 1) 保存配置：普通参数 / 区间参数 / 布尔参数 + 外观字段
    auto layer = ms::LayerRegistry::getInstance().create ("particles");
    check (layer != nullptr, "创建 particles 图层");

    if (layer != nullptr)
    {
        layer->setParam ("count", 208.0f);
        layer->setParam ("speedRange", 0.55f);
        layer->setParam (ms::VisualizerLayer::maxParamId ("speedRange"), 2.4f);
        layer->setParam ("link", 0.0f);
        layer->setColour (juce::Colour (0xff112233));
        layer->setColour2 (juce::Colour (0xff445566));
        layer->setFollowThemeColour (false);
        layer->setGradientEnabled (true);
        layer->setOpacity (0.42f);
        layer->setBlendMode (ms::BlendMode::screen);
        layer->setCustomName ("我的粒子");

        check (ms::EffectPresetStore::saveConfig ("particles", "荧光", *layer), "保存配置「荧光」");
        check (ms::EffectPresetStore::saveConfig ("particles", "暗色", *layer), "保存配置「暗色」");

        const auto names = ms::EffectPresetStore::listConfigs ("particles");
        check (names.size() == 2, "配置列表数量为 2");
        check (ms::EffectPresetStore::listConfigs ("waveform").isEmpty(), "其他效果类型无配置");

        // 2) 修改图层后套用配置，验证参数与外观还原、名称与显隐不被覆盖
        layer->setParam ("count", 30.0f);
        layer->setParam ("speedRange", 0.2f);
        layer->setParam (ms::VisualizerLayer::maxParamId ("speedRange"), 3.0f);
        layer->setParam ("link", 1.0f);
        layer->setColour (juce::Colour (0xff000000));
        layer->setFollowThemeColour (true);
        layer->setGradientEnabled (false);
        layer->setOpacity (1.0f);
        layer->setBlendMode (ms::BlendMode::normal);
        layer->setVisible (false);

        check (ms::EffectPresetStore::applyConfig ("particles", "荧光", *layer), "套用配置「荧光」");
        check (std::abs (layer->getParam ("count") - 208.0f) < 0.001f, "普通参数还原");
        check (std::abs (layer->getParam ("speedRange") - 0.55f) < 0.001f, "区间下限还原");
        check (std::abs (layer->getParam (ms::VisualizerLayer::maxParamId ("speedRange")) - 2.4f) < 0.001f, "区间上限还原");
        check (layer->getParam ("link") < 0.5f, "布尔参数还原");
        check (layer->getColour() == juce::Colour (0xff112233), "主色还原");
        check (layer->getColour2() == juce::Colour (0xff445566), "次色还原");
        check (! layer->isFollowingThemeColour(), "跟随主题开关还原");
        check (layer->isGradientEnabled(), "渐变开关还原");
        check (std::abs (layer->getOpacity() - 0.42f) < 0.001f, "不透明度还原");
        check (layer->getBlendMode() == ms::BlendMode::screen, "混合模式还原");
        check (layer->getCustomName() == "我的粒子", "套用配置不覆盖自定义名称");
        check (! layer->isVisible(), "套用配置不覆盖显隐状态");
        check (! ms::EffectPresetStore::applyConfig ("particles", "不存在", *layer), "套用不存在的配置返回 false");

        // 3) 同名覆盖不产生重复项
        layer->setParam ("count", 140.0f);
        check (ms::EffectPresetStore::saveConfig ("particles", "荧光", *layer), "同名覆盖保存");
        check (ms::EffectPresetStore::listConfigs ("particles").size() == 2, "同名覆盖后仍为 2 个配置");
        check (ms::EffectPresetStore::applyConfig ("particles", "荧光", *layer), "再次套用覆盖后的配置");
        check (std::abs (layer->getParam ("count") - 140.0f) < 0.001f, "覆盖后的参数生效");

        // 4) 删除
        check (ms::EffectPresetStore::deleteConfig ("particles", "暗色"), "删除配置「暗色」");
        check (! ms::EffectPresetStore::deleteConfig ("particles", "暗色"), "重复删除返回 false");
        check (ms::EffectPresetStore::listConfigs ("particles").size() == 1, "删除后剩 1 个配置");
        check (ms::EffectPresetStore::deleteConfig ("particles", "荧光"), "删除最后一个配置");
        check (! storageDir.getChildFile ("particles.json").existsAsFile(), "最后一个配置删除后清理文件");
    }

    // 5) 外观预设序列化回归（与效果配置共用字段）
    {
        ms::VisualizerRenderer renderer;

        if (auto particles = ms::LayerRegistry::getInstance().create ("particles"))
        {
            particles->setParam ("count", 133.0f);
            particles->setParam ("speedRange", 0.3f);
            particles->setParam (ms::VisualizerLayer::maxParamId ("speedRange"), 2.1f);
            particles->setCustomName ("预设粒子");
            particles->setVisible (false);
            particles->setColour (juce::Colour (0xff123456));
            particles->setFollowThemeColour (false);
            particles->setBlendMode (ms::BlendMode::multiply);
            renderer.addLayer (std::move (particles));
        }

        ms::Theme theme;
        const auto json = ms::PresetStore::toJson (theme, renderer);
        ms::VisualizerRenderer restored;
        const auto parsed = juce::JSON::parse (juce::JSON::toString (json));
        check (ms::PresetStore::fromJson (parsed, theme, restored), "外观预设 JSON 往返");
        check (restored.getLayers().size() == 1, "外观预设图层数量还原");

        if (! restored.getLayers().empty())
        {
            auto& r = *restored.getLayers()[0];
            check (r.getTypeId() == "particles", "外观预设 typeId 还原");
            check (r.getCustomName() == "预设粒子", "外观预设自定义名称还原");
            check (! r.isVisible(), "外观预设显隐还原");
            check (std::abs (r.getParam ("count") - 133.0f) < 0.001f, "外观预设普通参数还原");
            check (std::abs (r.getParam (ms::VisualizerLayer::maxParamId ("speedRange")) - 2.1f) < 0.001f, "外观预设区间上限还原");
            check (r.getColour() == juce::Colour (0xff123456), "外观预设颜色还原");
            check (! r.isFollowingThemeColour(), "外观预设跟随主题开关还原");
            check (r.getBlendMode() == ms::BlendMode::multiply, "外观预设混合模式还原");
        }
    }

    // 5b) 旧版预设没有 followThemeColour 字段时的兼容推断
    {
        const auto makeLegacyJson = [] (bool customColour)
        {
            ms::Theme theme;
            ms::VisualizerRenderer renderer;

            if (auto layer = ms::LayerRegistry::getInstance().create ("particles"))
            {
                if (customColour)
                    layer->setColour (juce::Colour (0xff112233));

                renderer.addLayer (std::move (layer));
            }

            auto json = juce::JSON::parse (juce::JSON::toString (ms::PresetStore::toJson (theme, renderer)));

            if (auto* layers = json["layers"].getArray(); layers != nullptr && ! layers->isEmpty())
                if (auto* obj = (*layers)[0].getDynamicObject())
                    obj->removeProperty ("followThemeColour");

            return json;
        };

        ms::Theme theme;
        ms::VisualizerRenderer defaultRestored;
        auto defaultLegacy = makeLegacyJson (false);
        check (ms::PresetStore::fromJson (defaultLegacy, theme, defaultRestored), "旧预设（默认配色）可读取");
        check (defaultRestored.getLayers().size() == 1
                 && defaultRestored.getLayers()[0]->isFollowingThemeColour(),
               "旧预设默认配色图层自动跟随主题色彩");

        ms::VisualizerRenderer customRestored;
        auto customLegacy = makeLegacyJson (true);
        check (ms::PresetStore::fromJson (customLegacy, theme, customRestored), "旧预设（自定义配色）可读取");
        check (customRestored.getLayers().size() == 1
                 && ! customRestored.getLayers()[0]->isFollowingThemeColour()
                 && customRestored.getLayers()[0]->getColour() == juce::Colour (0xff112233),
               "旧预设自定义配色图层保持自定义颜色");
    }

    // 5c) 主题主色 / 副色实际作用于跟随主题的效果层，自定义颜色可覆盖主题
    {
        const auto renderBars = [] (const ms::Theme& renderTheme, bool customColour)
        {
            auto layer = ms::LayerRegistry::getInstance().create ("spectrum_bars");
            layer->setParam ("glow", 0.0f);
            layer->setParam ("mirror", 0.0f);

            if (customColour)
            {
                layer->setFollowThemeColour (false);
                layer->setColour (juce::Colour (0xff00ff00));
            }

            ms::VisualizerRenderer renderer;
            renderer.addLayer (std::move (layer));

            ms::AnalysisFrame frame;
            frame.spectrum.assign (96, 0.85f);
            frame.level = 0.85f;
            frame.bass = 0.85f;

            juce::Image image (juce::Image::ARGB, 320, 180, true);
            juce::Graphics g (image);
            renderer.render (g, 320, 180, frame, 0.5, 1.0f / 60.0f, 0.0f, renderTheme, nullptr);
            return image;
        };

        const auto averageChannel = [] (const juce::Image& image, int channel)
        {
            double sum = 0.0;

            for (int y = 0; y < image.getHeight(); ++y)
            {
                for (int x = 0; x < image.getWidth(); ++x)
                {
                    const auto c = image.getPixelAt (x, y);

                    if (channel == 0)
                        sum += c.getRed();
                    else if (channel == 1)
                        sum += c.getGreen();
                    else
                        sum += c.getBlue();
                }
            }

            return (float) (sum / (double) juce::jmax (1, image.getWidth() * image.getHeight()));
        };

        ms::Theme redTheme;
        redTheme.backgroundTop = juce::Colours::black;
        redTheme.backgroundBottom = juce::Colours::black;
        redTheme.accent = juce::Colour (0xffff0000);
        redTheme.accent2 = juce::Colour (0xff0000ff);
        redTheme.bloomAmount = 0.0f;
        redTheme.vignetteStrength = 0.0f;
        redTheme.pulseStrength = 0.0f;
        redTheme.grainAmount = 0.0f;

        ms::Theme blueTheme = redTheme;
        blueTheme.accent = juce::Colour (0xff0000ff);

        const auto redImage = renderBars (redTheme, false);
        const auto blueImage = renderBars (blueTheme, false);
        const auto customImage = renderBars (redTheme, true);

        check (averageChannel (redImage, 0) > averageChannel (redImage, 2) * 2.0f,
               "主题主色为红时跟随主题的图层渲染为红色");
        check (averageChannel (blueImage, 2) > averageChannel (blueImage, 0) * 2.0f,
               "主题主色为蓝时跟随主题的图层渲染为蓝色");
        check (averageChannel (customImage, 1) > averageChannel (customImage, 0) * 2.0f
                 && averageChannel (customImage, 1) > averageChannel (customImage, 2) * 2.0f,
               "关闭跟随主题后图层使用自定义颜色");

        writePng (redImage, "theme_colour_red.png");
        writePng (blueImage, "theme_colour_blue.png");
        writePng (customImage, "theme_colour_custom.png");
    }

    // 6) 界面截图：带配置胶囊的添加效果画廊、层设置里的配置预设行
    {
        ms::AppLookAndFeel lookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        if (auto layerForShot = ms::LayerRegistry::getInstance().create ("spectrum_bars"))
        {
            layerForShot->setParam ("bars", 120.0f);
            ms::EffectPresetStore::saveConfig ("spectrum_bars", "120 柱", *layerForShot);
            layerForShot->setParam ("bars", 64.0f);
            ms::EffectPresetStore::saveConfig ("spectrum_bars", "高柱", *layerForShot);
        }

        ms::VisualizerRenderer renderer;

        if (auto bars = ms::LayerRegistry::getInstance().create ("spectrum_bars"))
            renderer.addLayer (std::move (bars));

        auto gallery = ms::createEffectGallery (renderer, nullptr);
        writePng (gallery->createComponentSnapshot (gallery->getLocalBounds(), true, 1.0f),
                  "gallery_with_configs.png");

        ms::Theme panelTheme;
        ms::LayerPanel panel (renderer, panelTheme, nullptr);
        panel.setSize (306, 620);
        panel.refresh();
        panel.selectLayer (0);
        writePng (panel.createComponentSnapshot (panel.getLocalBounds(), true, 1.0f),
                  "layer_panel_config_row.png");

        // 已保存配置以胶囊按钮平铺在卡片下方（不再使用下拉框），点击胶囊直接套用 / 恢复默认
        bool hasCombo = false;
        juce::Button* chip120 = nullptr;
        juce::Button* chipTall = nullptr;
        juce::Button* chipDefault = nullptr;

        for (auto* child : gallery->getChildren())
        {
            if (dynamic_cast<juce::ComboBox*> (child) != nullptr)
                hasCombo = true;

            if (auto* button = dynamic_cast<juce::Button*> (child))
            {
                const auto text = button->getButtonText();

                if (text == "120 柱")
                    chip120 = button;
                else if (text == "高柱")
                    chipTall = button;
                else if (text == "默认")
                    chipDefault = button;
            }
        }

        check (! hasCombo, "gallery uses config chips instead of combo box");
        check (chip120 != nullptr && chipTall != nullptr && chipDefault != nullptr,
               "gallery shows default + saved config chips");

        if (chipTall != nullptr && chip120 != nullptr && chipDefault != nullptr && renderer.getLayers().size() == 1)
        {
            auto& barsLayer = *renderer.getLayers()[0];

            chipTall->onClick();
            check (std::abs (barsLayer.getParam ("bars") - 64.0f) < 0.001f, "config chip applies saved preset");

            chip120->onClick();
            check (std::abs (barsLayer.getParam ("bars") - 120.0f) < 0.001f, "switching config chip applies other preset");

            float defaultBars = -1.0f;

            if (auto fresh = ms::LayerRegistry::getInstance().create ("spectrum_bars"))
                defaultBars = fresh->getParam ("bars");

            chipDefault->onClick();
            check (std::abs (barsLayer.getParam ("bars") - defaultBars) < 0.001f, "default chip restores default params");

            // 选中态截图（验证激活胶囊的配色与选中高亮）
            chipTall->onClick();
            writePng (gallery->createComponentSnapshot (gallery->getLocalBounds(), true, 1.0f),
                      "gallery_config_chip_active.png");
        }

        // 页签切换：仅显示内置效果（布局重排与页签选中态截图）
        for (auto* child : gallery->getChildren())
            if (auto* button = dynamic_cast<juce::Button*> (child))
                if (button->getButtonText().startsWith ("内置效果"))
                    button->onClick();

        writePng (gallery->createComponentSnapshot (gallery->getLocalBounds(), true, 1.0f),
                  "gallery_tab_builtin.png");

        // 6b) 风格与预设画廊：合并原一键风格 / 预设风格下拉框为卡片式弹窗
        {
            const auto presetDir = outputDir.getChildFile ("preset_gallery_data");
            presetDir.deleteRecursively();
            ms::PresetStore::setStorageDirectoryOverride (presetDir);

            ms::PresetStore store;

            ms::Theme neonTheme;
            neonTheme.backgroundMode = ms::Theme::BackgroundMode::gradient;
            neonTheme.backgroundTop = juce::Colour (0xff220022);
            neonTheme.backgroundBottom = juce::Colour (0xff0a0010);
            neonTheme.accent = juce::Colour (0xffff00aa);
            neonTheme.accent2 = juce::Colour (0xff00e5ff);

            ms::VisualizerRenderer neonRenderer;

            if (auto particles = ms::LayerRegistry::getInstance().create ("particles"))
            {
                particles->setCustomName ("星尘");
                neonRenderer.addLayer (std::move (particles));
            }

            check (store.savePreset ("霓虹夜", neonTheme, neonRenderer), "保存内置预设「霓虹夜」");

            ms::Theme deepTheme;
            deepTheme.backgroundMode = ms::Theme::BackgroundMode::none;
            deepTheme.accent = juce::Colour (0xff7df9ff);
            deepTheme.accent2 = juce::Colour (0xff3355ff);

            ms::VisualizerRenderer deepRenderer;

            if (auto particles = ms::LayerRegistry::getInstance().create ("particles"))
                deepRenderer.addLayer (std::move (particles));

            if (auto waveform = ms::LayerRegistry::getInstance().create ("waveform"))
                deepRenderer.addLayer (std::move (waveform));

            check (store.savePreset ("深空", deepTheme, deepRenderer), "保存内置预设「深空」");

            ms::Theme previewTheme;
            int previewLayers = -1;
            check (store.loadPresetPreview ("霓虹夜", previewTheme, previewLayers)
                     && previewLayers == 1
                     && previewTheme.accent == neonTheme.accent
                     && previewTheme.backgroundMode == neonTheme.backgroundMode,
                   "预设预览读取配色、背景模式与图层数量");

            ms::Theme galleryTheme;
            ms::VisualizerRenderer galleryRenderer;

            if (auto bars = ms::LayerRegistry::getInstance().create ("spectrum_bars"))
                galleryRenderer.addLayer (std::move (bars));

            juce::StringArray appliedMessages;
            juce::StringArray statusMessages;

            auto presetGallery = ms::createPresetGallery (
                store, galleryTheme, galleryRenderer,
                [&appliedMessages] (const juce::String& message) { appliedMessages.add (message); },
                [&statusMessages] (const juce::String& message) { statusMessages.add (message); });

            check (presetGallery != nullptr, "创建风格与预设画廊");

            if (presetGallery != nullptr)
            {
                std::vector<juce::Button*> galleryButtons;
                bool hasComboBox = false;
                std::function<void (juce::Component&)> walk = [&] (juce::Component& component)
                {
                    for (auto* child : component.getChildren())
                    {
                        if (dynamic_cast<juce::ComboBox*> (child) != nullptr)
                            hasComboBox = true;

                        if (auto* button = dynamic_cast<juce::Button*> (child))
                            galleryButtons.push_back (button);

                        walk (*child);
                    }
                };
                walk (*presetGallery);

                const auto findButton = [&galleryButtons] (const juce::String& text, bool prefixMatch = false) -> juce::Button*
                {
                    for (auto* button : galleryButtons)
                    {
                        if (prefixMatch ? button->getButtonText().startsWith (text)
                                        : button->getButtonText() == text)
                            return button;
                    }

                    return nullptr;
                };

                writePng (presetGallery->createComponentSnapshot (presetGallery->getLocalBounds(), true, 1.0f),
                          "preset_gallery.png");

                auto* allTab = findButton ("全部", true);
                auto* styleTab = findButton ("一键风格", true);
                auto* myPresetsTab = findButton ("我的预设", true);
                auto* styleCard = findButton ("星穹极光");
                auto* saveCurrentCard = findButton ("保存当前为预设");
                auto* neonCard = findButton ("霓虹夜");
                auto* deepCard = findButton ("深空");

                check (! hasComboBox, "预设画廊不使用下拉框");
                check (allTab != nullptr && styleTab != nullptr && myPresetsTab != nullptr,
                       "预设画廊包含 全部 / 一键风格 / 我的预设 页签");
                check (styleCard != nullptr, "预设画廊包含一键风格卡片「星穹极光」");
                check (saveCurrentCard != nullptr && neonCard != nullptr && deepCard != nullptr,
                       "预设画廊包含保存当前卡片与已保存预设卡片");

                if (myPresetsTab != nullptr)
                {
                    myPresetsTab->onClick();
                    check (styleCard != nullptr && ! styleCard->isVisible(),
                           "「我的预设」页签隐藏一键风格卡片");
                    check (neonCard != nullptr && neonCard->isVisible()
                             && saveCurrentCard != nullptr && saveCurrentCard->isVisible(),
                           "「我的预设」页签显示保存卡片与预设卡片");

                    writePng (presetGallery->createComponentSnapshot (presetGallery->getLocalBounds(), true, 1.0f),
                              "preset_gallery_presets.png");
                }

                if (styleTab != nullptr)
                {
                    styleTab->onClick();
                    check (styleCard != nullptr && styleCard->isVisible(), "「一键风格」页签显示风格卡片");
                    check (neonCard != nullptr && ! neonCard->isVisible(), "「一键风格」页签隐藏已保存预设卡片");

                    writePng (presetGallery->createComponentSnapshot (presetGallery->getLocalBounds(), true, 1.0f),
                              "preset_gallery_styles.png");
                }

                if (styleCard != nullptr)
                {
                    const auto info = ms::StylePresets::getInfo (ms::StylePresets::auroraSphere);
                    styleCard->onClick();
                    check (galleryTheme.accent == info.accent
                             && galleryTheme.accent2 == info.accent2
                             && galleryTheme.backgroundMode == ms::Theme::BackgroundMode::gradient,
                           "点击风格卡片应用配色并切换背景模式");
                    check (galleryRenderer.getLayers().size() == info.layers.size(),
                           "点击风格卡片重建对应图层");
                    check (! appliedMessages.isEmpty() && appliedMessages[appliedMessages.size() - 1].contains (info.name),
                           "点击风格卡片触发 onApplied 消息");
                }

                if (allTab != nullptr)
                    allTab->onClick();

                if (neonCard != nullptr)
                {
                    neonCard->onClick();
                    check (galleryTheme.accent == neonTheme.accent
                             && galleryTheme.accent2 == neonTheme.accent2
                             && galleryTheme.backgroundMode == neonTheme.backgroundMode,
                           "点击已保存预设卡片恢复主题配色");
                    check (galleryRenderer.getLayers().size() == neonRenderer.getLayers().size(),
                           "点击已保存预设卡片恢复图层数量");
                    check (appliedMessages.size() >= 2 && appliedMessages[appliedMessages.size() - 1].contains ("霓虹夜"),
                           "点击已保存预设卡片触发 onApplied 消息");
                }
            }

            ms::PresetStore::setStorageDirectoryOverride (juce::File());
        }

        // 6c) 一键风格预设：参数合法性断言与合成音频渲染预览
        {
            ms::AnalysisFrame frame;
            frame.spectrum.resize (96);
            frame.waveform.resize (1024);

            const auto renderPreset = [&] (ms::StylePresets::Preset preset, const juce::String& fileName)
            {
                const auto info = ms::StylePresets::getInfo (preset);
                const auto presetName = juce::String (info.name);

                ms::Theme theme;
                ms::VisualizerRenderer renderer;
                ms::StylePresets::apply (preset, theme, renderer);

                check (theme.backgroundTop == info.backgroundTop
                         && theme.backgroundBottom == info.backgroundBottom
                         && theme.accent == info.accent
                         && theme.accent2 == info.accent2
                         && std::abs (theme.bloomAmount - info.bloomAmount) < 0.001f
                         && std::abs (theme.vignetteStrength - info.vignetteStrength) < 0.001f
                         && std::abs (theme.pulseStrength - info.pulseStrength) < 0.001f
                         && std::abs (theme.grainAmount - info.grainAmount) < 0.001f
                         && theme.backgroundMode == ms::Theme::BackgroundMode::gradient,
                       "风格「" + presetName + "」主题与后期参数生效");
                check (renderer.getLayers().size() == info.layers.size(),
                       "风格「" + presetName + "」图层数量与配置一致");

                bool allLayersValid = renderer.getLayers().size() == info.layers.size();

                for (size_t i = 0; i < renderer.getLayers().size() && i < info.layers.size(); ++i)
                {
                    const auto& spec = info.layers[i];
                    const auto& layer = *renderer.getLayers()[i];

                    if (layer.getTypeId() != spec.typeId
                        || layer.getCustomName() != juce::String (spec.name)
                        || std::abs (layer.getOpacity() - spec.opacity) > 0.001f
                        || layer.isFollowingThemeColour() != spec.followTheme
                        || layer.isGradientEnabled() != spec.gradient)
                    {
                        allLayersValid = false;
                    }

                    const auto definitions = layer.getParameters();

                    for (const auto& setting : spec.params)
                    {
                        bool matched = false;

                        for (const auto& definition : definitions)
                        {
                            if (definition.id != setting.id)
                                continue;

                            matched = true;
                            const bool inRange = definition.kind == ms::ParameterKind::choice
                                ? (setting.value >= 0.0f && setting.value < (float) definition.choices.size())
                                : (setting.value >= definition.minValue - 0.0001f
                                   && setting.value <= definition.maxValue + 0.0001f);
                            check (inRange, "风格「" + presetName + "」参数 " + juce::String (setting.id) + " 在合法范围内");
                            break;
                        }

                        if (! matched)
                        {
                            check (false, "风格「" + presetName + "」参数 " + juce::String (setting.id) + " 存在");
                            allLayersValid = false;
                        }

                        if (std::abs (layer.getParam (setting.id) - setting.value) > 0.001f)
                            allLayersValid = false;
                    }
                }

                check (allLayersValid, "风格「" + presetName + "」图层类型、名称与参数应用正确");

                juce::Image image (juce::Image::ARGB, 960, 540, true);

                for (int i = 0; i < 150; ++i)
                {
                    const auto t = (double) i / 60.0;
                    const bool beat = (i % 36) == 0;
                    frame.level = beat ? 0.92f : 0.62f + 0.1f * std::sin ((float) t * 2.4f);
                    frame.bass = beat ? 1.0f : 0.3f + 0.12f * std::sin ((float) t * 3.1f);
                    frame.mid = 0.45f + 0.1f * std::sin ((float) t * 1.7f);
                    frame.treble = 0.32f + 0.1f * std::sin ((float) t * 4.3f);

                    for (int k = 0; k < 96; ++k)
                    {
                        const auto low = std::exp (-(float) k * 0.045f) * (0.5f + 0.35f * std::sin ((float) t * 2.1f));
                        const auto texture = 0.25f + 0.55f * std::abs (std::sin ((float) k * 0.31f + (float) t * 1.3f));
                        frame.spectrum[(size_t) k] = juce::jlimit (0.0f, 1.0f, low + texture * 0.5f);
                    }

                    for (int k = 0; k < (int) frame.waveform.size(); ++k)
                        frame.waveform[(size_t) k] = 0.55f * std::sin ((float) k * 0.043f + (float) t * 3.1f)
                                                    + 0.30f * std::sin ((float) k * 0.117f - (float) t * 1.7f)
                                                    + 0.12f * std::sin ((float) k * 0.021f);

                    juce::Graphics g (image);
                    renderer.render (g, 960, 540, frame, t, 1.0f / 60.0f,
                                     (float) i / 150.0f, theme, nullptr);
                }

                writePng (image, fileName);
            };

            for (int i = 0; i < (int) ms::StylePresets::presetCount; ++i)
                renderPreset ((ms::StylePresets::Preset) i, "style_preview_" + juce::String (i) + ".png");
        }

        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    log << (failures == 0 ? "ALL PASS" : ("FAILURES: " + juce::String (failures))) << "\n";
    outputDir.getChildFile ("selftest_effect_presets.log").replaceWithText (log);
}

void runDialogsSelfTest (const juce::File& outputDir, const juce::File& backgroundImage,
                         const juce::File& backgroundVideo = {})
{
    outputDir.createDirectory();

    ms::AppLookAndFeel lookAndFeel;
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

    const auto saveSnapshot = [&outputDir] (juce::Component& component, const juce::String& fileName)
    {
        auto image = component.createComponentSnapshot (component.getLocalBounds(), true, 1.0f);
        auto file = outputDir.getChildFile (fileName);
        file.deleteFile();

        if (auto stream = file.createOutputStream())
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }
    };

    {
        for (auto mode : { ms::Theme::BackgroundMode::none,
                           ms::Theme::BackgroundMode::gradient,
                           ms::Theme::BackgroundMode::image,
                           ms::Theme::BackgroundMode::video })
        {
            ms::Theme theme;
            theme.backgroundMode = mode;

            if (mode == ms::Theme::BackgroundMode::image)
                theme.backgroundImage = backgroundImage;
            else if (mode == ms::Theme::BackgroundMode::video)
                theme.backgroundVideo = backgroundVideo;

            ms::AppearanceDialog dialog (theme, nullptr);
            dialog.setSize (620, 620);

            juce::String suffix = mode == ms::Theme::BackgroundMode::none ? "none"
                                 : mode == ms::Theme::BackgroundMode::gradient ? "gradient"
                                 : mode == ms::Theme::BackgroundMode::image ? "image" : "video";
            saveSnapshot (dialog, "appearance_" + suffix + ".png");
        }

        ms::Theme exportTheme;
        ms::VisualizerRenderer renderer;
        ms::ExportDialog exportDialog (juce::File(), renderer, exportTheme,
                                       juce::File::getSpecialLocation (juce::File::userMoviesDirectory));
        exportDialog.setSize (660, 520);
        saveSnapshot (exportDialog, "export_dialog.png");
    }

    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void runDanmakuSelfTest (const juce::File& outputDir)
{
    outputDir.createDirectory();

    juce::String log;
    int failures = 0;

    const auto check = [&log, &failures] (bool condition, const juce::String& label)
    {
        log << (condition ? "PASS " : "FAIL ") << label << "\n";

        if (! condition)
            ++failures;
    };

    const auto writePng = [&outputDir] (const juce::Image& image, const juce::String& fileName)
    {
        auto file = outputDir.getChildFile (fileName);
        file.deleteFile();

        if (auto stream = file.createOutputStream())
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }
    };

    // —— 1. 存储 / 注册表 / 序列化 ——
    const auto storeDir = outputDir.getChildFile ("danmaku_store");

    if (storeDir.exists())
        storeDir.deleteRecursively();

    storeDir.createDirectory();

    ms::DanmakuStore::setStorageDirectoryOverride (storeDir);
    auto& store = ms::DanmakuStore::getInstance();
    auto& registry = ms::LayerRegistry::getInstance();

    check (store.getPatterns().empty(), "fresh store directory starts empty");

    auto defaultPattern = ms::DanmakuPattern::makeDefault();
    defaultPattern.name = "星屑螺旋";
    check (store.savePattern (defaultPattern), "save default pattern");

    auto ringPattern = ms::DanmakuPattern::makeDefault();
    ringPattern.name = "红魔星环";
    ringPattern.colour = juce::Colour (0xfff25c7a);
    ringPattern.colour2 = juce::Colour (0xfff2b45c);
    ringPattern.set ("emitter", (float) ms::DanmakuEmitter::circle);
    ringPattern.set ("moveRadius", 0.22f);
    ringPattern.set ("moveSpeed", 0.50f);
    ringPattern.set ("formation", (float) ms::DanmakuFormation::ring);
    ringPattern.set ("count", 18.0f);
    ringPattern.set ("rings", 2.0f);
    ringPattern.set ("ringAngle", 22.0f);
    ringPattern.set ("dirMode", (float) ms::DanmakuAim::randomDirection);
    ringPattern.set ("spread", 360.0f);
    ringPattern.setRange ("speed", 0.22f, 0.32f);
    ringPattern.setRange ("life", 3.0f, 4.2f);
    ringPattern.set ("bullet", (float) ms::DanmakuBullet::star);
    ringPattern.setRange ("size", 5.5f, 8.5f);
    ringPattern.setRange ("interval", 0.10f, 0.16f);
    ringPattern.set ("trail", 0.25f);
    check (store.savePattern (ringPattern), "save ring pattern");

    auto scatterPattern = ms::DanmakuPattern::makeDefault();
    scatterPattern.name = "冰晶乱射";
    scatterPattern.colour = juce::Colour (0xff7ad0ff);
    scatterPattern.colour2 = juce::Colour (0xffd8f4ff);
    scatterPattern.set ("emitter", (float) ms::DanmakuEmitter::figure8);
    scatterPattern.set ("moveRadius", 0.20f);
    scatterPattern.set ("moveSpeed", 0.60f);
    scatterPattern.set ("formation", (float) ms::DanmakuFormation::scatter);
    scatterPattern.set ("count", 10.0f);
    scatterPattern.set ("spread", 140.0f);
    scatterPattern.setRange ("interval", 0.04f, 0.10f);
    scatterPattern.set ("dirMode", (float) ms::DanmakuAim::towardTarget);
    scatterPattern.set ("targetX", 0.50f);
    scatterPattern.set ("targetY", 0.42f);
    scatterPattern.set ("angleJitter", 6.0f);
    scatterPattern.set ("bullet", (float) ms::DanmakuBullet::kunai);
    scatterPattern.setRange ("size", 6.0f, 9.0f);
    scatterPattern.set ("burstTime", 1.4f);
    scatterPattern.set ("restTime", 0.35f);
    scatterPattern.set ("hueFlow", 0.50f);
    scatterPattern.set ("colourRandom", 0.25f);
    scatterPattern.setRange ("speed", 0.34f, 0.46f);
    scatterPattern.setRange ("life", 1.8f, 2.6f);
    check (store.savePattern (scatterPattern), "save scatter pattern");

    auto bubblePattern = ms::DanmakuPattern::makeDefault();
    bubblePattern.name = "泡沫双旋";
    bubblePattern.colour = juce::Colour (0xff9d7bff);
    bubblePattern.colour2 = juce::Colour (0xff5cf2e0);
    bubblePattern.set ("emitter", (float) ms::DanmakuEmitter::sweep);
    bubblePattern.set ("moveRadius", 0.24f);
    bubblePattern.set ("moveSpeed", 0.42f);
    bubblePattern.set ("formation", (float) ms::DanmakuFormation::doubleSpiral);
    bubblePattern.set ("count", 3.0f);
    bubblePattern.set ("angleStep", 21.0f);
    bubblePattern.setRange ("interval", 0.05f, 0.08f);
    bubblePattern.set ("bullet", (float) ms::DanmakuBullet::bubble);
    bubblePattern.setRange ("size", 7.0f, 13.0f);
    bubblePattern.set ("bend", 28.0f);
    bubblePattern.set ("expand", 0.45f);
    bubblePattern.set ("colourRandom", 0.35f);
    bubblePattern.set ("trail", 0.18f);
    bubblePattern.setRange ("speed", 0.20f, 0.28f);
    bubblePattern.setRange ("life", 3.0f, 4.2f);
    check (store.savePattern (bubblePattern), "save bubble pattern");

    check (store.getPatterns().size() == 4, "store holds 4 patterns");

    const auto defaultId = ms::DanmakuStore::sanitizeId (defaultPattern.name);
    const auto defaultTypeId = ms::danmakuTypeIdFor (defaultId);

    check (store.find (defaultId) != nullptr, "store finds pattern by sanitized id");
    check (registry.isCustomTypeId (defaultTypeId) && ! registry.getBuiltinTypeIds().contains (defaultTypeId),
           "saved pattern registered as custom layer");

    if (auto layer = registry.create (defaultTypeId))
    {
        check (dynamic_cast<ms::DanmakuLayer*> (layer.get()) != nullptr, "registry creates DanmakuLayer");
        check (layer->getTypeId() == defaultTypeId, "layer typeId matches pattern");
        check (layer->getDisplayName() == "星屑螺旋", "layer display name matches pattern");
        const auto layerParams = layer->getParameters();
        bool hasDodgeSwitch = false, hasSpeedParam = false, hasHitboxParam = false;
        bool hasLivesParam = false, hasBombsParam = false;
        bool hasPosXParam = false, hasPosYParam = false;

        for (const auto& p : layerParams)
        {
            if (p.id == "dodge" && p.isBoolean && p.defaultValue < 0.5f) hasDodgeSwitch = true;
            if (p.id == "moveSpeed" && ! p.isBoolean) hasSpeedParam = true;
            if (p.id == "hitbox" && ! p.isBoolean) hasHitboxParam = true;
            if (p.id == "lives" && ! p.isBoolean) hasLivesParam = true;
            if (p.id == "bombs" && ! p.isBoolean) hasBombsParam = true;
            if (p.id == "posX" && ! p.isBoolean && std::abs (p.defaultValue - 0.5f) < 1e-4f) hasPosXParam = true;
            if (p.id == "posY" && ! p.isBoolean && std::abs (p.defaultValue - 0.40f) < 1e-4f) hasPosYParam = true;
        }

        check (layerParams.size() == 7 && hasPosXParam && hasPosYParam && hasDodgeSwitch && hasSpeedParam
                   && hasHitboxParam && hasLivesParam && hasBombsParam,
               "danmaku layer exposes position + dodge params (dodge off by default)");
        check (std::abs (layer->getParam ("posX") - 0.5f) < 1e-4f
                   && std::abs (layer->getParam ("posY") - 0.40f) < 1e-4f,
               "danmaku layer position defaults follow pattern");
    }
    else
    {
        check (false, "registry creates DanmakuLayer");
    }

    check (registry.getCustomTypeIds().contains (defaultTypeId), "typeId listed in custom ids");
    check (storeDir.getChildFile (defaultId + ".json").existsAsFile(), "pattern json file exists");

    store.reload();
    check (store.getPatterns().size() == 4, "reload restores 4 patterns from disk");
    check (registry.create (defaultTypeId) != nullptr, "reload re-registers factory");

    if (const auto* stored = store.find (defaultId))
    {
        auto edited = *stored;
        edited.set ("count", 9.0f);
        edited.setRange ("speed", 0.30f, 0.42f);
        check (store.savePattern (edited), "overwrite existing pattern");
        check (store.getPatterns().size() == 4, "overwrite keeps pattern count");

        if (const auto* reloaded = store.find (defaultId))
        {
            const auto range = reloaded->getRange ("speed");
            check (reloaded->getChoice ("count") == 9
                       && std::abs (range.first - 0.30f) < 0.01f
                       && std::abs (range.second - 0.42f) < 0.01f,
                   "edited params persisted after overwrite");
        }
        else
        {
            check (false, "edited params persisted after overwrite");
        }
    }
    else
    {
        check (false, "store finds pattern after reload");
    }

    auto tempPattern = ms::DanmakuPattern::makeDefault();
    tempPattern.name = "临时删除测试";
    check (store.savePattern (tempPattern), "save temp pattern");
    const auto tempId = ms::DanmakuStore::sanitizeId (tempPattern.name);
    check (store.getPatterns().size() == 5, "temp pattern added");
    check (store.deletePattern (tempId), "delete temp pattern");
    check (store.getPatterns().size() == 4
               && ! registry.isCustomTypeId (ms::danmakuTypeIdFor (tempId))
               && ! storeDir.getChildFile (tempId + ".json").existsAsFile(),
           "delete removes pattern, registration and json file");

    // —— 2. 引擎模拟与渲染 ——
    const auto makeBeatFrame = [] (double t, ms::AnalysisFrame& frame)
    {
        const auto kick = std::exp (-std::fmod (t, 0.5) * 7.5);
        const auto sustain = std::exp (-std::fmod (t, 0.5) * 2.6);
        const auto hatPos = std::fmod (t, 0.25);
        const auto hatAccent = hatPos < 0.125 ? 1.0 : 0.55;
        frame.bass = (float) (0.14 + 0.72 * kick + 0.10 * sustain);
        frame.level = (float) (0.32 + 0.34 * sustain + 0.07 * std::sin (t * 1.9));
        frame.mid = frame.level * 0.55f;
        frame.treble = (float) (0.10 + 0.52 * std::exp (-hatPos * 15.0) * hatAccent);
    };

    const auto renderPattern = [&] (const ms::DanmakuPattern& pattern, int width, int height,
                                    double seconds, const juce::String& fileName)
    {
        ms::DanmakuEngine engine;
        engine.setPattern (pattern);
        engine.reset();

        ms::DanmakuPalette palette;
        palette.primary = pattern.colour;
        palette.secondary = pattern.colour2;
        palette.gradient = pattern.getBool ("gradient");

        const auto frames = (int) std::round (seconds * 60.0);
        ms::AnalysisFrame frame;

        for (int i = 0; i < frames; ++i)
        {
            makeBeatFrame ((double) i / 60.0, frame);
            engine.update (1.0f / 60.0f, frame, width, height);
        }

        juce::Image image (juce::Image::ARGB, width, height, true);

        {
            juce::Graphics g (image);
            juce::ColourGradient background (juce::Colour (0xff0c1729), 0.0f, 0.0f,
                                             juce::Colour (0xff04070d), 0.0f, (float) height, false);
            g.setGradientFill (background);
            g.fillRect (image.getBounds());
            engine.render (g, width, height, palette);
        }

        writePng (image, fileName);

        // 粗略测量纯渲染耗时（同一帧重复绘制取平均）
        double renderMs = 0.0;

        {
            juce::Image perfImage (juce::Image::ARGB, width, height, true);
            constexpr int perfRenders = 5;
            const auto perfStart = juce::Time::getMillisecondCounterHiRes();

            for (int k = 0; k < perfRenders; ++k)
            {
                juce::Graphics pg (perfImage);
                engine.render (pg, width, height, palette);
            }

            renderMs = (juce::Time::getMillisecondCounterHiRes() - perfStart) / (double) perfRenders;
        }

        log << "INFO " << fileName << " active=" << engine.getActiveCount()
            << " clock=" << juce::String (engine.getClock(), 2)
            << " renderMs=" << juce::String (renderMs, 2) << "\n";
        return engine.getActiveCount();
    };

    if (const auto* pattern = store.find (defaultId))
        check (renderPattern (*pattern, 960, 540, 4.0, "danmaku_default.png") > 0, "default pattern has active bullets");

    if (const auto* pattern = store.find (ms::DanmakuStore::sanitizeId ("红魔星环")))
        check (renderPattern (*pattern, 960, 540, 4.5, "danmaku_ring.png") > 0, "ring pattern has active bullets");

    if (const auto* pattern = store.find (ms::DanmakuStore::sanitizeId ("冰晶乱射")))
        check (renderPattern (*pattern, 960, 540, 3.2, "danmaku_scatter.png") > 0, "scatter pattern has active bullets");

    if (const auto* pattern = store.find (ms::DanmakuStore::sanitizeId ("泡沫双旋")))
        check (renderPattern (*pattern, 960, 540, 4.5, "danmaku_bubble.png") > 0, "bubble pattern has active bullets");

    // —— 镜像：孪生弹幕 ——
    {
        auto plainPattern = ms::DanmakuPattern::makeDefault();
        const auto plainActive = renderPattern (plainPattern, 960, 540, 4.0, "danmaku_mirror_off.png");

        auto mirrorPattern = plainPattern;
        mirrorPattern.set ("mirror", 1.0f);
        mirrorPattern.set ("mirrorNormal", 0.0f);
        const auto mirrorActive = renderPattern (mirrorPattern, 960, 540, 4.0, "danmaku_mirror.png");
        check (mirrorActive >= plainActive + plainActive * 3 / 4, "mirror doubles active bullets");

        ms::DanmakuPattern roundTrip;
        check (roundTrip.fromJson (mirrorPattern.toJson()) && roundTrip.getBool ("mirror")
                   && std::abs (roundTrip.get ("mirrorNormal")) < 0.01f
                   && roundTrip.describe().contains ("镜像"),
               "mirror params survive json round trip and appear in summary");

        mirrorPattern.set ("mirrorNormal", 45.0f);
        const auto diagActive = renderPattern (mirrorPattern, 960, 540, 4.0, "danmaku_mirror_diag.png");
        check (diagActive > plainActive, "diagonal mirror axis still spawns twins");
    }

    // —— 轨迹形态（波浪 / 环绕 / 反弹 / 回旋）与拖尾光带 ——
    {
        const auto renderOnce = [&] (const ms::DanmakuPattern& pattern, double seconds, const juce::String& fileName)
        {
            ms::DanmakuEngine engine;
            engine.setPattern (pattern);
            engine.reset();

            ms::DanmakuPalette palette;
            palette.primary = pattern.colour;
            palette.secondary = pattern.colour2;
            palette.gradient = pattern.getBool ("gradient");

            ms::AnalysisFrame frame;
            const auto frames = (int) std::round (seconds * 60.0);

            for (int i = 0; i < frames; ++i)
            {
                makeBeatFrame ((double) i / 60.0, frame);
                engine.update (1.0f / 60.0f, frame, 960, 540);
            }

            juce::Image image (juce::Image::ARGB, 960, 540, true);

            {
                juce::Graphics g (image);
                g.fillAll (juce::Colours::black);
                engine.render (g, 960, 540, palette);
            }

            if (fileName.isNotEmpty())
                writePng (image, fileName);

            return std::pair<int, juce::Image> (engine.getActiveCount(), std::move (image));
        };

        const auto differingPixels = [] (const juce::Image& a, const juce::Image& b)
        {
            int count = 0;

            for (int y = 0; y < a.getHeight(); y += 2)
                for (int x = 0; x < a.getWidth(); x += 2)
                {
                    const auto ca = a.getPixelAt (x, y);
                    const auto cb = b.getPixelAt (x, y);

                    if (std::abs ((int) ca.getRed() - (int) cb.getRed()) > 24
                        || std::abs ((int) ca.getGreen() - (int) cb.getGreen()) > 24
                        || std::abs ((int) ca.getBlue() - (int) cb.getBlue()) > 24)
                        ++count;
                }

            return count;
        };

        auto basePattern = ms::DanmakuPattern::makeDefault();
        basePattern.name = "轨迹对比";
        const auto plainResult = renderOnce (basePattern, 3.0, "danmaku_traj_standard.png");
        check (plainResult.first > 0, "standard trajectory renders active bullets");

        // 波浪：垂直摆动前进
        {
            auto wavePattern = basePattern;
            wavePattern.name = "波浪轨迹";
            wavePattern.set ("motion", (float) ms::DanmakuMotion::wave);
            wavePattern.set ("waveAmp", 0.07f);
            wavePattern.set ("waveFreq", 1.2f);

            const auto waveResult = renderOnce (wavePattern, 3.0, "danmaku_traj_wave.png");
            check (waveResult.first > 0 && differingPixels (waveResult.second, plainResult.second) > 500,
                   "wave trajectory renders a visibly different path");
        }

        // 环绕：绕发射点螺旋外扩
        {
            auto orbitPattern = basePattern;
            orbitPattern.name = "星轨环绕";
            orbitPattern.set ("motion", (float) ms::DanmakuMotion::orbit);
            orbitPattern.set ("waveFreq", 0.55f);
            orbitPattern.set ("emitter", (float) ms::DanmakuEmitter::staticPoint);
            orbitPattern.set ("formation", (float) ms::DanmakuFormation::ring);
            orbitPattern.set ("count", 8.0f);
            orbitPattern.setRange ("interval", 0.22f, 0.26f);
            orbitPattern.setRange ("speed", 0.14f, 0.20f);
            orbitPattern.setRange ("life", 2.8f, 3.4f);
            orbitPattern.set ("bullet", (float) ms::DanmakuBullet::orb);
            orbitPattern.setRange ("size", 5.0f, 8.0f);
            orbitPattern.set ("hueFlow", 0.30f);
            orbitPattern.set ("trail", 0.80f);
            orbitPattern.set ("musicSpin", 0.0f);
            orbitPattern.set ("bassTrigger", 0.0f);

            const auto orbitResult = renderOnce (orbitPattern, 2.6, "danmaku_traj_orbit.png");
            orbitPattern.set ("motion", (float) ms::DanmakuMotion::standard);
            const auto orbitPlain = renderOnce (orbitPattern, 2.6, "");
            check (orbitResult.first > 0 && differingPixels (orbitResult.second, orbitPlain.second) > 500,
                   "orbit trajectory spirals away from the emitter");
        }

        // 反弹：碰边反射，不会飞出画面被回收
        {
            auto bouncePattern = basePattern;
            bouncePattern.name = "弹跳流星";
            bouncePattern.set ("motion", (float) ms::DanmakuMotion::bounce);
            bouncePattern.set ("emitter", (float) ms::DanmakuEmitter::staticPoint);
            bouncePattern.set ("formation", (float) ms::DanmakuFormation::scatter);
            bouncePattern.set ("count", 2.0f);
            bouncePattern.set ("spread", 360.0f);
            bouncePattern.setRange ("interval", 0.35f, 0.45f);
            bouncePattern.setRange ("speed", 0.42f, 0.58f);
            bouncePattern.setRange ("life", 3.5f, 4.5f);
            bouncePattern.set ("bullet", (float) ms::DanmakuBullet::orb);
            bouncePattern.set ("trail", 0.90f);
            bouncePattern.set ("musicSpin", 0.0f);
            bouncePattern.set ("bassTrigger", 0.0f);

            const auto bounceResult = renderOnce (bouncePattern, 2.6, "danmaku_traj_bounce.png");
            check (bounceResult.first > 0, "bounce trajectory renders active bullets");

            auto bouncePersist = bouncePattern;
            bouncePersist.set ("count", 6.0f);
            bouncePersist.set ("burstTime", 0.12f);
            bouncePersist.set ("restTime", 30.0f);
            bouncePersist.setRange ("speed", 0.60f, 0.60f);
            bouncePersist.setRange ("life", 4.0f, 4.0f);

            auto plainPersist = bouncePersist;
            plainPersist.set ("motion", (float) ms::DanmakuMotion::standard);

            const auto bounceKept = renderOnce (bouncePersist, 2.5, "").first;
            const auto plainGone = renderOnce (plainPersist, 2.5, "").first;
            check (bounceKept > 0 && plainGone == 0, "bounce trajectory keeps bullets inside the stage");
            log << "INFO bounce persist: bounce=" << bounceKept << " standard=" << plainGone << "\n";
        }

        // 回旋：飞出后减速折返发射点
        {
            auto boomPattern = basePattern;
            boomPattern.name = "回旋之羽";
            boomPattern.set ("motion", (float) ms::DanmakuMotion::boomerang);
            boomPattern.set ("emitter", (float) ms::DanmakuEmitter::staticPoint);
            boomPattern.set ("formation", (float) ms::DanmakuFormation::ring);
            boomPattern.set ("count", 10.0f);
            boomPattern.setRange ("interval", 0.28f, 0.34f);
            boomPattern.setRange ("speed", 0.34f, 0.42f);
            boomPattern.setRange ("life", 1.8f, 2.2f);
            boomPattern.set ("bullet", (float) ms::DanmakuBullet::kunai);
            boomPattern.set ("trail", 0.85f);
            boomPattern.set ("musicSpin", 0.0f);
            boomPattern.set ("bassTrigger", 0.0f);

            const auto boomResult = renderOnce (boomPattern, 2.4, "danmaku_traj_boomerang.png");
            boomPattern.set ("motion", (float) ms::DanmakuMotion::standard);
            const auto boomPlain = renderOnce (boomPattern, 2.4, "");
            check (boomResult.first > 0 && differingPixels (boomResult.second, boomPlain.second) > 500,
                   "boomerang trajectory flies out and returns");
        }

        // 拖尾光带：关闭与拉满时画面应有明显差异
        {
            auto trailOff = basePattern;
            trailOff.set ("trail", 0.0f);
            auto trailFull = basePattern;
            trailFull.set ("trail", 1.0f);

            const auto offResult = renderOnce (trailOff, 3.0, "danmaku_trail_off.png");
            const auto fullResult = renderOnce (trailFull, 3.0, "danmaku_trail_full.png");
            check (offResult.first > 0 && fullResult.first > 0
                       && differingPixels (fullResult.second, offResult.second) > 500,
                   "trail ribbon renders a visible tapered glow");
        }

        // 轨迹参数 JSON 往返与概要
        auto motionRound = basePattern;
        motionRound.set ("motion", (float) ms::DanmakuMotion::orbit);
        motionRound.set ("waveAmp", 0.06f);
        motionRound.set ("waveFreq", 1.35f);
        ms::DanmakuPattern motionParsed;
        check (motionParsed.fromJson (motionRound.toJson())
                   && motionParsed.getChoice ("motion") == ms::DanmakuMotion::orbit
                   && std::abs (motionParsed.get ("waveAmp") - 0.06f) < 1e-3f
                   && std::abs (motionParsed.get ("waveFreq") - 1.35f) < 1e-3f
                   && motionParsed.describe().contains ("轨迹：环绕"),
               "trajectory params survive json round trip and appear in summary");
    }

    if (const auto* pattern = store.find (defaultId))
        check (renderPattern (*pattern, 1920, 1080, 4.0, "danmaku_default_1080p.png") > 0, "1080p render works");

    // —— 3. 预设序列化往返 ——
    {
        ms::Theme theme;
        ms::VisualizerRenderer renderer;

        if (auto layer = registry.create (defaultTypeId))
            renderer.addLayer (std::move (layer));

        const auto state = ms::PresetStore::toJson (theme, renderer);
        ms::Theme restoredTheme;
        ms::VisualizerRenderer restoredRenderer;
        const auto ok = ms::PresetStore::fromJson (state, restoredTheme, restoredRenderer);

        check (ok && restoredRenderer.getLayers().size() == 1
                   && restoredRenderer.getLayers()[0]->getTypeId() == defaultTypeId
                   && dynamic_cast<ms::DanmakuLayer*> (restoredRenderer.getLayers()[0].get()) != nullptr,
               "PresetStore roundtrip keeps danmaku layer");
    }

    // —— 4. 编辑器界面截图 ——
    {
        ms::AppLookAndFeel lookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        const auto ringId = ms::DanmakuStore::sanitizeId ("红魔星环");

        ms::DanmakuEditorComponent editor;
        editor.setSize (ms::DanmakuEditorComponent::preferredWidth, ms::DanmakuEditorComponent::preferredHeight);

        if (const auto* pattern = store.find (ringId))
            editor.loadPattern (*pattern, true);

        check (editor.getEditingId() == ringId, "editor loads saved pattern id");

        auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        writePng (image, "danmaku_editor.png");

        // 切到「外观」页签再截一张，检查颜色按钮与外观参数的排布
        for (auto* child : editor.getChildren())
        {
            if (auto* button = dynamic_cast<juce::Button*> (child))
            {
                if (button->getButtonText() == "外观" && button->onClick != nullptr)
                {
                    button->onClick();
                    break;
                }
            }
        }

        auto appearanceImage = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        writePng (appearanceImage, "danmaku_editor_appearance.png");

        // 切到「镜像」页签再截一张，检查镜像开关与法线角度控件
        for (auto* child : editor.getChildren())
        {
            if (auto* button = dynamic_cast<juce::Button*> (child))
            {
                if (button->getButtonText() == "镜像" && button->onClick != nullptr)
                {
                    button->onClick();
                    break;
                }
            }
        }

        auto mirrorImage = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        writePng (mirrorImage, "danmaku_editor_mirror.png");

        // 切到「运动」页签再截一张，检查轨迹形态与轨迹幅度 / 频率控件
        for (auto* child : editor.getChildren())
        {
            if (auto* button = dynamic_cast<juce::Button*> (child))
            {
                if (button->getButtonText() == "运动" && button->onClick != nullptr)
                {
                    button->onClick();
                    break;
                }
            }
        }

        auto motionEditorImage = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        writePng (motionEditorImage, "danmaku_editor_motion.png");

        // 空白新弹幕（默认参数、阵型页签）
        ms::DanmakuEditorComponent freshEditor;
        freshEditor.setSize (ms::DanmakuEditorComponent::preferredWidth, ms::DanmakuEditorComponent::preferredHeight);
        freshEditor.loadPattern (ms::DanmakuPattern::makeDefault(), false);

        auto freshImage = freshEditor.createComponentSnapshot (freshEditor.getLocalBounds(), true, 1.0f);
        writePng (freshImage, "danmaku_editor_new.png");

        // 「添加效果」画廊：内置效果 + 自定义弹幕，并验证点击卡片添加 / 取消
        {
            ms::VisualizerRenderer galleryRenderer;
            int lastSelection = -99;
            auto gallery = ms::createEffectGallery (galleryRenderer, [&lastSelection] (int index)
            {
                lastSelection = index;
            });

            juce::Button* starCard = nullptr;

            for (auto* child : gallery->getChildren())
            {
                if (auto* button = dynamic_cast<juce::Button*> (child))
                {
                    if (button->getButtonText().contains ("星屑螺旋"))
                        starCard = button;
                }
            }

            check (starCard != nullptr, "gallery shows saved danmaku card");

            // 自定义弹幕卡片自带「水平 / 垂直」位置滑块（每个自定义弹幕 2 个）
            int gallerySliders = 0;

            for (auto* child : gallery->getChildren())
            {
                if (auto* slider = dynamic_cast<juce::Slider*> (child))
                {
                    if (slider->isHorizontal() && slider->getMinimum() == 0.0 && slider->getMaximum() == 1.0)
                        ++gallerySliders;
                }
            }

            check (gallerySliders == (int) store.getPatterns().size() * 2, "gallery danmaku cards show position sliders");

            juce::Slider* starPosX = nullptr;
            juce::Slider* starPosY = nullptr;

            if (starCard != nullptr)
            {
                std::vector<juce::Slider*> starSliders;

                for (auto* child : gallery->getChildren())
                {
                    if (auto* slider = dynamic_cast<juce::Slider*> (child))
                    {
                        if (slider->isHorizontal()
                            && slider->getX() > starCard->getX()
                            && slider->getRight() <= starCard->getRight()
                            && slider->getY() > starCard->getBottom()
                            && slider->getY() - starCard->getY() < 100)
                        {
                            starSliders.push_back (slider);
                        }
                    }
                }

                std::sort (starSliders.begin(), starSliders.end(),
                           [] (juce::Slider* a, juce::Slider* b) { return a->getY() < b->getY(); });

                if (starSliders.size() >= 2)
                {
                    starPosX = starSliders[0];
                    starPosY = starSliders[1];
                }
            }

            check (starPosX != nullptr && starPosY != nullptr, "star danmaku card has horizontal + vertical sliders");

            if (starCard != nullptr)
            {
                starCard->onClick();
                check (galleryRenderer.getLayers().size() == 1 && lastSelection == 0
                           && starCard->getButtonText().startsWith ("已添加 · "),
                       "gallery card click adds danmaku layer");

                if (starPosX != nullptr && starPosY != nullptr && galleryRenderer.getLayers().size() == 1)
                {
                    auto& starLayer = *galleryRenderer.getLayers()[0];
                    check (std::abs (starPosX->getValue() - (double) starLayer.getParam ("posX")) < 1e-3
                               && std::abs (starPosY->getValue() - (double) starLayer.getParam ("posY")) < 1e-3,
                           "gallery position sliders start from danmaku layer position");

                    starPosX->setValue (0.25, juce::sendNotificationSync);
                    starPosY->setValue (0.70, juce::sendNotificationSync);
                    check (std::abs (starLayer.getParam ("posX") - 0.25f) < 1e-3f
                               && std::abs (starLayer.getParam ("posY") - 0.70f) < 1e-3f,
                           "gallery position sliders live-update installed danmaku layer");
                }

                starCard->onClick();
                check (galleryRenderer.getLayers().empty() && lastSelection == -1
                           && ! starCard->getButtonText().startsWith ("已添加 · "),
                       "gallery card second click removes danmaku layer");

                // 未添加时预设位置：拖动滑块后点击卡片，新图层直接采用滑块位置
                if (starPosX != nullptr && starPosY != nullptr)
                {
                    starPosX->setValue (0.30);
                    starPosY->setValue (0.60);
                }

                starCard->onClick();

                if (galleryRenderer.getLayers().size() == 1 && starPosX != nullptr && starPosY != nullptr)
                {
                    auto& starLayer = *galleryRenderer.getLayers()[0];
                    check (std::abs (starLayer.getParam ("posX") - 0.30f) < 1e-3f
                               && std::abs (starLayer.getParam ("posY") - 0.60f) < 1e-3f,
                           "gallery applies preset position when adding danmaku");
                }
                else
                {
                    check (false, "gallery applies preset position when adding danmaku");
                }
            }

            // 截图时保留「已添加」状态
            gallery->setSize (gallery->getWidth(), gallery->getHeight());

            // 画廊自绘背景；仍先铺一层对话框底色（0xff070b13）再离屏绘制
            juce::Image galleryImage (juce::Image::ARGB, gallery->getWidth(), gallery->getHeight(), true);

            {
                juce::Graphics g (galleryImage);
                g.fillAll (juce::Colour (0xff070b13));
                gallery->paintEntireComponent (g, true);
            }

            writePng (galleryImage, "effect_gallery.png");
            log << "INFO effect_gallery.png size=" << gallery->getWidth() << "x" << gallery->getHeight() << "\n";
        }

        // 图层面板：「添加效果」旁的新建弹幕按钮 + 选中弹幕层时的层设置提示
        {
            ms::VisualizerRenderer panelRenderer;

            if (auto layer = registry.create (defaultTypeId))
                panelRenderer.addLayer (std::move (layer));

            ms::Theme panelTheme;
            ms::LayerPanel panel (panelRenderer, panelTheme, [] {});
            panel.setSize (306, 640);
            panel.refresh();
            auto panelImage = panel.createComponentSnapshot (panel.getLocalBounds(), true, 1.0f);
            writePng (panelImage, "layer_panel.png");
        }

        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    ms::DanmakuStore::setStorageDirectoryOverride (juce::File());

    log << (failures == 0 ? "OK" : "FAILURES=" + juce::String (failures)) << "\n";
    outputDir.getChildFile ("selftest_danmaku.log").replaceWithText (log);
}

void runDodgeSelfTest (const juce::File& outputDir)
{
    outputDir.createDirectory();

    juce::String log;
    int failures = 0;

    const auto check = [&log, &failures] (bool condition, const juce::String& label)
    {
        log << (condition ? "PASS " : "FAIL ") << label << "\n";

        if (! condition)
            ++failures;
    };

    const auto writePng = [&outputDir] (const juce::Image& image, const juce::String& fileName)
    {
        auto file = outputDir.getChildFile (fileName);
        file.deleteFile();

        if (auto stream = file.createOutputStream())
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }
    };

    const auto makeBeatFrame = [] (double t, ms::AnalysisFrame& frame)
    {
        const auto kick = std::exp (-std::fmod (t, 0.5) * 7.5);
        const auto sustain = std::exp (-std::fmod (t, 0.5) * 2.6);
        frame.bass = (float) (0.14 + 0.72 * kick + 0.10 * sustain);
        frame.level = (float) (0.32 + 0.34 * sustain + 0.07 * std::sin (t * 1.9));
        frame.mid = frame.level * 0.55f;
        frame.treble = (float) (0.10 + 0.52 * std::exp (-std::fmod (t, 0.25) * 15.0));
    };

    const ms::AnalysisFrame quietFrame {};
    const float aspect = 16.0f / 9.0f;
    ms::DanmakuPalette palette;

    // ---- 自测用弹幕规则 ----
    // 「安静」规则：只偶发一颗迅速消失、且远离自机的小弹，用于纯玩法逻辑测试
    const auto makeQuietPattern = [] (const juce::String& name)
    {
        auto pattern = ms::DanmakuPattern::makeDefault();
        pattern.name = name;
        pattern.set ("emitter", (float) ms::DanmakuEmitter::staticPoint);
        pattern.set ("posX", 0.05f);
        pattern.set ("posY", 0.5f);
        pattern.set ("moveRadius", 0.0f);
        pattern.set ("posJitter", 0.0f);
        pattern.set ("formation", (float) ms::DanmakuFormation::fan);
        pattern.set ("count", 1.0f);
        pattern.set ("spread", 0.0f);
        pattern.set ("rings", 1.0f);
        pattern.set ("angleStep", 0.0f);
        pattern.set ("dirMode", (float) ms::DanmakuAim::fixedAngle);
        pattern.set ("dirAngle", 0.0f);
        pattern.set ("angleJitter", 0.0f);
        pattern.set ("musicSpin", 0.0f);
        pattern.set ("accel", 0.0f);
        pattern.set ("bend", 0.0f);
        pattern.set ("expand", 0.0f);
        pattern.set ("hueFlow", 0.0f);
        pattern.set ("colourRandom", 0.0f);
        pattern.set ("bassSize", 0.0f);
        pattern.set ("trebleSparkle", 0.0f);
        pattern.set ("trail", 0.0f);
        pattern.set ("glow", 0.6f);
        pattern.setRange ("speed", 0.02f, 0.02f);
        pattern.setRange ("life", 0.2f, 0.2f);
        pattern.setRange ("size", 4.0f, 4.0f);
        pattern.setRange ("interval", 1.2f, 1.2f);
        pattern.set ("burstTime", 0.05f);
        pattern.set ("restTime", 6.0f);
        pattern.set ("bassTrigger", 0.0f);
        pattern.ensureDefaults();
        return pattern;
    };

    // 单列直落弹：固定水平位置 posX（0..1 归一化到画面宽度）、速度与发射间隔
    const auto makeStreamPattern = [] (const juce::String& name, float posX, float speed, float interval)
    {
        auto pattern = ms::DanmakuPattern::makeDefault();
        pattern.name = name;
        pattern.set ("emitter", (float) ms::DanmakuEmitter::staticPoint);
        pattern.set ("posX", posX);
        pattern.set ("posY", 0.2f);
        pattern.set ("moveRadius", 0.0f);
        pattern.set ("posJitter", 0.0f);
        pattern.set ("formation", (float) ms::DanmakuFormation::fan);
        pattern.set ("count", 1.0f);
        pattern.set ("spread", 0.0f);
        pattern.set ("rings", 1.0f);
        pattern.set ("angleStep", 0.0f);
        pattern.set ("dirMode", (float) ms::DanmakuAim::fixedAngle);
        pattern.set ("dirAngle", 90.0f);
        pattern.set ("angleJitter", 0.0f);
        pattern.set ("musicSpin", 0.0f);
        pattern.setRange ("speed", speed, speed);
        pattern.setRange ("life", 5.0f, 5.0f);
        pattern.setRange ("size", 5.0f, 5.0f);
        pattern.setRange ("interval", interval, interval);
        pattern.set ("burstTime", 0.0f);
        pattern.set ("restTime", 0.0f);
        pattern.set ("bassTrigger", 0.0f);
        pattern.set ("accel", 0.0f);
        pattern.set ("bend", 0.0f);
        pattern.set ("expand", 0.0f);
        pattern.set ("hueFlow", 0.0f);
        pattern.set ("colourRandom", 0.0f);
        pattern.set ("bassSize", 0.0f);
        pattern.set ("trebleSparkle", 0.0f);
        pattern.set ("trail", 0.0f);
        pattern.set ("glow", 0.8f);
        pattern.set ("bullet", (float) ms::DanmakuBullet::orb);
        pattern.ensureDefaults();
        return pattern;
    };

    // 演示用弹幕：弹体最大射程约 0.38 舞台单位，自机在底部（y ≥ 0.845）时不会被命中
    const auto makeShowPattern = []()
    {
        auto pattern = ms::DanmakuPattern::makeDefault();
        pattern.name = "舞台演示";
        pattern.colour = juce::Colour (0xfff25c7a);
        pattern.colour2 = juce::Colour (0xfff2b45c);
        pattern.set ("gradient", 1.0f);
        pattern.set ("emitter", (float) ms::DanmakuEmitter::circle);
        pattern.set ("posX", 0.5f);
        pattern.set ("posY", 0.30f);
        pattern.set ("moveRadius", 0.10f);
        pattern.set ("moveSpeed", 0.34f);
        pattern.set ("movePhase", 0.0f);
        pattern.set ("posJitter", 0.0f);
        pattern.set ("formation", (float) ms::DanmakuFormation::ring);
        pattern.set ("count", 14.0f);
        pattern.set ("spread", 360.0f);
        pattern.set ("rings", 1.0f);
        pattern.set ("angleStep", 11.0f);
        pattern.set ("ringAngle", 0.0f);
        pattern.set ("dirMode", (float) ms::DanmakuAim::randomDirection);
        pattern.set ("angleJitter", 0.0f);
        pattern.set ("musicSpin", 0.0f);
        pattern.setRange ("speed", 0.20f, 0.26f);
        pattern.setRange ("life", 1.10f, 1.45f);
        pattern.setRange ("size", 5.0f, 7.5f);
        pattern.setRange ("interval", 0.16f, 0.20f);
        pattern.set ("burstTime", 0.0f);
        pattern.set ("restTime", 0.0f);
        pattern.set ("bassTrigger", 0.0f);
        pattern.set ("accel", 0.0f);
        pattern.set ("bend", 0.0f);
        pattern.set ("expand", 0.0f);
        pattern.set ("hueFlow", 0.16f);
        pattern.set ("colourRandom", 0.25f);
        pattern.set ("glow", 0.85f);
        pattern.set ("trail", 0.28f);
        pattern.set ("spin", 40.0f);
        pattern.set ("bassSize", 0.35f);
        pattern.set ("trebleSparkle", 0.25f);
        pattern.set ("bullet", (float) ms::DanmakuBullet::star);
        pattern.set ("dodge", 1.0f);
        pattern.ensureDefaults();
        return pattern;
    };

    const auto paintStageBackground = [] (juce::Graphics& g, int width, int height)
    {
        juce::ColourGradient bg (juce::Colour (0xff0c1729), 0.0f, 0.0f,
                                 juce::Colour (0xff04070d), 0.0f, (float) height, false);
        g.setGradientFill (bg);
        g.fillRect (0, 0, width, height);
    };

    // ======================= 1. 自机贴图 =======================
    {
        const auto& texture = ms::CharacterSprite::getTexture();
        check (texture.isValid() && texture.getWidth() == 320 && texture.getHeight() == 416,
               "sprite: texture baked at 2x logical size");

        juce::Image image (juce::Image::ARGB, 480, 624, true);

        {
            juce::Graphics g (image);
            juce::ColourGradient bg (juce::Colour (0xff16213a), 0.0f, 0.0f,
                                     juce::Colour (0xff070b14), 0.0f, 624.0f, false);
            g.setGradientFill (bg);
            g.fillRect (image.getBounds());

            const float scale = 2.4f;
            const float spriteW = ms::CharacterSprite::logicalWidth * scale;
            const float spriteH = ms::CharacterSprite::logicalHeight * scale;
            ms::CharacterSprite::draw (g, { (480.0f - spriteW) * 0.5f, (624.0f - spriteH) * 0.5f, spriteW, spriteH }, 1.0f);
        }

        writePng (image, "dodge_character.png");
    }

    // 推进引擎 + 玩法的辅助函数
    const auto advance = [&] (ms::DanmakuEngine& eng, ms::DanmakuGame& game, const ms::DanmakuDodgeInput& input,
                              int frames, float dt = 1.0f / 60.0f)
    {
        for (int i = 0; i < frames; ++i)
        {
            eng.update (dt, quietFrame, 960, 540);
            game.update (dt, eng, aspect, input, palette, false);
        }
    };

    // ======================= 2. 初始状态 / 移动 / 低速 =======================
    {
        ms::DanmakuEngine engine;
        engine.setPattern (makeQuietPattern ("空"));
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);

        const auto p0 = game.getPlayerPosition();
        check (std::abs (p0.x - aspect * 0.5f) < 1e-4f && std::abs (p0.y - 0.86f) < 1e-4f,
               "reset: player starts at bottom center");
        check (game.getLives() == 3 && game.getBombs() == 2 && game.getGraze() == 0 && game.getHits() == 0
                   && ! game.isGameOver() && game.isInvulnerable(),
               "reset: lives / bombs / graze filled, spawn protection active");

        ms::DanmakuDodgeInput right;
        right.moveX = 1.0f;
        advance (engine, game, right, 60);
        const auto pRight = game.getPlayerPosition();
        check (std::abs ((pRight.x - p0.x) - 0.62f) < 0.012f && std::abs (pRight.y - p0.y) < 1e-3f,
               "move right 1s travels moveSpeed (0.62 stage units)");

        engine.reset();
        game.reset (aspect);
        ms::DanmakuDodgeInput focusRight;
        focusRight.moveX = 1.0f;
        focusRight.focus = true;
        advance (engine, game, focusRight, 60);
        const auto pFocus = game.getPlayerPosition();
        check (std::abs ((pFocus.x - p0.x) - 0.248f) < 0.012f && game.isFocused(),
               "focus move is about 40% speed");

        engine.reset();
        game.reset (aspect);
        ms::DanmakuDodgeInput diagonal;
        diagonal.moveX = 1.0f;
        diagonal.moveY = -1.0f;
        advance (engine, game, diagonal, 60);
        const auto pDiag = game.getPlayerPosition();
        const float diagDist = std::sqrt ((pDiag.x - p0.x) * (pDiag.x - p0.x) + (pDiag.y - p0.y) * (pDiag.y - p0.y));
        check (std::abs (diagDist - 0.62f) < 0.012f, "diagonal move is normalized");

        engine.reset();
        game.reset (aspect);
        advance (engine, game, right, 300);
        const auto pRightClamp = game.getPlayerPosition();
        ms::DanmakuDodgeInput up;
        up.moveY = -1.0f;
        advance (engine, game, up, 300);
        const auto pTopClamp = game.getPlayerPosition();
        check (std::abs (pRightClamp.x - (aspect - 0.024f)) < 1e-3f && std::abs (pTopClamp.y - 0.06f) < 1e-3f,
               "player is clamped to the playfield bounds");

        log << "INFO move p0=(" << juce::String (p0.x, 3) << "," << juce::String (p0.y, 3) << ") right=("
            << juce::String (pRight.x, 3) << "," << juce::String (pRight.y, 3) << ") focus=("
            << juce::String (pFocus.x, 3) << "," << juce::String (pFocus.y, 3) << ") diag=("
            << juce::String (pDiag.x, 3) << "," << juce::String (pDiag.y, 3) << ")\n";
    }

    // ======================= 2b. 层参数运行中同步 =======================
    {
        ms::DanmakuEngine engine;
        engine.setPattern (makeQuietPattern ("空"));
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);
        const ms::DanmakuDodgeInput idle;

        ms::DanmakuDodgeSettings settings;
        settings.maxLives = 5;
        settings.maxBombs = 4;
        game.setSettings (settings);
        game.update (1.0f / 60.0f, engine, aspect, idle, palette, false);
        check (game.getLives() == 5 && game.getBombs() == 4, "raising caps while alive adds lives and bombs");

        settings.maxLives = 2;
        settings.maxBombs = 1;
        game.setSettings (settings);
        check (game.getLives() == 2 && game.getBombs() == 1, "lowering caps while alive clamps lives and bombs");

        game.reset (aspect);
        check (game.getLives() == 2 && game.getBombs() == 1 && game.getHits() == 0, "reset uses updated settings");
    }

    // ======================= 3. 被弹 / 无敌 / 擦弹 / 灵击 / 结算 =======================
    {
        ms::DanmakuEngine engine;
        engine.setPattern (makeStreamPattern ("自测直落弹", 0.5f, 0.30f, 0.9f));
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);

        const ms::DanmakuDodgeInput idle;
        bool hitSeen = false;
        float hitTime = 0.0f;

        for (int i = 0; i < 60 * 4 && ! hitSeen; ++i)
        {
            advance (engine, game, idle, 1);

            if (game.getHits() > 0)
            {
                hitSeen = true;
                hitTime = (float) (i + 1) / 60.0f;
            }
        }

        check (hitSeen && hitTime > 1.0f && hitTime < 3.2f, "idle player is hit once spawn protection expires");
        check (game.getLives() == 2 && game.getHits() == 1 && game.isInvulnerable()
                   && game.getInvulnerableTime() > 2.0f,
               "hit costs one life and grants respawn invulnerability");
        const auto respawn = game.getPlayerPosition();
        check (std::abs (respawn.x - aspect * 0.5f) < 1e-3f && std::abs (respawn.y - 0.86f) < 1e-3f,
               "hit respawns player at bottom center");
        log << "INFO first hit at t=" << juce::String (hitTime, 2) << "s lives=" << game.getLives()
            << " invuln=" << juce::String (game.getInvulnerableTime(), 2) << "\n";

        advance (engine, game, idle, 30);
        check (game.getHits() == 1, "respawn invulnerability prevents an immediate second hit");
    }

    {
        // 擦弹：弹列偏离自机 0.04 舞台单位——在擦弹范围内、判定范围外
        ms::DanmakuEngine engine;
        engine.setPattern (makeStreamPattern ("自测擦弹弹", 0.5f + 0.04f / aspect, 0.30f, 0.5f));
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);

        const ms::DanmakuDodgeInput idle;
        advance (engine, game, idle, 200);

        check (game.getGraze() > 0 && game.getHits() == 0 && game.getLives() == 3,
               "near miss counts as graze without a hit");
        check (game.getGraze() <= 8, "each bullet is grazed only once");
        log << "INFO graze=" << game.getGraze() << " hits=" << game.getHits() << "\n";
    }

    {
        ms::DanmakuEngine engine;
        engine.setPattern (makeStreamPattern ("自测灵击弹", 0.5f, 0.30f, 0.12f));
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);
        const ms::DanmakuDodgeInput idle;
        advance (engine, game, idle, 48);

        const int activeBefore = engine.getActiveCount();
        ms::DanmakuDodgeInput bomb;
        bomb.bombPressed = true;
        advance (engine, game, bomb, 1);

        check (activeBefore >= 4 && engine.getActiveCount() == 0 && game.getClearedByBomb() == activeBefore,
               "bomb clears every bullet on screen");
        check (game.getBombs() == 1 && game.getInvulnerableTime() > 1.0f,
               "bomb costs one bomb and grants invulnerability");

        advance (engine, game, bomb, 1);
        check (game.getBombs() == 0, "second bomb consumes the last bomb");

        advance (engine, game, idle, 20);
        const int activeBeforeFailedBomb = engine.getActiveCount();
        advance (engine, game, bomb, 1);
        check (activeBeforeFailedBomb > 0 && engine.getActiveCount() > 0 && game.getBombs() == 0,
               "bomb press without bombs left has no effect");
    }

    {
        ms::DanmakuEngine engine;
        engine.setPattern (makeStreamPattern ("自测满身疮痍弹", 0.5f, 0.30f, 0.45f));
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);
        const ms::DanmakuDodgeInput idle;

        int guard = 0;

        while (! game.isGameOver() && guard++ < 60 * 20)
            advance (engine, game, idle, 1);

        check (game.isGameOver() && game.getLives() == 0 && game.getHits() == 3 && ! game.isInvulnerable(),
               "three hits trigger game over");
        log << "INFO game over at t=" << juce::String (game.getSurvivalTime(), 2) << "s hits=" << game.getHits() << "\n";

        advance (engine, game, idle, 30);
        check (game.isGameOver() && game.getHits() == 3, "game over freezes hits");

        ms::DanmakuDodgeInput restart;
        restart.restartPressed = true;
        advance (engine, game, restart, 1);
        check (! game.isGameOver() && game.getLives() == 3 && game.getBombs() == 2 && game.getHits() == 0
                   && game.getGraze() == 0 && game.getSurvivalTime() < 0.05f && game.isInvulnerable(),
               "restart resets lives, bombs, graze and hits");
        check (engine.getActiveCount() == 0, "restart also resets the danmaku engine");
        const auto restarted = game.getPlayerPosition();
        check (std::abs (restarted.x - aspect * 0.5f) < 1e-3f && std::abs (restarted.y - 0.86f) < 1e-3f,
               "restart returns player to bottom center");
    }

    // 离线（cinematic）模式：忽略输入与伤害
    {
        ms::DanmakuEngine engine;
        engine.setPattern (makeStreamPattern ("自测离线弹", 0.5f, 0.30f, 0.2f));
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);

        ms::DanmakuDodgeInput input;
        input.moveX = 1.0f;
        input.moveY = -1.0f;
        input.bombPressed = true;
        input.restartPressed = true;

        for (int i = 0; i < 180; ++i)
        {
            engine.update (1.0f / 60.0f, quietFrame, 960, 540);
            game.update (1.0f / 60.0f, engine, aspect, input, palette, true);
        }

        const auto p = game.getPlayerPosition();
        check (std::abs (p.x - aspect * 0.5f) < 1e-4f && std::abs (p.y - 0.86f) < 0.012f,
               "cinematic mode idles at bottom center");
        check (game.getBombs() == 2 && game.getLives() == 3 && game.getHits() == 0 && ! game.isGameOver(),
               "cinematic mode ignores input and takes no damage");
    }

    // ======================= 4. 舞台截图（互动模式） =======================
    const auto captureStage = [&writePng, &paintStageBackground] (const juce::String& fileName, int width, int height,
                                                                   const ms::DanmakuEngine& engine,
                                                                   const ms::DanmakuGame& game,
                                                                   const ms::DanmakuPalette& stagePalette)
    {
        juce::Image image (juce::Image::ARGB, width, height, true);

        {
            juce::Graphics g (image);
            paintStageBackground (g, width, height);
            engine.render (g, width, height, stagePalette);
            game.render (g, width, height, stagePalette, false);
        }

        writePng (image, fileName);
    };

    const auto makeShowPalette = []
    {
        ms::DanmakuPalette p;
        p.primary = juce::Colour (0xfff25c7a);
        p.secondary = juce::Colour (0xfff2b45c);
        p.gradient = true;
        return p;
    }();

    // 舞台演示：移动、低速、HUD 与底部提示
    {
        const int width = 960;
        const int height = 540;

        ms::DanmakuEngine engine;
        engine.setPattern (makeShowPattern());
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);

        ms::AnalysisFrame frame;

        for (int i = 0; i < 252; ++i)
        {
            makeBeatFrame ((double) i / 60.0, frame);
            engine.update (1.0f / 60.0f, frame, width, height);

            ms::DanmakuDodgeInput in;

            if (i < 21)                     // 0.00 ~ 0.35 秒：向左
                in.moveX = -1.0f;
            else if (i >= 150 && i < 177)   // 2.50 ~ 2.95 秒：向右
                in.moveX = 1.0f;

            if (i >= 120)                   // 2.0 秒后按住 Shift 低速
                in.focus = true;

            game.update (1.0f / 60.0f, engine, aspect, in, makeShowPalette, false);
        }

        check (game.getHits() == 0 && ! game.isGameOver() && engine.getActiveCount() > 30,
               "stage scenario stays alive with active bullets");
        log << "INFO stage: lives=" << game.getLives() << " graze=" << game.getGraze()
            << " active=" << engine.getActiveCount() << " px=" << juce::String (game.getPlayerPosition().x, 3)
            << " focused=" << (game.isFocused() ? 1 : 0) << "\n";

        captureStage ("dodge_stage.png", width, height, engine, game, makeShowPalette);
    }

    // 低速（Shift）演示：判定点标记放大、环绕阴阳玉收紧
    {
        const int width = 960;
        const int height = 540;

        ms::DanmakuEngine engine;
        engine.setPattern (makeShowPattern());
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);

        ms::AnalysisFrame frame;

        for (int i = 0; i < 180; ++i)
        {
            makeBeatFrame ((double) i / 60.0, frame);
            engine.update (1.0f / 60.0f, frame, width, height);

            ms::DanmakuDodgeInput in;
            in.focus = true;

            if (i < 30)
                in.moveX = -1.0f;

            game.update (1.0f / 60.0f, engine, aspect, in, makeShowPalette, false);
        }

        check (game.isFocused() && game.getFocusAmount() > 0.9f, "focus state ramps to full when Shift is held");
        check (game.getHits() == 0, "focus scenario stays alive");

        captureStage ("dodge_focus.png", width, height, engine, game, makeShowPalette);
    }

    // 灵击演示
    {
        const int width = 960;
        const int height = 540;

        ms::DanmakuEngine engine;
        engine.setPattern (makeShowPattern());
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);

        ms::AnalysisFrame frame;

        for (int i = 0; i < 150; ++i)
        {
            makeBeatFrame ((double) i / 60.0, frame);
            engine.update (1.0f / 60.0f, frame, width, height);

            ms::DanmakuDodgeInput in;
            in.focus = true;

            if (i < 24)
                in.moveX = -1.0f;

            game.update (1.0f / 60.0f, engine, aspect, in, makeShowPalette, false);
        }

        ms::DanmakuDodgeInput bomb;
        bomb.focus = true;
        bomb.bombPressed = true;

        for (int i = 0; i < 9; ++i)
        {
            makeBeatFrame (2.5 + (double) i / 60.0, frame);
            engine.update (1.0f / 60.0f, frame, width, height);
            ms::DanmakuDodgeInput in = bomb;
            in.bombPressed = (i == 0);
            game.update (1.0f / 60.0f, engine, aspect, in, makeShowPalette, false);
        }

        check (game.getClearedByBomb() > 20 && game.getBombs() == 1, "bomb showcase clears the bullet field");
        log << "INFO bomb showcase: cleared=" << game.getClearedByBomb() << " bombs=" << game.getBombs() << "\n";

        captureStage ("dodge_bomb.png", width, height, engine, game, makeShowPalette);
    }

    // 被弹与结算界面
    {
        const int width = 960;
        const int height = 540;

        ms::DanmakuEngine engine;
        engine.setPattern (makeStreamPattern ("自测被弹演示", 0.5f, 0.30f, 0.45f));
        engine.reset();

        ms::DanmakuGame game;
        game.reset (aspect);

        ms::DanmakuPalette hitPalette;

        int guard = 0;

        while (game.getHits() < 1 && guard++ < 60 * 5)
            advance (engine, game, ms::DanmakuDodgeInput {}, 1);

        // 多推进几帧：让受击闪光仍可见，同时避开无敌闪烁的透明相位
        for (int i = 0; i < 12; ++i)
        {
            advance (engine, game, ms::DanmakuDodgeInput {}, 1);
            const auto blink = std::fmod (game.getClock(), 0.18f);

            if (i >= 2 && blink > 0.07f && blink < 0.15f)
                break;
        }

        check (game.getHits() == 1 && game.getHitFlash() > 0.5f, "hit showcase has an active hit flash");
        captureStage ("dodge_hit.png", width, height, engine, game, hitPalette);

        guard = 0;

        while (! game.isGameOver() && guard++ < 60 * 15)
            advance (engine, game, ms::DanmakuDodgeInput {}, 1);

        advance (engine, game, ms::DanmakuDodgeInput {}, 96);
        check (game.isGameOver() && game.getLives() == 0, "game over showcase reached 满身疮痍 screen");
        captureStage ("dodge_gameover.png", width, height, engine, game, hitPalette);
    }

    // ======================= 5. 层参数 / 预设往返 / 离线模式 / 图层面板 =======================
    {
        const auto storeDir = outputDir.getChildFile ("dodge_store");

        if (storeDir.exists())
            storeDir.deleteRecursively();

        storeDir.createDirectory();
        ms::DanmakuStore::setStorageDirectoryOverride (storeDir);

        auto& store = ms::DanmakuStore::getInstance();
        auto& registry = ms::LayerRegistry::getInstance();

        auto quietPattern = makeQuietPattern ("自测待机弹幕");
        check (store.savePattern (quietPattern), "dodge: save quiet pattern");
        const auto quietId = ms::DanmakuStore::sanitizeId ("自测待机弹幕");
        const auto typeId = ms::danmakuTypeIdFor (quietId);
        check (registry.isCustomTypeId (typeId), "dodge: pattern registered in layer registry");

        auto layerForCheck = registry.create (typeId);
        check (layerForCheck != nullptr && dynamic_cast<ms::DanmakuLayer*> (layerForCheck.get()) != nullptr,
               "dodge: registry creates DanmakuLayer");

        if (layerForCheck != nullptr)
        {
            const auto params = layerForCheck->getParameters();
            bool hasDodgeSwitch = false, hasSpeedParam = false, hasHitboxParam = false;
            bool hasLivesParam = false, hasBombsParam = false, dodgeLabelOk = false;
            bool hasPosXParam = false, hasPosYParam = false;

            for (const auto& p : params)
            {
                if (p.id == "dodge" && p.isBoolean && p.defaultValue < 0.5f)
                {
                    hasDodgeSwitch = true;
                    dodgeLabelOk = (p.name == juce::String::fromUTF8 ("弹幕游戏"));
                }
                if (p.id == "moveSpeed" && ! p.isBoolean) hasSpeedParam = true;
                if (p.id == "hitbox" && ! p.isBoolean) hasHitboxParam = true;
                if (p.id == "lives" && ! p.isBoolean) hasLivesParam = true;
                if (p.id == "bombs" && ! p.isBoolean) hasBombsParam = true;
                if (p.id == "posX" && ! p.isBoolean && std::abs (p.defaultValue - 0.05f) < 1e-4f) hasPosXParam = true;
                if (p.id == "posY" && ! p.isBoolean && std::abs (p.defaultValue - 0.5f) < 1e-4f) hasPosYParam = true;
            }

            check (params.size() == 7 && hasPosXParam && hasPosYParam && hasDodgeSwitch && hasSpeedParam
                       && hasHitboxParam && hasLivesParam && hasBombsParam,
                   "dodge: layer exposes position + 5 dodge params");
            check (dodgeLabelOk, "dodge: boolean switch is labelled 弹幕游戏");
            check (layerForCheck->getParam ("dodge") < 0.5f && layerForCheck->getParam ("lives") == 3.0f
                       && layerForCheck->getParam ("bombs") == 2.0f,
                   "dodge: layer defaults initialised (dodge off, 3 lives, 2 bombs)");
            check (std::abs (layerForCheck->getParam ("posX") - 0.05f) < 1e-4f
                       && std::abs (layerForCheck->getParam ("posY") - 0.5f) < 1e-4f,
                   "dodge: layer position defaults follow pattern");

            layerForCheck->setParam ("dodge", 1.0f);
            layerForCheck->setParam ("lives", 5.0f);
            layerForCheck->setParam ("bombs", 4.0f);
            layerForCheck->setParam ("moveSpeed", 0.90f);
            layerForCheck->setParam ("hitbox", 1.50f);
            layerForCheck->setParam ("posX", 0.72f);
            layerForCheck->setParam ("posY", 0.25f);

            if (auto copy = layerForCheck->cloneLayer())
            {
                const auto* dodgeCopy = dynamic_cast<const ms::DanmakuLayer*> (copy.get());
                check (dodgeCopy != nullptr && copy->getParam ("lives") == 5.0f && copy->getParam ("bombs") == 4.0f
                           && std::abs (copy->getParam ("moveSpeed") - 0.90f) < 1e-4f
                           && std::abs (copy->getParam ("hitbox") - 1.50f) < 1e-4f
                           && std::abs (copy->getParam ("posX") - 0.72f) < 1e-4f
                           && std::abs (copy->getParam ("posY") - 0.25f) < 1e-4f,
                       "dodge: cloneLayer keeps dodge + position params");
            }
            else
            {
                check (false, "dodge: cloneLayer keeps dodge + position params");
            }

            ms::Theme theme;
            ms::VisualizerRenderer renderer;
            renderer.addLayer (std::move (layerForCheck));

            const auto state = ms::PresetStore::toJson (theme, renderer);
            ms::Theme restoredTheme;
            ms::VisualizerRenderer restoredRenderer;
            const auto ok = ms::PresetStore::fromJson (state, restoredTheme, restoredRenderer);

            if (ok && restoredRenderer.getLayers().size() == 1)
            {
                auto& restored = *restoredRenderer.getLayers()[0];
                check (restored.getTypeId() == typeId && restored.getParam ("lives") == 5.0f
                           && restored.getParam ("bombs") == 4.0f
                           && std::abs (restored.getParam ("moveSpeed") - 0.90f) < 1e-4f
                           && restored.getParam ("dodge") > 0.5f
                           && std::abs (restored.getParam ("posX") - 0.72f) < 1e-4f
                           && std::abs (restored.getParam ("posY") - 0.25f) < 1e-4f,
                       "dodge: PresetStore roundtrip keeps dodge + position params");
            }
            else
            {
                check (false, "dodge: PresetStore roundtrip keeps dodge + position params");
            }
        }

        // 图层位置覆盖：posX / posY 参数把发射源核心移到指定位置（规则本身仍保持原位置）
        {
            if (auto positioned = registry.create (typeId))
            {
                positioned->setParam ("posX", 0.80f);
                positioned->setParam ("posY", 0.20f);

                juce::Image image (juce::Image::ARGB, 960, 540, true);

                {
                    juce::Graphics g (image);
                    g.fillAll (juce::Colours::black);
                    ms::VisualContext context;
                    context.width = 960;
                    context.height = 540;
                    context.deltaSeconds = 1.0f / 60.0f;
                    context.offline = true;
                    positioned->render (g, context);
                }

                const auto brightnessAt = [&image] (int cx, int cy)
                {
                    int best = 0;

                    for (int dy = -4; dy <= 4; ++dy)
                        for (int dx = -4; dx <= 4; ++dx)
                        {
                            const auto c = image.getPixelAt (juce::jlimit (0, image.getWidth() - 1, cx + dx),
                                                             juce::jlimit (0, image.getHeight() - 1, cy + dy));
                            best = juce::jmax (best, juce::jmax ((int) c.getRed(),
                                                                 juce::jmax ((int) c.getGreen(), (int) c.getBlue())));
                        }

                    return best;
                };

                const int newX = (int) std::round (0.80f * 960.0f);
                const int newY = (int) std::round (0.20f * 540.0f);
                const int oldX = (int) std::round (0.05f * 960.0f);
                const int oldY = (int) std::round (0.50f * 540.0f);
                const int brightnessNew = brightnessAt (newX, newY);
                const int brightnessOld = brightnessAt (oldX, oldY);

                check (brightnessNew > 150 && brightnessNew > brightnessOld + 80,
                       "danmaku layer position override moves emitter core");
                log << "INFO position override: core brightness new=" << brightnessNew
                    << " old=" << brightnessOld << "\n";
            }
        }

        // 互动渲染 vs 离线克隆渲染（导出）——亮色背景便于像素对比
        {
            ms::Theme brightTheme;
            brightTheme.backgroundMode = ms::Theme::BackgroundMode::gradient;
            brightTheme.backgroundTop = juce::Colour (0xffb8cbe6);
            brightTheme.backgroundBottom = juce::Colour (0xff7896c0);
            brightTheme.bloomAmount = 0.0f;
            brightTheme.vignetteStrength = 0.0f;
            brightTheme.pulseStrength = 0.0f;
            brightTheme.grainAmount = 0.0f;

            const int width = 640;
            const int height = 360;

            ms::VisualizerRenderer renderer;

            if (auto layer = registry.create (typeId))
            {
                layer->setParam ("dodge", 1.0f);
                renderer.addLayer (std::move (layer));
            }

            const auto renderFrames = [&] (ms::VisualizerRenderer& target, int frames, juce::Image& out)
            {
                out = juce::Image (juce::Image::ARGB, width, height, true);
                ms::AnalysisFrame frame;

                for (int i = 0; i < frames; ++i)
                {
                    juce::Graphics g (out);
                    target.render (g, width, height, frame, (double) i / 60.0, 1.0f / 60.0f, 0.0f,
                                   brightTheme, nullptr);
                }
            };

            juce::Image liveImage;
            renderFrames (renderer, 12, liveImage);

            auto clone = renderer.createClone();
            check (clone != nullptr && clone->isOfflineMode() && ! renderer.isOfflineMode(),
                   "dodge: export clone runs in offline mode");

            const auto liveHudPixel = liveImage.getPixelAt (width / 2, 10).getBrightness();
            const auto liveBgPixel = liveImage.getPixelAt (8, 10).getBrightness();
            check (liveHudPixel < liveBgPixel - 0.15f, "dodge: interactive render draws the HUD pill");

            if (clone != nullptr)
            {
                juce::Image offlineImage;
                renderFrames (*clone, 12, offlineImage);

                const auto offlineHudPixel = offlineImage.getPixelAt (width / 2, 10).getBrightness();
                const auto offlineBgPixel = offlineImage.getPixelAt (8, 10).getBrightness();
                check (std::abs (offlineHudPixel - offlineBgPixel) < 0.02f, "dodge: offline clone render has no HUD");

                // 离线自机待机在底部中央：中心列的几个像素明显偏离背景（头发 / 服装）
                // 自机立绘已缩小为 0.0775h，高度范围约 y ∈ [0.819h, 0.896h]
                float maxSpriteDiff = 0.0f;
                const int probeYs[] = { (int) (height * 0.83f), (int) (height * 0.86f), (int) (height * 0.88f) };

                for (const int py : probeYs)
                    maxSpriteDiff = juce::jmax (maxSpriteDiff,
                                               std::abs (offlineImage.getPixelAt (width / 2, py).getBrightness()
                                                         - offlineBgPixel));
                check (maxSpriteDiff > 0.2f, "dodge: offline clone still draws the idle player sprite");

                if (! clone->getLayers().empty())
                {
                    if (const auto* cloneDodge = dynamic_cast<const ms::DanmakuLayer*> (clone->getLayers()[0].get()))
                    {
                        const auto p = cloneDodge->getGame().getPlayerPosition();
                        check (std::abs (p.x - aspect * 0.5f) < 1e-4f && std::abs (p.y - 0.86f) <= 0.0075f
                                   && cloneDodge->getGame().getLives() == 3 && ! cloneDodge->getGame().isGameOver(),
                               "dodge: cloned layer idles in cinematic mode");
                    }
                }
            }

            writePng (liveImage, "dodge_offline_live.png");
        }

        // 「弹幕游戏」默认关闭：仅保留弹幕，不绘制人物 / HUD / 提示
        {
            ms::Theme brightTheme;
            brightTheme.backgroundMode = ms::Theme::BackgroundMode::gradient;
            brightTheme.backgroundTop = juce::Colour (0xffb8cbe6);
            brightTheme.backgroundBottom = juce::Colour (0xff7896c0);
            brightTheme.bloomAmount = 0.0f;
            brightTheme.vignetteStrength = 0.0f;
            brightTheme.pulseStrength = 0.0f;
            brightTheme.grainAmount = 0.0f;

            const int width = 640;
            const int height = 360;

            ms::VisualizerRenderer offRenderer;

            if (auto layer = registry.create (typeId))
                offRenderer.addLayer (std::move (layer));

            juce::Image offImage (juce::Image::ARGB, width, height, true);
            ms::AnalysisFrame frame;

            for (int i = 0; i < 12; ++i)
            {
                juce::Graphics g (offImage);
                offRenderer.render (g, width, height, frame, (double) i / 60.0, 1.0f / 60.0f, 0.0f,
                                    brightTheme, nullptr);
            }

            const auto offBgTop = offImage.getPixelAt (8, 10).getBrightness();
            const auto offHudPixel = offImage.getPixelAt (width / 2, 10).getBrightness();
            check (std::abs (offHudPixel - offBgTop) < 0.02f, "dodge: default-off game hides the HUD");

            const auto offBgBottom = offImage.getPixelAt (8, (int) (height * 0.86f)).getBrightness();
            const auto offPlayerPixel = offImage.getPixelAt (width / 2, (int) (height * 0.86f)).getBrightness();
            check (std::abs (offPlayerPixel - offBgBottom) < 0.02f, "dodge: default-off game hides the player sprite");

            const auto offHintBg = offImage.getPixelAt (8, height - 20).getBrightness();
            const auto offHintPixel = offImage.getPixelAt (width / 2, height - 20).getBrightness();
            check (std::abs (offHintPixel - offHintBg) < 0.02f, "dodge: default-off game hides control hints");

            writePng (offImage, "dodge_off_live.png");
        }

        // 图层面板：选中弹幕层后显示「弹幕游戏」参数组
        {
            ms::AppLookAndFeel lookAndFeel;
            juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

            ms::VisualizerRenderer panelRenderer;

            if (auto layer = registry.create (typeId))
                panelRenderer.addLayer (std::move (layer));

            ms::Theme panelTheme;
            ms::LayerPanel panel (panelRenderer, panelTheme, [] {});
            panel.setSize (306, 640);
            panel.refresh();
            auto panelImage = panel.createComponentSnapshot (panel.getLocalBounds(), true, 1.0f);
            writePng (panelImage, "dodge_layer_panel.png");

            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }

        ms::DanmakuStore::setStorageDirectoryOverride (juce::File());
    }

    log << (failures == 0 ? "OK" : "FAILURES=" + juce::String (failures)) << "\n";
    outputDir.getChildFile ("selftest_dodge.log").replaceWithText (log);
}

void runPlaylistSelfTest (const juce::File& outputDir)
{
    outputDir.createDirectory();

    juce::String log;
    int failures = 0;

    const auto check = [&log, &failures] (bool condition, const juce::String& label)
    {
        log << (condition ? "PASS " : "FAIL ") << label << "\n";

        if (! condition)
            ++failures;
    };

    const auto writePng = [&outputDir] (const juce::Image& image, const juce::String& fileName)
    {
        auto file = outputDir.getChildFile (fileName);
        file.deleteFile();

        if (auto stream = file.createOutputStream())
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }
    };

    const auto makeFile = [] (const juce::File& file)
    {
        file.getParentDirectory().createDirectory();
        file.replaceWithText ("demo");
    };

    // 1) 文件夹递归扫描：支持大小写扩展名、忽略非音频与隐藏层级
    const auto library = outputDir.getChildFile ("playlist_library");
    const auto album1 = library.getChildFile ("album1");
    const auto disc1 = library.getChildFile ("album2").getChildFile ("disc1");
    const auto track1 = album1.getChildFile ("01.wav");
    const auto track2 = album1.getChildFile ("02.MP3");
    const auto track3 = disc1.getChildFile ("03.flac");
    const auto cover = library.getChildFile ("cover.jpg");
    const auto readme = library.getChildFile ("readme.txt");

    makeFile (track1);
    makeFile (track2);
    makeFile (track3);
    makeFile (cover);
    makeFile (readme);

    const auto scanned = ms::PlaylistStore::scanFolderForAudioFiles (library);
    check (scanned.size() == 3, "递归扫描到 3 个音频文件（忽略图片 / 文本）");
    check (ms::PlaylistStore::scanFolderForAudioFiles (readme).isEmpty(), "非文件夹路径返回空结果");

    if (scanned.size() == 3)
    {
        check (scanned[0] == track1, "扫描结果按路径排序 #1");
        check (scanned[1] == track2, "扫描结果按路径排序 #2（扩展名大写 MP3）");
        check (scanned[2] == track3, "扫描结果按路径排序 #3（子文件夹递归）");
    }

    const auto wildcard = ms::PlaylistStore::getFileChooserWildcard();
    check (wildcard.contains ("*.wav") && wildcard.contains ("*.mp3") && wildcard.contains ("*.aac"),
           "文件选择通配符包含常见音频格式");
    check (ms::PlaylistStore::isSupportedAudioFile (track2), "扩展名匹配忽略大小写");
    check (! ms::PlaylistStore::isSupportedAudioFile (cover), "图片不算音频文件");

    // 2) 添加文件夹：自动扫描入列表并选中第一首新曲目，同时写入持久化状态
    const auto stateDir = outputDir.getChildFile ("playlist_state");
    const auto stateFile = stateDir.getChildFile ("playlist.json");
    stateFile.deleteFile();
    ms::PlaylistStore::setStateFileOverride (stateFile);

    ms::AppLookAndFeel lookAndFeel;
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

    {
        ms::PlaylistPanel panel;
        panel.setSize (306, 236);

        juce::File chosenFile;
        int chosenCalls = 0;
        panel.onFileChosen = [&chosenFile, &chosenCalls] (const juce::File& file)
        {
            chosenFile = file;
            ++chosenCalls;
        };

        const auto added = panel.addFiles (juce::StringArray (library.getFullPathName()), true);
        check (added == 3, "添加文件夹返回新增 3 首");
        check (panel.getNumFiles() == 3, "播放列表数量为 3");
        check (chosenCalls == 1 && chosenFile == track1, "添加文件夹后自动选中第一首新曲目");
        check (panel.getCurrentFile() == track1, "当前曲目为第一首新曲目");

        ms::PlaylistStore::State saved;
        check (ms::PlaylistStore::load (saved), "读取持久化状态成功");
        check (saved.files.size() == 3, "状态文件记录 3 首曲目");
        check (saved.currentFile == track1.getFullPathName(), "状态文件记录当前曲目");
        check (saved.lastAddedPath == library.getFullPathName(), "状态文件记住上次添加的文件夹路径");

        // 播放模式同样持久化
        panel.setPlaybackMode (ms::PlaylistStore::PlaybackMode::shuffle);
        ms::PlaylistStore::State savedModes;
        check (ms::PlaylistStore::load (savedModes), "读取播放模式持久化状态成功");
        check (savedModes.playbackMode == ms::PlaylistStore::PlaybackMode::shuffle, "状态文件记录播放模式");
        panel.setPlaybackMode (ms::PlaylistStore::PlaybackMode::sequential);

        // 重复添加同一文件夹不会产生重复项
        const auto readded = panel.addFiles (juce::StringArray (library.getFullPathName()), true);
        check (readded == 0, "重复添加文件夹返回 0");
        check (panel.getNumFiles() == 3, "重复添加不会产生重复曲目");
        check (chosenCalls == 1, "重复添加不触发切换曲目");

        // 添加单个文件：继续追加，并更新上次添加路径
        const auto single = outputDir.getChildFile ("playlist_single").getChildFile ("04.ogg");
        makeFile (single);
        const auto addedSingle = panel.addFiles (juce::StringArray (single.getFullPathName()), true);
        check (addedSingle == 1, "添加单个音频文件返回 1");
        check (panel.getNumFiles() == 4, "播放列表数量更新为 4");
        check (chosenCalls == 2 && chosenFile == single, "添加单个文件后选中该曲目");

        ms::PlaylistStore::State savedAfterSingle;
        check (ms::PlaylistStore::load (savedAfterSingle), "再次读取持久化状态成功");
        check (savedAfterSingle.files.size() == 4, "状态文件记录 4 首曲目");
        check (savedAfterSingle.currentFile == single.getFullPathName(), "状态文件更新当前曲目");
        check (savedAfterSingle.lastAddedPath == single.getFullPathName(), "状态文件更新上次添加的文件路径");

        // 不支持的文件不加入列表，也不覆盖上次添加路径
        const auto droppedInvalid = panel.addFiles (juce::StringArray (readme.getFullPathName()), true);
        check (droppedInvalid == 0 && panel.getNumFiles() == 4, "非音频文件不会被添加");

        ms::PlaylistStore::State savedAfterInvalid;
        check (ms::PlaylistStore::load (savedAfterInvalid), "读取无效添加后的持久化状态");
        check (savedAfterInvalid.lastAddedPath == single.getFullPathName(), "无效添加不覆盖记住的路径");

        // 3) 模拟下次启动：新建面板恢复列表与上次曲目（不自动触发播放回调）
        ms::PlaylistPanel restored;
        restored.setSize (306, 236);
        int restoredChosenCalls = 0;
        restored.onFileChosen = [&restoredChosenCalls] (const juce::File&) { ++restoredChosenCalls; };

        const auto restoredCurrent = restored.restoreLastState();
        check (restoredCurrent == single, "恢复上次选中的曲目");
        check (restored.getNumFiles() == 4, "恢复播放列表 4 首曲目");
        check (restoredChosenCalls == 0, "恢复状态不触发 onFileChosen（不自动播放）");
        check (restored.getCurrentFile() == single, "恢复后的当前曲目一致");
        check (restored.getPlaybackMode() == ms::PlaylistStore::PlaybackMode::sequential, "恢复播放模式");

        writePng (restored.createComponentSnapshot (restored.getLocalBounds(), true, 1.0f),
                  "playlist_panel_restored.png");

        // 4) 磁盘上缺失的文件在恢复时被跳过
        track2.deleteFile();

        ms::PlaylistPanel restoredWithMissing;
        restoredWithMissing.setSize (306, 236);
        const auto restoredCurrent2 = restoredWithMissing.restoreLastState();
        check (restoredWithMissing.getNumFiles() == 3, "恢复时跳过磁盘上已不存在的文件");
        check (restoredCurrent2 == single, "缺失其他文件不影响上次曲目的恢复");

        writePng (restoredWithMissing.createComponentSnapshot (restoredWithMissing.getLocalBounds(), true, 1.0f),
                  "playlist_panel_missing.png");
    }

    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    ms::PlaylistStore::setStateFileOverride (juce::File());

    log << (failures == 0 ? "ALL PASS" : ("FAILURES: " + juce::String (failures))) << "\n";
    outputDir.getChildFile ("selftest_playlist.log").replaceWithText (log);
}

void runIconsSelfTest (const juce::File& outputFile)
{
    const std::array<ms::IconGlyph, 30> glyphs
    {
        ms::IconGlyph::play, ms::IconGlyph::pause, ms::IconGlyph::stop, ms::IconGlyph::plus,
        ms::IconGlyph::trash, ms::IconGlyph::chevronUp, ms::IconGlyph::chevronDown,
        ms::IconGlyph::eye, ms::IconGlyph::eyeOff, ms::IconGlyph::video, ms::IconGlyph::palette,
        ms::IconGlyph::save, ms::IconGlyph::load, ms::IconGlyph::expand, ms::IconGlyph::collapse,
        ms::IconGlyph::bgNone, ms::IconGlyph::bgColour, ms::IconGlyph::bgImage, ms::IconGlyph::bgVideo,
        ms::IconGlyph::musicNote, ms::IconGlyph::sparkle, ms::IconGlyph::speaker,
        ms::IconGlyph::danmaku, ms::IconGlyph::restart, ms::IconGlyph::folder,
        ms::IconGlyph::repeat, ms::IconGlyph::repeatOne, ms::IconGlyph::shuffle, ms::IconGlyph::sequential,
        ms::IconGlyph::next
    };

    const int cell = 140;
    const int columns = 5;
    const int rows = ((int) glyphs.size() + columns - 1) / columns;

    juce::Image image (juce::Image::ARGB, columns * cell, rows * cell, true);

    {
        juce::Graphics g (image);
        g.fillAll (juce::Colour (0xff10151f));

        for (int i = 0; i < (int) glyphs.size(); ++i)
        {
            const auto col = i % columns;
            const auto row = i / columns;
            const auto area = juce::Rectangle<int> (col * cell, row * cell, cell, cell).reduced (20);

            g.setColour (juce::Colour (0xffdfe7f5));
            g.fillPath (ms::createIconPath (glyphs[(size_t) i], area.toFloat()));

            g.setColour (juce::Colour (0xff7186a8));
            g.setFont (juce::Font (juce::FontOptions (12.0f)));
            g.drawText (juce::String (i), area, juce::Justification::centredBottom, false);
        }
    }

    outputFile.deleteFile();

    if (auto stream = outputFile.createOutputStream())
    {
        juce::PNGImageFormat format;
        format.writeImageToStream (image, *stream);
    }
}

void runLayersSelfTest (const juce::File& outputDir)
{
    outputDir.createDirectory();

    ms::Theme theme;
    ms::AnalysisFrame frame;
    frame.spectrum.resize (96);
    frame.waveform.resize (1024);
    frame.level = 0.62f;
    frame.bass = 0.7f;
    frame.mid = 0.45f;
    frame.treble = 0.35f;

    const auto typeIds = ms::LayerRegistry::getInstance().getTypeIds();

    for (const auto& typeId : typeIds)
    {
        ms::VisualizerRenderer renderer;

        if (auto layer = ms::LayerRegistry::getInstance().create (typeId))
            renderer.addLayer (std::move (layer));

        juce::Image image (juce::Image::ARGB, 960, 540, true);

        for (int i = 0; i < 120; ++i)
        {
            const auto t = (double) i / 60.0;

            for (int k = 0; k < 96; ++k)
            {
                const auto low = std::exp (-(float) k * 0.05f) * (0.55f + 0.35f * std::sin ((float) t * 2.1f));
                const auto texture = 0.30f + 0.55f * std::abs (std::sin ((float) k * 0.31f + (float) t * 1.3f));
                frame.spectrum[(size_t) k] = juce::jlimit (0.0f, 1.0f, low + texture * 0.55f);
            }

            for (int k = 0; k < (int) frame.waveform.size(); ++k)
                frame.waveform[(size_t) k] = 0.55f * std::sin ((float) k * 0.043f + (float) t * 3.1f)
                                            + 0.30f * std::sin ((float) k * 0.117f - (float) t * 1.7f)
                                            + 0.12f * std::sin ((float) k * 0.021f);

            juce::Graphics g (image);
            renderer.render (g, 960, 540, frame, t, 1.0f / 60.0f,
                             (float) i / 120.0f, theme, nullptr);
        }

        auto layerFile = outputDir.getChildFile (typeId + ".png");
        layerFile.deleteFile();

        if (auto stream = layerFile.createOutputStream())
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }
    }
}

void runKaleidoscopeSelfTest (const juce::File& outputDir)
{
    outputDir.createDirectory();

    juce::String log;
    int failures = 0;

    const auto check = [&log, &failures] (bool condition, const juce::String& label)
    {
        log << (condition ? "PASS " : "FAIL ") << label << "\n";

        if (! condition)
            ++failures;
    };

    ms::AnalysisFrame frame;
    frame.spectrum.resize (96);
    frame.waveform.resize (1024);
    frame.level = 0.7f;
    frame.bass = 1.0f;
    frame.mid = 0.5f;
    frame.treble = 0.4f;

    for (int k = 0; k < 96; ++k)
        frame.spectrum[(size_t) k] = 0.25f + 0.75f * std::abs (std::sin ((float) k * 0.37f + 0.6f));

    ms::Theme theme;
    const auto renderFrames = [&] (ms::VisualizerRenderer& renderer, int width, int height, int frames)
    {
        juce::Image image (juce::Image::ARGB, width, height, true);

        for (int i = 0; i < frames; ++i)
        {
            frame.bass = i == 0 ? 1.0f : 0.65f;
            frame.spectrum[(size_t) (i % 96)] = 1.0f;
            juce::Graphics g (image);
            renderer.render (g, width, height, frame, (double) i / 60.0, 1.0f / 60.0f, 0.0f, theme, nullptr);
        }

        return image;
    };

    const auto writePng = [&outputDir] (const juce::Image& image, const juce::String& fileName)
    {
        auto file = outputDir.getChildFile (fileName);
        file.deleteFile();

        if (auto stream = file.createOutputStream())
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }
    };

    const auto makeLayer = [&] (bool multi, int count)
    {
        auto layer = ms::LayerRegistry::getInstance().create ("kaleidoscope");

        if (layer != nullptr)
        {
            layer->setParam ("multi", multi ? 1.0f : 0.0f);
            layer->setParam ("count", (float) count);
        }

        return layer;
    };

    // 1) 参数存在且默认关闭多实例；新样式与可选特效默认值正确
    if (auto defaults = makeLayer (false, 4))
    {
        bool hasMulti = false;
        bool hasCount = false;
        bool hasStyle = false;
        bool hasRipple = false;
        bool hasSpark = false;
        bool hasRings = false;

        for (const auto& p : defaults->getParameters())
        {
            if (p.id == "multi") { hasMulti = true; check (p.isBoolean && p.defaultValue < 0.5f, "multi 为布尔参数且默认关闭"); }
            if (p.id == "count") { hasCount = true; check (p.minValue >= 2.0f && p.defaultValue >= 2.0f, "count 默认至少 2 个实例"); }
            if (p.id == "style")
            {
                hasStyle = true;
                check (p.kind == ms::ParameterKind::choice && p.choices.size() >= 5 && p.defaultValue < 0.5f,
                       "style 为枚举参数、至少 5 种花纹且默认经典花瓣");
            }
            if (p.id == "ripple") { hasRipple = true; check (p.isBoolean && p.defaultValue < 0.5f, "ripple 为布尔参数且默认关闭"); }
            if (p.id == "spark") { hasSpark = true; check (p.isBoolean && p.defaultValue < 0.5f, "spark 为布尔参数且默认关闭"); }
            if (p.id == "rings") { hasRings = true; check (p.isBoolean && p.defaultValue < 0.5f, "rings 为布尔参数且默认关闭"); }
        }

        check (hasMulti && hasCount, "存在 multi / count 参数");
        check (hasStyle && hasRipple && hasSpark && hasRings, "存在 style / ripple / spark / rings 参数");
    }

    // 2) 在不同画布尺寸、实例数量与极端参数下：数量正确、互不重叠、完整位于画布内
    const std::array<std::pair<int, int>, 6> canvases {{
        { 1920, 1080 }, { 1080, 1920 }, { 1080, 1080 }, { 960, 540 }, { 640, 480 }, { 320, 180 }
    }};

    for (const auto& [width, height] : canvases)
    {
        bool allCountsOk = true;
        bool allInside = true;
        bool allSeparated = true;

        for (int count = 2; count <= 10; ++count)
        {
            auto layer = makeLayer (true, count);

            if (layer == nullptr)
            {
                allCountsOk = false;
                break;
            }

            // 最大半径、最长花瓣、最粗线宽、最大低音脉冲：最容易重叠的极端组合
            layer->setParam ("radius", 0.55f);
            layer->setParam ("length", 0.4f);
            layer->setParam ("thickness", 4.0f);
            layer->setParam ("bass", 0.3f);

            auto* kaleidoscope = static_cast<ms::KaleidoscopeLayer*> (layer.get());
            ms::VisualizerRenderer renderer;
            renderer.addLayer (std::move (layer));
            renderFrames (renderer, width, height, 1);

            const auto& instances = kaleidoscope->getMultiInstances();

            if ((int) instances.size() != count)
                allCountsOk = false;

            for (size_t i = 0; i < instances.size(); ++i)
            {
                const auto& a = instances[i];

                if (a.centre.x - a.radius < -0.01f || a.centre.x + a.radius > (float) width + 0.01f
                    || a.centre.y - a.radius < -0.01f || a.centre.y + a.radius > (float) height + 0.01f)
                    allInside = false;

                for (size_t j = i + 1; j < instances.size(); ++j)
                {
                    const auto& b = instances[j];

                    if (a.centre.getDistanceFrom (b.centre) + 0.01f < a.radius + b.radius)
                        allSeparated = false;
                }
            }
        }

        const auto tag = juce::String (width) + "x" + juce::String (height);
        check (allCountsOk, tag + "：2~10 个实例数量正确");
        check (allInside, tag + "：实例完整位于画布内");
        check (allSeparated, tag + "：实例外接圆互不重叠");
    }

    // 3) 持续渲染布局稳定；关闭再开启会重新随机；克隆体保留相同布局
    {
        auto layer = makeLayer (true, 4);

        if (layer != nullptr)
        {
            auto* kaleidoscope = static_cast<ms::KaleidoscopeLayer*> (layer.get());
            ms::VisualizerRenderer renderer;
            renderer.addLayer (std::move (layer));
            renderFrames (renderer, 960, 540, 1);
            const auto first = kaleidoscope->getMultiInstances();

            renderFrames (renderer, 960, 540, 20);
            const auto afterFrames = kaleidoscope->getMultiInstances();
            bool stable = first.size() == afterFrames.size();

            for (size_t i = 0; stable && i < first.size(); ++i)
                stable = first[i].centre.getDistanceFrom (afterFrames[i].centre) < 0.001f
                         && std::abs (first[i].phase - afterFrames[i].phase) < 0.0001f;

            check (stable, "持续渲染时随机布局保持稳定");

            auto clone = renderer.getLayers()[0]->cloneLayer();

            if (auto* cloneKaleidoscope = dynamic_cast<ms::KaleidoscopeLayer*> (clone.get()))
            {
                ms::VisualizerRenderer cloneRenderer;
                cloneRenderer.addLayer (std::move (clone));
                renderFrames (cloneRenderer, 960, 540, 1);
                const auto& cloned = cloneKaleidoscope->getMultiInstances();
                bool same = cloned.size() == afterFrames.size();

                for (size_t i = 0; same && i < cloned.size(); ++i)
                    same = cloned[i].centre.getDistanceFrom (afterFrames[i].centre) < 0.001f
                           && std::abs (cloned[i].phase - afterFrames[i].phase) < 0.0001f
                           && std::abs (cloned[i].radius - afterFrames[i].radius) < 0.001f;

                check (same, "cloneLayer 保留多实例布局");
            }
            else
            {
                check (false, "cloneLayer 保留多实例布局");
            }

            renderer.getLayers()[0]->setParam ("multi", 0.0f);
            renderFrames (renderer, 960, 540, 1);
            renderer.getLayers()[0]->setParam ("multi", 1.0f);
            renderFrames (renderer, 960, 540, 1);
            const auto reopened = kaleidoscope->getMultiInstances();
            bool changed = reopened.size() == afterFrames.size();

            if (changed)
            {
                changed = false;

                for (size_t i = 0; i < reopened.size(); ++i)
                    if (reopened[i].centre.getDistanceFrom (afterFrames[i].centre) > 1.0f)
                        changed = true;
            }

            check (changed, "关闭后重新开启会生成新的随机位置");
        }
    }

    // 4) 预览截图：单实例 / 多实例（含渐变）
    {
        auto singleLayer = makeLayer (false, 4);
        ms::VisualizerRenderer singleRenderer;
        singleRenderer.addLayer (std::move (singleLayer));
        writePng (renderFrames (singleRenderer, 1280, 720, 12), "kaleidoscope_single.png");
    }

    // 4b) 新花纹样式效果快照（单实例 + 渐变）
    for (int styleIndex = 1; styleIndex <= 4; ++styleIndex)
    {
        if (auto layer = makeLayer (false, 4))
        {
            layer->setParam ("style", (float) styleIndex);
            layer->setFollowThemeColour (false);
            layer->setColour (juce::Colour (0xffce93d8));
            layer->setColour2 (juce::Colour (0xff4fc3f7));
            layer->setGradientEnabled (true);
            ms::VisualizerRenderer renderer;
            renderer.addLayer (std::move (layer));
            writePng (renderFrames (renderer, 1280, 720, 12),
                      "kaleidoscope_style_" + juce::String (styleIndex) + ".png");
        }
    }

    // 4c) 可选动态特效快照：镜像万花筒 + 脉动纹路 + 星尘粒子 + 同心涟漪
    {
        if (auto layer = makeLayer (false, 4))
        {
            layer->setParam ("style", 1.0f);
            layer->setParam ("ripple", 1.0f);
            layer->setParam ("spark", 1.0f);
            layer->setParam ("rings", 1.0f);
            layer->setFollowThemeColour (false);
            layer->setColour (juce::Colour (0xff80deea));
            layer->setColour2 (juce::Colour (0xffff80ab));
            layer->setGradientEnabled (true);
            ms::VisualizerRenderer renderer;
            renderer.addLayer (std::move (layer));
            writePng (renderFrames (renderer, 1280, 720, 30), "kaleidoscope_optional_fx.png");
        }
    }

    // 4d) 新样式多实例快照
    for (int styleIndex : { 2, 3, 4 })
    {
        if (auto layer = makeLayer (true, 4))
        {
            layer->setParam ("style", (float) styleIndex);
            layer->setFollowThemeColour (false);
            layer->setColour (juce::Colour (0xffce93d8));
            layer->setColour2 (juce::Colour (0xff4fc3f7));
            layer->setGradientEnabled (true);
            ms::VisualizerRenderer renderer;
            renderer.addLayer (std::move (layer));
            writePng (renderFrames (renderer, 1280, 720, 12),
                      "kaleidoscope_style_" + juce::String (styleIndex) + "_multi.png");
        }
    }

    // 4e) 性能采样：10 实例 1080p 打开全部可选特效时各风格平均单帧耗时
    for (int styleIndex = 0; styleIndex <= 4; ++styleIndex)
    {
        auto layer = makeLayer (true, 10);

        if (layer != nullptr)
        {
            layer->setParam ("style", (float) styleIndex);
            layer->setParam ("ripple", 1.0f);
            layer->setParam ("spark", 1.0f);
            layer->setParam ("rings", 1.0f);
            ms::VisualizerRenderer renderer;
            renderer.addLayer (std::move (layer));
            juce::Image image (juce::Image::ARGB, 1920, 1080, true);
            const auto start = juce::Time::getMillisecondCounterHiRes();

            for (int i = 0; i < 20; ++i)
            {
                frame.bass = 0.8f;
                juce::Graphics g (image);
                renderer.render (g, 1920, 1080, frame, (double) i / 60.0, 1.0f / 60.0f, 0.0f, theme, nullptr);
            }

            const auto elapsed = juce::Time::getMillisecondCounterHiRes() - start;
            log << "INFO style " << styleIndex << " (10 instances, 1080p, all fx): "
                << juce::String (elapsed / 20.0, 2) << " ms/frame\n";
        }
    }

    for (int count : { 4, 7, 10 })
    {
        auto layer = makeLayer (true, count);

        if (layer != nullptr)
        {
            layer->setFollowThemeColour (false);
            layer->setColour (juce::Colour (0xffce93d8));
            layer->setColour2 (juce::Colour (0xff4fc3f7));
            layer->setGradientEnabled (true);
            ms::VisualizerRenderer renderer;
            renderer.addLayer (std::move (layer));
            writePng (renderFrames (renderer, 1280, 720, 12),
                      "kaleidoscope_multi_" + juce::String (count) + ".png");
        }
    }

    // 5) 层设置面板快照：确认多实例参数行显示正常
    {
        ms::AppLookAndFeel lookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        ms::VisualizerRenderer renderer;
        renderer.addLayer (makeLayer (true, 4));
        ms::Theme panelTheme;
        ms::LayerPanel panel (renderer, panelTheme, nullptr);
        panel.setSize (306, 1340);
        panel.refresh();
        panel.selectLayer (0);
        writePng (panel.createComponentSnapshot (panel.getLocalBounds(), true, 1.0f),
                  "kaleidoscope_layer_panel.png");
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    log << (failures == 0 ? "ALL PASS" : ("FAILURES: " + juce::String (failures))) << "\n";
    outputDir.getChildFile ("selftest_kaleidoscope.log").replaceWithText (log);
}

void runPerfSelfTest (const juce::File& logFile)
{
    ms::Theme theme;
    ms::AnalysisFrame frame;
    frame.spectrum.resize (96);
    frame.waveform.resize (512);

    for (int i = 0; i < 96; ++i)
        frame.spectrum[(size_t) i] = 0.2f + 0.75f * std::abs (std::sin ((float) i * 0.37f));

    for (int i = 0; i < 512; ++i)
        frame.waveform[(size_t) i] = std::sin ((float) i * 0.11f) * 0.5f;

    frame.level = 0.6f;
    frame.bass = 0.7f;
    frame.mid = 0.45f;
    frame.treble = 0.35f;

    const auto measureRender = [&] (int width, int height, int frames, int profile)
    {
        ms::VisualizerRenderer renderer;

        auto addLayer = [&renderer] (const juce::String& typeId, float opacity, ms::BlendMode blend)
        {
            if (auto layer = ms::LayerRegistry::getInstance().create (typeId))
            {
                layer->setOpacity (opacity);
                layer->setBlendMode (blend);
                renderer.addLayer (std::move (layer));
            }
        };

        if (profile >= 1)
        {
            addLayer ("radial_spectrum", 0.85f, ms::BlendMode::normal);
            addLayer ("spectrum_bars", 1.0f, ms::BlendMode::normal);
            addLayer ("particles", 0.75f, profile == 2 ? ms::BlendMode::normal : ms::BlendMode::additive);
        }

        juce::Image image (juce::Image::ARGB, width, height, true);

        for (int i = 0; i < 3; ++i)
        {
            juce::Graphics g (image);
            renderer.render (g, width, height, frame, 0.0, 1.0f / 60.0f, 0.0f, theme, nullptr);
        }

        const auto start = juce::Time::getMillisecondCounterHiRes();

        for (int i = 0; i < frames; ++i)
        {
            juce::Graphics g (image);
            renderer.render (g, width, height, frame, (double) i / 60.0,
                             1.0f / 60.0f, (float) i / (float) frames, theme, nullptr);
        }

        return (juce::Time::getMillisecondCounterHiRes() - start) / (double) frames;
    };

    // ---- 细项剖析：逐图层、逐后处理 ----
    const auto timeScene = [&] (int width, int height, int frames, const ms::Theme& sceneTheme,
                                const std::function<void (ms::VisualizerRenderer&)>& setup)
    {
        ms::VisualizerRenderer renderer;
        setup (renderer);
        juce::Image image (juce::Image::ARGB, width, height, true);

        for (int i = 0; i < 3; ++i)
        {
            juce::Graphics g (image);
            renderer.render (g, width, height, frame, 0.0, 1.0f / 60.0f, 0.0f, sceneTheme, nullptr);
        }

        const auto start = juce::Time::getMillisecondCounterHiRes();

        for (int i = 0; i < frames; ++i)
        {
            juce::Graphics g (image);
            renderer.render (g, width, height, frame, (double) i / 60.0,
                             1.0f / 60.0f, (float) i / (float) frames, sceneTheme, nullptr);
        }

        return (juce::Time::getMillisecondCounterHiRes() - start) / (double) frames;
    };

    const auto makeLayerSetup = [] (const juce::StringArray& ids)
    {
        return [ids] (ms::VisualizerRenderer& renderer)
        {
            for (const auto& id : ids)
            {
                if (id == "danmaku")
                {
                    renderer.addLayer (std::make_unique<ms::DanmakuLayer> (ms::DanmakuPattern::makeDefault()));
                }
                else if (auto layer = ms::LayerRegistry::getInstance().create (id))
                {
                    layer->setOpacity (1.0f);
                    renderer.addLayer (std::move (layer));
                }
            }
        };
    };

    ms::Theme noPost;
    noPost.bloomAmount = 0.0f;
    noPost.vignetteStrength = 0.0f;
    noPost.pulseStrength = 0.0f;
    noPost.grainAmount = 0.0f;

    auto onlyBloom = noPost;    onlyBloom.bloomAmount = theme.bloomAmount;
    auto onlyVignette = noPost; onlyVignette.vignetteStrength = theme.vignetteStrength;
    auto onlyPulse = noPost;    onlyPulse.pulseStrength = theme.pulseStrength;
    auto onlyGrain = noPost;    onlyGrain.grainAmount = theme.grainAmount;

    const auto triple = makeLayerSetup ({ "radial_spectrum", "spectrum_bars", "particles" });
    const auto danmakuOnly = makeLayerSetup ({ "danmaku" });

    juce::String breakdown;
    breakdown << "layers3_noPost=" << juce::String (timeScene (1920, 1080, 30, noPost, triple), 2) << "\n"
              << "radial_noPost=" << juce::String (timeScene (1920, 1080, 30, noPost, makeLayerSetup ({ "radial_spectrum" })), 2) << "\n"
              << "bars_noPost=" << juce::String (timeScene (1920, 1080, 30, noPost, makeLayerSetup ({ "spectrum_bars" })), 2) << "\n"
              << "particles_noPost=" << juce::String (timeScene (1920, 1080, 30, noPost, makeLayerSetup ({ "particles" })), 2) << "\n"
              << "bloom3=" << juce::String (timeScene (1920, 1080, 30, onlyBloom, triple), 2) << "\n"
              << "vignette3=" << juce::String (timeScene (1920, 1080, 30, onlyVignette, triple), 2) << "\n"
              << "pulse3=" << juce::String (timeScene (1920, 1080, 30, onlyPulse, triple), 2) << "\n"
              << "grain3=" << juce::String (timeScene (1920, 1080, 30, onlyGrain, triple), 2) << "\n"
              << "danmaku_noPost=" << juce::String (timeScene (1920, 1080, 30, noPost, danmakuOnly), 2) << "\n"
              << "danmaku_full=" << juce::String (timeScene (1920, 1080, 30, theme, danmakuOnly), 2) << "\n"
              << "postOnly_noLayers=" << juce::String (timeScene (1920, 1080, 30, theme, makeLayerSetup ({})), 2) << "\n";

    // ---- 微基准：单个绘制原语在 1080p 下的耗时 ----
    const auto micro = [&] (int frames, const std::function<void (juce::Graphics&)>& draw)
    {
        juce::Image image (juce::Image::ARGB, 1920, 1080, true);
        const auto start = juce::Time::getMillisecondCounterHiRes();

        for (int i = 0; i < frames; ++i)
        {
            juce::Graphics g (image);
            draw (g);
        }

        return (juce::Time::getMillisecondCounterHiRes() - start) / (double) frames;
    };

    juce::Image microSrc (juce::Image::ARGB, 1920, 1080, true);
    { juce::Graphics sg (microSrc); sg.fillAll (juce::Colour (0xff203040)); }
    juce::Image microSmall (juce::Image::ARGB, 960, 540, true);
    { juce::Graphics sg (microSmall); sg.fillAll (juce::Colour (0xff806040)); }
    juce::Image microSprite (juce::Image::ARGB, 320, 416, true);
    { juce::Graphics sg (microSprite); sg.setColour (juce::Colours::pink); sg.fillEllipse (40.0f, 30.0f, 240.0f, 360.0f); }

    const juce::ColourGradient linearFull (juce::Colour (0xff112233), 0.0f, 0.0f, juce::Colour (0xff445566), 0.0f, 1080.0f, false);
    const juce::ColourGradient radialFull (juce::Colour (0x80ff8844), 960.0f, 540.0f, juce::Colour (0x00ff8844), 1920.0f, 540.0f, true);

    juce::Path rects96, rrects96, lines96, rrectsGradient;
    for (int i = 0; i < 96; ++i)
    {
        const float x = 40.0f + (float) i * 19.0f;
        const float hgt = 200.0f + (float) ((i * 37) % 400);
        rects96.addRectangle (x, 800.0f - hgt, 15.0f, hgt);
        rrects96.addRoundedRectangle (x, 800.0f - hgt, 15.0f, hgt, 7.0f);
        rrectsGradient.addRoundedRectangle (x, 800.0f - hgt, 15.0f, hgt, 7.0f);
        const float a = (float) i * juce::MathConstants<float>::twoPi / 96.0f;
        lines96.startNewSubPath (960.0f, 540.0f);
        lines96.lineTo (960.0f + std::cos (a) * 300.0f, 540.0f + std::sin (a) * 300.0f);
    }

    const juce::PathStrokeType thickStroke (11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const juce::PathStrokeType thinStroke (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const juce::ColourGradient barsGradient (juce::Colour (0xccff7744), 40.0f, 0.0f, juce::Colour (0xcc44ffcc), 1840.0f, 0.0f, false);
    const juce::Font microFont (juce::FontOptions ("Microsoft YaHei UI", 12.5f, juce::Font::plain));

    breakdown << "m_blit=" << juce::String (micro (20, [&] (juce::Graphics& g) { g.setColour (juce::Colours::white); g.drawImageAt (microSrc, 0, 0); }), 2) << "\n"
              << "m_blitSmallUp=" << juce::String (micro (20, [&] (juce::Graphics& g) { g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality); g.setColour (juce::Colours::white); g.drawImage (microSmall, juce::Rectangle<float> (0, 0, 1920, 1080)); }), 2) << "\n"
              << "m_blitSmallUpHigh=" << juce::String (micro (10, [&] (juce::Graphics& g) { g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.setColour (juce::Colours::white); g.drawImage (microSmall, juce::Rectangle<float> (0, 0, 1920, 1080)); }), 2) << "\n"
              << "m_blitDownLow=" << juce::String (micro (20, [&] (juce::Graphics& g) { g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); g.setColour (juce::Colours::white); g.drawImage (microSrc, juce::Rectangle<float> (0, 0, 960, 540)); }), 2) << "\n"
              << "m_solidBlendFull=" << juce::String (micro (20, [&] (juce::Graphics& g) { g.setColour (juce::Colours::white.withAlpha (0.12f)); g.fillRect (0.0f, 0.0f, 1920.0f, 1080.0f); }), 2) << "\n"
              << "m_linearFull=" << juce::String (micro (10, [&] (juce::Graphics& g) { g.setGradientFill (linearFull); g.fillRect (0.0f, 0.0f, 1920.0f, 1080.0f); }), 2) << "\n"
              << "m_radialFull=" << juce::String (micro (10, [&] (juce::Graphics& g) { g.setGradientFill (radialFull); g.fillRect (0.0f, 0.0f, 1920.0f, 1080.0f); }), 2) << "\n"
              << "m_fillRects96=" << juce::String (micro (20, [&] (juce::Graphics& g) { g.setColour (juce::Colour (0xccff8844)); g.fillPath (rects96); }), 2) << "\n"
              << "m_fillRRects96=" << juce::String (micro (20, [&] (juce::Graphics& g) { g.setColour (juce::Colour (0xccff8844)); g.fillPath (rrects96); }), 2) << "\n"
              << "m_fillRRects96Grad=" << juce::String (micro (20, [&] (juce::Graphics& g) { g.setGradientFill (barsGradient); g.fillPath (rrectsGradient); }), 2) << "\n"
              << "m_strokeThick=" << juce::String (micro (10, [&] (juce::Graphics& g) { g.setColour (juce::Colour (0x55ff8844)); g.strokePath (lines96, thickStroke); }), 2) << "\n"
              << "m_strokeThin=" << juce::String (micro (20, [&] (juce::Graphics& g) { g.setColour (juce::Colour (0xccff8844)); g.strokePath (lines96, thinStroke); }), 2) << "\n"
              << "m_text=" << juce::String (micro (30, [&] (juce::Graphics& g) { g.setColour (juce::Colours::white); g.setFont (microFont); g.drawFittedText (juce::String ("擦弹 12  ·  被弹 0  ·  01:23"), juce::Rectangle<int> (700, 12, 192, 34), juce::Justification::centredRight, 1, 0.72f); }), 2) << "\n"
              << "m_textDraw=" << juce::String (micro (30, [&] (juce::Graphics& g) { g.setColour (juce::Colours::white); g.setFont (microFont); g.drawText (juce::String ("擦弹 12  ·  被弹 0  ·  01:23"), juce::Rectangle<int> (700, 12, 192, 34), juce::Justification::centredRight, false); }), 2) << "\n"
              << "m_layer=" << juce::String (micro (10, [&] (juce::Graphics& g) { g.beginTransparencyLayer (0.96f); g.setColour (juce::Colours::red); g.fillEllipse (900.0f, 500.0f, 80.0f, 80.0f); g.endTransparencyLayer(); }), 2) << "\n"
              << "m_spriteHigh=" << juce::String (micro (30, [&] (juce::Graphics& g) { g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.setColour (juce::Colours::white); g.drawImage (microSprite, juce::Rectangle<float> (900.0f, 500.0f, 64.0f, 84.0f)); }), 2) << "\n";

    ms::SpectrumAnalyzer analyzer;
    analyzer.prepare (48000.0, 96);

    std::vector<float> samples (8192);

    for (int i = 0; i < 8192; ++i)
        samples[(size_t) i] = std::sin ((float) i * 0.05f) * 0.4f;

    const auto analyzerStart = juce::Time::getMillisecondCounterHiRes();

    for (int i = 0; i < 300; ++i)
    {
        analyzer.pushInterleaved (samples.data(), (int) samples.size(), 1);
        analyzer.update ((double) i / 60.0);
    }

    const auto analyzerMs = (juce::Time::getMillisecondCounterHiRes() - analyzerStart) / 300.0;

    juce::String adapterInfo;
  #if JUCE_WINDOWS
    {
        IDXGIFactory1* factory = nullptr;

        if (SUCCEEDED (CreateDXGIFactory1 (__uuidof (IDXGIFactory1), (void**) &factory)) && factory != nullptr)
        {
            for (UINT i = 0;; ++i)
            {
                IDXGIAdapter1* adapter = nullptr;

                if (factory->EnumAdapters1 (i, &adapter) == DXGI_ERROR_NOT_FOUND)
                    break;

                if (adapter != nullptr)
                {
                    DXGI_ADAPTER_DESC1 desc {};

                    if (SUCCEEDED (adapter->GetDesc1 (&desc)))
                        adapterInfo << juce::String (juce::CharPointer_UTF16 (desc.Description))
                                    << " vendor=0x" << juce::String::toHexString ((int) desc.VendorId)
                                    << " dedicatedMB=" << juce::String ((double) desc.DedicatedVideoMemory / (1024.0 * 1024.0), 0)
                                    << " flags=" << (int) desc.Flags << "\n";

                    adapter->Release();
                }
            }

            factory->Release();
        }
    }
  #endif

    juce::String log;
    log << adapterInfo << "bg1080pMs=" << juce::String (measureRender (1920, 1080, 30, 0), 2) << "\n"
        << "render1080pMs=" << juce::String (measureRender (1920, 1080, 60, 1), 2) << "\n"
        << "renderNormal1080pMs=" << juce::String (measureRender (1920, 1080, 60, 2), 2) << "\n"
        << "bg1440pMs=" << juce::String (measureRender (2560, 1440, 20, 0), 2) << "\n"
        << "render1440pMs=" << juce::String (measureRender (2560, 1440, 40, 1), 2) << "\n"
        << "renderNormal1440pMs=" << juce::String (measureRender (2560, 1440, 40, 2), 2) << "\n"
        << "analyzerUpdateMs=" << juce::String (analyzerMs, 3) << "\n"
        << breakdown;

    logFile.replaceWithText (log);
}

void runPlaybackSelfTest (const juce::File& audioFile, const juce::File& logFile)
{
    juce::String log;

    {
        ms::AudioEngine engine;
        juce::String error;

        if (! engine.loadFile (audioFile, error))
        {
            log = "LOAD_FAIL: " + error;
        }
        else
        {
            engine.play();

            ms::SpectrumAnalyzer analyzer;
            analyzer.prepare (engine.getSampleRate(), 96);

            std::vector<float> temp (16384);
            juce::int64 samplesDrained = 0;
            float peakLevel = 0.0f;
            const auto startMs = juce::Time::getMillisecondCounter();

            while (juce::Time::getMillisecondCounter() - startMs < 3000)
            {
                juce::Thread::sleep (10);

                for (;;)
                {
                    const auto got = engine.getFifo().pop (temp.data(), (int) temp.size());

                    if (got <= 0)
                        break;

                    samplesDrained += got;
                    analyzer.pushInterleaved (temp.data(), got, 1);
                }

                peakLevel = juce::jmax (peakLevel, analyzer.update (engine.getPosition()).level);
            }

            log << "OK\n"
                << "deviceError=" << engine.getDeviceError() << "\n"
                << "sampleRate=" << juce::String (engine.getSampleRate(), 2) << "\n"
                << "length=" << juce::String (engine.getLength(), 3) << "\n"
                << "position=" << juce::String (engine.getPosition(), 3) << "\n"
                << "samplesDrained=" << (int) samplesDrained << "\n"
                << "peakLevel=" << juce::String (peakLevel, 4) << "\n";

            engine.stop();
        }
    }

    logFile.replaceWithText (log);
}

void runExportSelfTest (const juce::File& audioFile, const juce::File& outputFile,
                        const juce::String& formatName, const juce::File& backgroundVideo = {})
{
    ms::VisualizerRenderer renderer;

    auto addLayer = [&renderer] (const juce::String& typeId, float opacity)
    {
        if (auto layer = ms::LayerRegistry::getInstance().create (typeId))
        {
            layer->setOpacity (opacity);
            renderer.addLayer (std::move (layer));
        }
    };

    addLayer ("radial_spectrum", 0.85f);
    addLayer ("spectrum_bars", 1.0f);
    addLayer ("particles", 0.7f);

    ms::Theme theme;

    if (backgroundVideo.existsAsFile())
    {
        theme.backgroundMode = ms::Theme::BackgroundMode::video;
        theme.backgroundVideo = backgroundVideo;
        // 明暗设为 0，便于在导出帧中核对背景视频原始画面
        theme.backgroundVideoOpacity = 0.0f;
    }

    ms::ExportSettings settings;
    settings.audioFile = audioFile;
    settings.outputFile = outputFile;
    settings.width = 1920;
    settings.height = 1080;
    settings.fps = 30;
    settings.durationSeconds = 4.0;
    settings.theme = theme;

    if (formatName == "mov")
        settings.format = ms::ExportSettings::OutputFormat::movProRes4444;
    else if (formatName == "webm")
        settings.format = ms::ExportSettings::OutputFormat::webmVp9Alpha;
    else
        settings.format = ms::ExportSettings::OutputFormat::mp4H264;

    settings.renderer = renderer.createClone();

    ms::VideoExporter exporter;
    juce::String error;
    const auto success = exporter.exportSynchronously (std::move (settings), error);

    auto logFile = outputFile.getSiblingFile ("selftest_export.log");
    logFile.replaceWithText (success ? "OK" : ("FAIL: " + error));
}

void runVideoBackgroundSelfTest (const juce::File& videoFile, const juce::File& outputDir)
{
    outputDir.createDirectory();

    juce::String log;
    int failures = 0;

    const auto check = [&log, &failures] (bool condition, const juce::String& label)
    {
        log << (condition ? "PASS " : "FAIL ") << label << "\n";

        if (! condition)
            ++failures;
    };

    const auto writePng = [&outputDir] (const juce::Image& image, const juce::String& fileName)
    {
        if (! image.isValid())
            return;

        auto file = outputDir.getChildFile (fileName);
        file.deleteFile();

        if (auto stream = file.createOutputStream())
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }
    };

    const auto imagesDiffer = [] (const juce::Image& a, const juce::Image& b)
    {
        if (! a.isValid() || ! b.isValid()
            || a.getWidth() != b.getWidth() || a.getHeight() != b.getHeight())
            return false;

        const auto stepX = juce::jmax (1, a.getWidth() / 16);
        const auto stepY = juce::jmax (1, a.getHeight() / 16);

        for (int y = 0; y < a.getHeight(); y += stepY)
            for (int x = 0; x < a.getWidth(); x += stepX)
                if (a.getPixelAt (x, y) != b.getPixelAt (x, y))
                    return true;

        return false;
    };

    // —— 1. 主题序列化往返（PresetStore）——
    {
        ms::Theme theme;
        theme.backgroundMode = ms::Theme::BackgroundMode::video;
        theme.backgroundVideo = videoFile;
        theme.backgroundVideoOpacity = 0.23f;
        theme.backgroundVideoAudio = true;
        theme.backgroundImage = juce::File ("C:/fake/bg.png");
        theme.backgroundImageOpacity = 0.47f;

        ms::VisualizerRenderer renderer;
        const auto state = ms::PresetStore::toJson (theme, renderer);

        ms::Theme restored;
        restored.backgroundMode = ms::Theme::BackgroundMode::gradient;
        ms::VisualizerRenderer restoredRenderer;
        const auto ok = ms::PresetStore::fromJson (state, restored, restoredRenderer);

        check (ok, "fromJson 成功");
        check (restored.backgroundMode == ms::Theme::BackgroundMode::video, "backgroundMode 保持视频背景");
        check (restored.backgroundVideo == videoFile, "backgroundVideo 路径往返一致");
        check (std::abs (restored.backgroundVideoOpacity - 0.23f) < 0.001f, "backgroundVideoOpacity 往返一致");
        check (restored.backgroundVideoAudio, "backgroundVideoAudio 往返一致");
        check (std::abs (restored.backgroundImageOpacity - 0.47f) < 0.001f, "backgroundImageOpacity 保持独立");
    }

    // —— 1b. 旧预设缺少 backgroundVideoAudio 字段时保持默认静音 ——
    {
        ms::Theme theme;
        ms::VisualizerRenderer renderer;
        auto state = ms::PresetStore::toJson (theme, renderer);

        if (auto* root = state.getDynamicObject())
            if (auto* themeObj = root->getProperty ("theme").getDynamicObject())
                themeObj->removeProperty ("backgroundVideoAudio");

        ms::Theme restored;
        ms::VisualizerRenderer restoredRenderer;
        ms::PresetStore::fromJson (state, restored, restoredRenderer);
        check (! restored.backgroundVideoAudio, "旧预设缺少 backgroundVideoAudio 时保持默认静音");
    }

    // —— 2. 渲染器：视频帧绘制 / 明暗遮罩 / 缺帧回退渐变 ——
    {
        ms::Theme theme;
        theme.backgroundMode = ms::Theme::BackgroundMode::video;
        theme.backgroundTop = juce::Colour (0xff102030);
        theme.backgroundBottom = juce::Colour (0xff102030);
        theme.bloomAmount = 0.0f;
        theme.vignetteStrength = 0.0f;
        theme.pulseStrength = 0.0f;
        theme.grainAmount = 0.0f;

        ms::VisualizerRenderer renderer;
        ms::AnalysisFrame frame;

        juce::Image redFrame (juce::Image::ARGB, 64, 36, true);
        {
            juce::Graphics g (redFrame);
            g.fillAll (juce::Colour (0xffe02020));
        }

        const auto renderTo = [&] (const juce::Image* video, float dim)
        {
            theme.backgroundVideoOpacity = dim;
            juce::Image out (juce::Image::ARGB, 64, 36, true);
            {
                juce::Graphics g (out);
                renderer.render (g, 64, 36, frame, 0.0, 1.0f / 60.0f, 0.0f, theme, nullptr, video);
            }
            return out;
        };

        const auto lit = renderTo (&redFrame, 0.0f);
        const auto litPixel = lit.getPixelAt (32, 6);
        check (litPixel.getRed() > 200 && litPixel.getGreen() < 60 && litPixel.getBlue() < 60,
               "视频帧按原亮度绘制（明暗=0）");

        const auto dimmed = renderTo (&redFrame, 1.0f);
        const auto dimPixel = dimmed.getPixelAt (32, 6);
        check (dimPixel.getRed() < litPixel.getRed() - 80, "明暗遮罩使画面变暗");

        const auto fallback = renderTo (nullptr, 0.0f);
        const auto fallbackPixel = fallback.getPixelAt (32, 6);
        check (std::abs (fallbackPixel.getRed() - 0x10) <= 2
               && std::abs (fallbackPixel.getGreen() - 0x20) <= 2
               && std::abs (fallbackPixel.getBlue() - 0x30) <= 2,
               "缺少视频帧时回退为主题渐变");
    }

    // —— 3. 顺序读取器（导出路径）：按导出帧率取帧并可循环 ——
    if (videoFile.existsAsFile())
    {
        ms::VideoBackgroundReader reader;
        juce::String error;
        const auto opened = reader.open (videoFile, "ffmpeg", 160, 90, 30, error);
        check (opened, "打开背景视频: " + error);

        if (opened)
        {
            juce::Image first, middle;
            int frames = 0;
            bool framesValid = true;

            // 读取 120 帧（4 秒 @30fps），超过 2 秒测试视频长度以验证循环
            for (int i = 0; i < 120; ++i)
            {
                juce::Image decoded;

                if (! reader.readNextFrame (decoded) || ! decoded.isValid())
                {
                    framesValid = false;
                    break;
                }

                if (i == 0)
                    first = decoded;
                if (i == 45)
                    middle = decoded;

                ++frames;
            }

            check (framesValid && frames == 120, "顺序读取 120 帧（4s@30fps，含循环）");
            check (first.getWidth() == 160 && first.getHeight() == 90, "解码帧为目标尺寸 160x90");
            check (imagesDiffer (first, middle), "不同时间点画面不同");

            writePng (first, "video_bg_reader_first.png");
            writePng (middle, "video_bg_reader_mid.png");

            // 用 960x540 真实解码帧通过渲染器合成一张预览截图
            ms::VideoBackgroundReader hiReader;
            juce::String hiError;
            juce::Image hiFrame;

            if (hiReader.open (videoFile, "ffmpeg", 960, 540, 30, hiError)
                && hiReader.readNextFrame (hiFrame))
            {
                ms::Theme theme;
                theme.backgroundMode = ms::Theme::BackgroundMode::video;
                theme.backgroundVideo = videoFile;
                theme.backgroundVideoOpacity = 0.25f;

                ms::VisualizerRenderer renderer;
                ms::AnalysisFrame frame;
                juce::Image composed (juce::Image::ARGB, 960, 540, true);
                {
                    juce::Graphics g (composed);
                    renderer.render (g, 960, 540, frame, 0.0, 1.0f / 60.0f, 0.0f, theme, nullptr, &hiFrame);
                }
                writePng (composed, "video_bg_composed.png");
                check (composed.getPixelAt (480, 270).getAlpha() == 255, "合成画面不透明");
            }
            else
            {
                check (false, "高分辨率背景帧解码: " + hiError);
            }
        }
    }
    else
    {
        check (false, "背景视频测试文件存在: " + videoFile.getFullPathName());
    }

    // —— 4. 实时解码器（预览路径）——
    if (videoFile.existsAsFile())
    {
        ms::VideoBackgroundPlayer player;
        juce::String error;
        const auto started = player.start (videoFile, "ffmpeg", 160, 90, error, true);
        check (started, "启动实时解码: " + error);
        check (player.getAudioSource() != nullptr, "开启音频时提供音轨辅助源");

        if (started)
        {
            juce::Image latest;
            bool sawRunning = false;
            const auto deadline = juce::Time::getMillisecondCounter() + 5000;

            while (juce::Time::getMillisecondCounter() < deadline)
            {
                if (player.isRunning())
                    sawRunning = true;

                player.copyLatestFrame (latest);

                if (latest.isValid())
                    break;

                juce::Thread::sleep (15);
            }

            check (sawRunning, "解码线程在运行");
            check (latest.isValid() && latest.getWidth() == 160 && latest.getHeight() == 90,
                   "实时解码产出 160x90 新帧");

            // 等待一个后续帧
            juce::Image next;
            const auto nextDeadline = juce::Time::getMillisecondCounter() + 2500;

            while (juce::Time::getMillisecondCounter() < nextDeadline)
            {
                if (player.copyLatestFrame (next))
                    break;

                juce::Thread::sleep (10);
            }

            check (next.isValid(), "实时解码持续产出后续帧");
            check (imagesDiffer (latest, next), "后续帧画面与首帧不同");
            check (player.hasFrame(), "hasFrame() 为 true");

            player.stop();
            check (! player.isRunning(), "stop() 后解码线程停止");
        }
    }

    // —— 4b. 实时音轨解码（预览路径）——
    if (videoFile.existsAsFile())
    {
        ms::VideoAudioPlayer audioPlayer;
        juce::String error;
        const auto started = audioPlayer.start (videoFile, "ffmpeg", error);
        check (started, "启动音轨解码: " + error);

        if (started)
        {
            juce::AudioBuffer<float> buffer (2, 512);
            bool receivedAudio = false;
            const auto deadline = juce::Time::getMillisecondCounter() + 5000;

            while (juce::Time::getMillisecondCounter() < deadline && ! receivedAudio)
            {
                buffer.clear();
                audioPlayer.addToBuffer (buffer, 0, buffer.getNumSamples(), 48000.0);

                for (int ch = 0; ch < buffer.getNumChannels() && ! receivedAudio; ++ch)
                    for (int i = 0; i < buffer.getNumSamples(); ++i)
                        if (std::abs (buffer.getSample (ch, i)) > 1.0e-5f)
                        {
                            receivedAudio = true;
                            break;
                        }

                if (! receivedAudio)
                    juce::Thread::sleep (20);
            }

            check (receivedAudio, "音轨解码产出非静音 PCM（测试视频需包含音轨）");

            if (receivedAudio)
            {
                // 辅助音源必须以叠加方式写入，不能覆盖主音轨内容：
                // 缓冲预填 1.0 后叠加均值约为 0 的音频信号，输出均值应仍接近 1.0
                buffer.clear();
                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                    for (int i = 0; i < buffer.getNumSamples(); ++i)
                        buffer.setSample (ch, i, 1.0f);

                audioPlayer.addToBuffer (buffer, 0, buffer.getNumSamples(), 48000.0);

                double sum = 0.0;
                int count = 0;

                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                    for (int i = 0; i < buffer.getNumSamples(); ++i)
                    {
                        sum += (double) buffer.getSample (ch, i);
                        ++count;
                    }

                const auto mean = count > 0 ? sum / (double) count : 0.0;
                check (mean > 0.5, "音轨以叠加方式混入输出缓冲");
            }

            audioPlayer.stop();
            check (! audioPlayer.isRunning(), "stop() 后音轨解码线程停止");
        }
    }

    // —— 5. 异常路径 ——
    {
        ms::VideoBackgroundPlayer player;
        juce::String error;
        check (! player.start (juce::File ("C:/__not_exists__.mp4"), "ffmpeg", 160, 90, error),
               "不存在的视频启动失败");
        check (error.isNotEmpty(), "错误信息非空: " + error);

        ms::VideoBackgroundReader reader;
        error.clear();
        check (! reader.open (juce::File ("C:/__not_exists__.mp4"), "ffmpeg", 160, 90, 30, error),
               "不存在的视频无法打开");
    }

    log << (failures == 0 ? "ALL PASS" : ("FAILURES: " + juce::String (failures))) << "\n";
    outputDir.getChildFile ("selftest_video_bg.log").replaceWithText (log);
}

class MainWindow final : public juce::DocumentWindow
{
public:
    explicit MainWindow (const juce::File& startupFile)
        : juce::DocumentWindow ("音乐可视化播放器",
                                juce::Colour (0xff05070d),
                                juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);

        auto* content = new ms::MainComponent();
        setContentOwned (content, true);
        setResizable (true, true);
        setResizeLimits (1280, 800, 3200, 2000);
        centreWithSize (1600, 960);
        setVisible (true);

        if (startupFile.existsAsFile())
            content->openFile (startupFile);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

} // namespace

class MusicShowApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "音乐可视化播放器"; }
    const juce::String getApplicationVersion() override { return "1.0.0"; }
    bool moreThanOneInstanceAllowed() override
    {
        // 自检 / 图标导出命令行不参与单实例限制：应用正在运行时也能并行执行
        const auto params = getCommandLineParameters();
        return params.contains ("--selftest-") || params.contains ("--export-app-icon");
    }

    void initialise (const juce::String& commandLine) override
    {
        const auto arguments = juce::StringArray::fromTokens (commandLine, true);
        const auto exportIconIndex = arguments.indexOf ("--export-app-icon");

        if (exportIconIndex >= 0 && arguments.size() > exportIconIndex + 1)
        {
            // 导出应用图标母版 PNG（供 CMake 的 ICON_BIG / juceaide 生成 exe 内的 .ico）
            const auto outputFile = juce::File (arguments[exportIconIndex + 1]);
            const auto size = arguments.size() > exportIconIndex + 2
                                ? arguments[exportIconIndex + 2].getIntValue()
                                : 512;
            outputFile.getParentDirectory().createDirectory();
            outputFile.deleteFile();

            if (auto stream = outputFile.createOutputStream())
            {
                juce::PNGImageFormat png;
                png.writeImageToStream (ms::createAppIconImage (size > 0 ? size : 512), *stream);
            }

            quit();
            return;
        }

        const auto uiTestIndex = arguments.indexOf ("--selftest-ui");

        if (uiTestIndex >= 0 && arguments.size() > uiTestIndex + 1)
        {
            runUiSelfTest (juce::File (arguments[uiTestIndex + 1]));
            quit();
            return;
        }

        const auto effectPresetTestIndex = arguments.indexOf ("--selftest-effect-presets");

        if (effectPresetTestIndex >= 0 && arguments.size() > effectPresetTestIndex + 1)
        {
            runEffectPresetSelfTest (juce::File (arguments[effectPresetTestIndex + 1]));
            quit();
            return;
        }

        const auto dialogsTestIndex = arguments.indexOf ("--selftest-dialogs");

        if (dialogsTestIndex >= 0 && arguments.size() > dialogsTestIndex + 1)
        {
            const auto bgImage = arguments.size() > dialogsTestIndex + 2
                                   ? juce::File (arguments[dialogsTestIndex + 2])
                                   : juce::File();
            const auto bgVideo = arguments.size() > dialogsTestIndex + 3
                                   ? juce::File (arguments[dialogsTestIndex + 3])
                                   : juce::File();
            runDialogsSelfTest (juce::File (arguments[dialogsTestIndex + 1]), bgImage, bgVideo);
            quit();
            return;
        }

        const auto videoBgTestIndex = arguments.indexOf ("--selftest-video-bg");

        if (videoBgTestIndex >= 0 && arguments.size() > videoBgTestIndex + 2)
        {
            runVideoBackgroundSelfTest (juce::File (arguments[videoBgTestIndex + 1]),
                                        juce::File (arguments[videoBgTestIndex + 2]));
            quit();
            return;
        }

        const auto dodgeTestIndex = arguments.indexOf ("--selftest-dodge");

        if (dodgeTestIndex >= 0 && arguments.size() > dodgeTestIndex + 1)
        {
            runDodgeSelfTest (juce::File (arguments[dodgeTestIndex + 1]));
            quit();
            return;
        }

        const auto danmakuTestIndex = arguments.indexOf ("--selftest-danmaku");

        if (danmakuTestIndex >= 0 && arguments.size() > danmakuTestIndex + 1)
        {
            runDanmakuSelfTest (juce::File (arguments[danmakuTestIndex + 1]));
            quit();
            return;
        }

        const auto layersTestIndex = arguments.indexOf ("--selftest-layers");

        if (layersTestIndex >= 0 && arguments.size() > layersTestIndex + 1)
        {
            runLayersSelfTest (juce::File (arguments[layersTestIndex + 1]));
            quit();
            return;
        }

        const auto kaleidoscopeTestIndex = arguments.indexOf ("--selftest-kaleidoscope");

        if (kaleidoscopeTestIndex >= 0 && arguments.size() > kaleidoscopeTestIndex + 1)
        {
            runKaleidoscopeSelfTest (juce::File (arguments[kaleidoscopeTestIndex + 1]));
            quit();
            return;
        }

        const auto playlistTestIndex = arguments.indexOf ("--selftest-playlist");

        if (playlistTestIndex >= 0 && arguments.size() > playlistTestIndex + 1)
        {
            runPlaylistSelfTest (juce::File (arguments[playlistTestIndex + 1]));
            quit();
            return;
        }

        const auto iconsTestIndex = arguments.indexOf ("--selftest-icons");

        if (iconsTestIndex >= 0 && arguments.size() > iconsTestIndex + 1)
        {
            runIconsSelfTest (juce::File (arguments[iconsTestIndex + 1]));
            quit();
            return;
        }

        const auto perfTestIndex = arguments.indexOf ("--selftest-perf");

        if (perfTestIndex >= 0 && arguments.size() > perfTestIndex + 1)
        {
            runPerfSelfTest (juce::File (arguments[perfTestIndex + 1]));
            quit();
            return;
        }

        const auto playTestIndex = arguments.indexOf ("--selftest-play");

        if (playTestIndex >= 0 && arguments.size() > playTestIndex + 2)
        {
            runPlaybackSelfTest (juce::File (arguments[playTestIndex + 1]),
                                 juce::File (arguments[playTestIndex + 2]));
            quit();
            return;
        }

        const auto testIndex = arguments.indexOf ("--selftest-export");

        if (testIndex >= 0 && arguments.size() > testIndex + 2)
        {
            // 可选第 4 个参数指定导出格式：mp4（默认）/ mov / webm
            const auto formatName = arguments.size() > testIndex + 3
                                      ? arguments[testIndex + 3].toLowerCase()
                                      : juce::String ("mp4");
            // 可选第 5 个参数指定背景视频（主题切换为视频背景模式）
            const auto bgVideo = arguments.size() > testIndex + 4
                                   ? juce::File (arguments[testIndex + 4])
                                   : juce::File();

            runExportSelfTest (juce::File (arguments[testIndex + 1]),
                               juce::File (arguments[testIndex + 2]),
                               formatName, bgVideo);
            quit();
            return;
        }

        lookAndFeel = std::make_unique<ms::AppLookAndFeel>();
        juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get());

        juce::File startupFile;
        const auto openIndex = arguments.indexOf ("--open");

        if (openIndex >= 0 && arguments.size() > openIndex + 1)
            startupFile = juce::File (arguments[openIndex + 1]);

        const auto perfLogIndex = arguments.indexOf ("--perf-log");

        if (perfLogIndex >= 0 && arguments.size() > perfLogIndex + 1)
        {
            const auto frameLog = juce::File (arguments[perfLogIndex + 1]);
            frameLog.deleteFile();
            ms::VisualizerCanvas::setFrameLogFile (frameLog);
        }

        window = std::make_unique<MainWindow> (startupFile);
    }

    void shutdown() override
    {
        window.reset();

        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        lookAndFeel.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

    void anotherInstanceStarted (const juce::String&) override {}

private:
    std::unique_ptr<ms::AppLookAndFeel> lookAndFeel;
    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (MusicShowApplication)
