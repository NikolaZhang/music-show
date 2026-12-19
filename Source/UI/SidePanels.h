#pragma once

#include <JuceHeader.h>
#include "../Visual/VisualizerRenderer.h"
#include "AppIcons.h"
#include <functional>
#include <memory>

namespace ms
{

class PlaylistPanel final : public juce::Component,
                            private juce::FileDragAndDropTarget
{
public:
    PlaylistPanel();
    ~PlaylistPanel() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    void addFiles (const juce::StringArray& paths, bool loadFirst);
    void addFile (const juce::File& file);
    void setCurrentFile (const juce::File& file);
    void openAddDialog();

    std::function<void (const juce::File&)> onFileChosen;

private:
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    void removeSelected();
    void chooseFile (int index);

    std::vector<juce::File> files;
    juce::ListBox list;
    juce::Rectangle<int> listBounds;
    std::unique_ptr<juce::ListBoxModel> model;
    IconButton addButton { "添加音乐", IconGlyph::plus };
    IconButton removeButton { "移除", IconGlyph::trash, IconButton::Style::ghost };
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::File currentFile;
    int selectedIndex = -1;

    // 显示计数开关
    juce::ToggleButton showCountToggle;

    friend struct PlaylistListModel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaylistPanel)
};

class LayerSettingsComponent;

class LayerPanel final : public juce::Component
{
public:
    LayerPanel (VisualizerRenderer& rendererToUse, std::function<void()> onChangedCallback);
    ~LayerPanel() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    void refresh();
    void selectLayer (int index);

private:
    void addEffect();
    void openDanmakuDialog();
    void refreshSettingsForSelection();
    void updateSettingsViewportSize();
    void removeSelected();
    void moveSelected (int delta);
    void toggleSelectedVisibility();
    void notifyChanged();
    int getSelectedIndex() const;
    VisualizerLayer* getSelectedLayer() const;

    VisualizerRenderer& renderer;
    std::function<void()> onChanged;
    juce::ListBox list;
    juce::Rectangle<int> listBounds;
    std::unique_ptr<juce::ListBoxModel> model;
    IconButton addButton { "添加效果", IconGlyph::plus };
    IconButton danmakuButton { "新建弹幕", IconGlyph::danmaku };
    IconButton removeButton { "删除", IconGlyph::trash, IconButton::Style::ghost };
    IconButton upButton { "上移", IconGlyph::chevronUp };
    IconButton downButton { "下移", IconGlyph::chevronDown };
    IconButton visibleButton { "显隐", IconGlyph::eye };
    std::unique_ptr<LayerSettingsComponent> settings;
    juce::Viewport settingsViewport;
    int selectedIndex = -1;

    friend struct LayerListModel;
    friend class LayerSettingsComponent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayerPanel)
};

/** 「添加效果」画廊内容：上方为内置效果，下方为「新建弹幕」保存的自定义弹幕。
    点击卡片切换图层状态，随后以建议的选中索引调用 onLayersChanged。 */
std::unique_ptr<juce::Component> createEffectGallery (VisualizerRenderer& renderer,
                                                      std::function<void (int selectedIndex)> onLayersChanged);

} // namespace ms
