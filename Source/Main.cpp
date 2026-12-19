#include <JuceHeader.h>
#include <cmath>
#include <array>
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
#include "Core/DanmakuStore.h"
#include "Core/PresetStore.h"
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

void runDialogsSelfTest (const juce::File& outputDir, const juce::File& backgroundImage)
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
                           ms::Theme::BackgroundMode::image })
        {
            ms::Theme theme;
            theme.backgroundMode = mode;

            if (mode == ms::Theme::BackgroundMode::image)
                theme.backgroundImage = backgroundImage;

            ms::AppearanceDialog dialog (theme, nullptr);
            dialog.setSize (560, 620);

            juce::String suffix = mode == ms::Theme::BackgroundMode::none ? "none"
                                 : mode == ms::Theme::BackgroundMode::gradient ? "gradient" : "image";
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

        for (const auto& p : layerParams)
        {
            if (p.id == "dodge" && p.isBoolean && p.defaultValue > 0.5f) hasDodgeSwitch = true;
            if (p.id == "moveSpeed" && ! p.isBoolean) hasSpeedParam = true;
            if (p.id == "hitbox" && ! p.isBoolean) hasHitboxParam = true;
            if (p.id == "lives" && ! p.isBoolean) hasLivesParam = true;
            if (p.id == "bombs" && ! p.isBoolean) hasBombsParam = true;
        }

        check (layerParams.size() == 5 && hasDodgeSwitch && hasSpeedParam && hasHitboxParam
                   && hasLivesParam && hasBombsParam,
               "danmaku layer exposes dodge params (on by default)");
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

            if (starCard != nullptr)
            {
                starCard->onClick();
                check (galleryRenderer.getLayers().size() == 1 && lastSelection == 0
                           && starCard->getButtonText().startsWith ("已添加 · "),
                       "gallery card click adds danmaku layer");

                starCard->onClick();
                check (galleryRenderer.getLayers().empty() && lastSelection == -1
                           && ! starCard->getButtonText().startsWith ("已添加 · "),
                       "gallery card second click removes danmaku layer");
            }

            // 截图时重新点击卡片添加，展示「已添加」状态
            if (starCard != nullptr)
                starCard->onClick();

            gallery->setSize (gallery->getWidth(), gallery->getHeight());

            // 画面板窗口底色后离屏绘制（对话框实际背景色为 0xff0c1423）
            juce::Image galleryImage (juce::Image::ARGB, gallery->getWidth(), gallery->getHeight(), true);

            {
                juce::Graphics g (galleryImage);
                g.fillAll (juce::Colour (0xff0c1423));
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

            ms::LayerPanel panel (panelRenderer, [] {});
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

            for (const auto& p : params)
            {
                if (p.id == "dodge" && p.isBoolean && p.defaultValue > 0.5f)
                {
                    hasDodgeSwitch = true;
                    dodgeLabelOk = (p.name == juce::String::fromUTF8 ("弹幕游戏"));
                }
                if (p.id == "moveSpeed" && ! p.isBoolean) hasSpeedParam = true;
                if (p.id == "hitbox" && ! p.isBoolean) hasHitboxParam = true;
                if (p.id == "lives" && ! p.isBoolean) hasLivesParam = true;
                if (p.id == "bombs" && ! p.isBoolean) hasBombsParam = true;
            }

            check (params.size() == 5 && hasDodgeSwitch && hasSpeedParam && hasHitboxParam
                       && hasLivesParam && hasBombsParam,
                   "dodge: layer exposes 5 dodge params");
            check (dodgeLabelOk, "dodge: boolean switch is labelled 弹幕游戏");
            check (layerForCheck->getParam ("dodge") > 0.5f && layerForCheck->getParam ("lives") == 3.0f
                       && layerForCheck->getParam ("bombs") == 2.0f,
                   "dodge: layer defaults initialised (dodge on, 3 lives, 2 bombs)");

            layerForCheck->setParam ("lives", 5.0f);
            layerForCheck->setParam ("bombs", 4.0f);
            layerForCheck->setParam ("moveSpeed", 0.90f);
            layerForCheck->setParam ("hitbox", 1.50f);

            if (auto copy = layerForCheck->cloneLayer())
            {
                const auto* dodgeCopy = dynamic_cast<const ms::DanmakuLayer*> (copy.get());
                check (dodgeCopy != nullptr && copy->getParam ("lives") == 5.0f && copy->getParam ("bombs") == 4.0f
                           && std::abs (copy->getParam ("moveSpeed") - 0.90f) < 1e-4f
                           && std::abs (copy->getParam ("hitbox") - 1.50f) < 1e-4f,
                       "dodge: cloneLayer keeps dodge params");
            }
            else
            {
                check (false, "dodge: cloneLayer keeps dodge params");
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
                           && restored.getParam ("dodge") > 0.5f,
                       "dodge: PresetStore roundtrip keeps dodge params");
            }
            else
            {
                check (false, "dodge: PresetStore roundtrip keeps dodge params");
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
                renderer.addLayer (std::move (layer));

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

        // 关闭「弹幕游戏」开关：仅保留弹幕，不绘制人物 / HUD / 提示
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
            {
                layer->setParam ("dodge", 0.0f);
                offRenderer.addLayer (std::move (layer));
            }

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
            check (std::abs (offHudPixel - offBgTop) < 0.02f, "dodge: disabling the game hides the HUD");

            const auto offBgBottom = offImage.getPixelAt (8, (int) (height * 0.86f)).getBrightness();
            const auto offPlayerPixel = offImage.getPixelAt (width / 2, (int) (height * 0.86f)).getBrightness();
            check (std::abs (offPlayerPixel - offBgBottom) < 0.02f, "dodge: disabling the game hides the player sprite");

            const auto offHintBg = offImage.getPixelAt (8, height - 20).getBrightness();
            const auto offHintPixel = offImage.getPixelAt (width / 2, height - 20).getBrightness();
            check (std::abs (offHintPixel - offHintBg) < 0.02f, "dodge: disabling the game hides control hints");

            writePng (offImage, "dodge_off_live.png");
        }

        // 图层面板：选中弹幕层后显示「弹幕游戏」参数组
        {
            ms::AppLookAndFeel lookAndFeel;
            juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

            ms::VisualizerRenderer panelRenderer;

            if (auto layer = registry.create (typeId))
                panelRenderer.addLayer (std::move (layer));

            ms::LayerPanel panel (panelRenderer, [] {});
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

void runIconsSelfTest (const juce::File& outputFile)
{
    const std::array<ms::IconGlyph, 23> glyphs
    {
        ms::IconGlyph::play, ms::IconGlyph::pause, ms::IconGlyph::stop, ms::IconGlyph::plus,
        ms::IconGlyph::trash, ms::IconGlyph::chevronUp, ms::IconGlyph::chevronDown,
        ms::IconGlyph::eye, ms::IconGlyph::eyeOff, ms::IconGlyph::video, ms::IconGlyph::palette,
        ms::IconGlyph::save, ms::IconGlyph::load, ms::IconGlyph::expand, ms::IconGlyph::collapse,
        ms::IconGlyph::bgNone, ms::IconGlyph::bgColour, ms::IconGlyph::bgImage,
        ms::IconGlyph::musicNote, ms::IconGlyph::sparkle, ms::IconGlyph::speaker,
        ms::IconGlyph::danmaku, ms::IconGlyph::restart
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

void runExportSelfTest (const juce::File& audioFile, const juce::File& outputFile, const juce::String& formatName)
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
    bool moreThanOneInstanceAllowed() override { return false; }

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

        const auto dialogsTestIndex = arguments.indexOf ("--selftest-dialogs");

        if (dialogsTestIndex >= 0 && arguments.size() > dialogsTestIndex + 1)
        {
            const auto bgImage = arguments.size() > dialogsTestIndex + 2
                                   ? juce::File (arguments[dialogsTestIndex + 2])
                                   : juce::File();
            runDialogsSelfTest (juce::File (arguments[dialogsTestIndex + 1]), bgImage);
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

            runExportSelfTest (juce::File (arguments[testIndex + 1]),
                               juce::File (arguments[testIndex + 2]),
                               formatName);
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
