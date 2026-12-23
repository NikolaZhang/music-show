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

    /** 添加文件或文件夹路径；文件夹会递归扫描其中的音频文件，已在列表中的文件不会重复添加。
        返回本次新增的曲目数量。 */
    int addFiles (const juce::StringArray& paths, bool loadFirst);
    void setCurrentFile (const juce::File& file);
    void openAddDialog();
    void openAddFolderDialog();

    /** 从磁盘恢复上次保存的播放列表与当前曲目（不会触发 onFileChosen）；返回需要加载的当前曲目。 */
    juce::File restoreLastState();

    juce::File getCurrentFile() const { return currentFile; }
    int getNumFiles() const { return (int) files.size(); }

    std::function<void (const juce::File&)> onFileChosen;
    std::function<void (const juce::String&)> onStatusMessage;

private:
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    void removeSelected();
    void chooseFile (int index);
    bool appendFileIfNew (const juce::File& file);
    bool isInPlaylist (const juce::File& file) const;
    juce::File getDialogStartDirectory() const;
    void saveState();

    std::vector<juce::File> files;
    juce::ListBox list;
    juce::Rectangle<int> listBounds;
    std::unique_ptr<juce::ListBoxModel> model;
    IconButton addButton { "添加音乐", IconGlyph::plus };
    IconButton folderButton { "添加文件夹", IconGlyph::folder };
    IconButton removeButton { "移除", IconGlyph::trash, IconButton::Style::ghost };
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::unique_ptr<juce::FileChooser> folderChooser;
    juce::File currentFile;
    juce::String lastAddedPath;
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
