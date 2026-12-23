#include "SidePanels.h"
#include "AppLookAndFeel.h"
#include "ParamWidgets.h"
#include "DanmakuDialog.h"
#include "../Core/DanmakuStore.h"
#include "../Core/EffectPresetStore.h"
#include "../Core/PlaylistStore.h"
#include "../Visual/LayerRegistry.h"
#include "../Visual/DanmakuPattern.h"
#include <algorithm>
#include <cmath>

namespace ms
{

namespace
{

constexpr int panelHeaderHeight = 32;
constexpr int panelPaddingX = 12;
constexpr int panelPaddingY = 10;
constexpr int listRowHeight = 30;

/** 列表行：圆角选中底 + 左侧强调条（其余状态保持透明，露出内嵌容器底色）。 */
void paintRowBackground (juce::Graphics& g, int width, int height, bool selected, juce::Colour barColour)
{
    if (! selected)
        return;

    g.setColour (ui::selectionFill());
    g.fillRoundedRectangle (4.0f, 2.0f, juce::jmax (0.0f, (float) width - 8.0f), juce::jmax (0.0f, (float) height - 4.0f), 7.0f);

    g.setColour (barColour);
    g.fillRoundedRectangle (7.0f, (float) height * 0.5f - 7.0f, 2.5f, 14.0f, 1.25f);
}

/** 面板头部：图标胶囊 + 标题 + 数量徽标（与 resized() 的头部预留高度一致）。 */
void paintPanelHeader (juce::Graphics& g, juce::Rectangle<int> panelBounds, const juce::String& title,
                       int count, const juce::String& unit, IconGlyph glyph, juce::Colour chipColour)
{
    auto header = panelBounds.reduced (panelPaddingX, 0).withTrimmedTop (panelPaddingY).withHeight (panelHeaderHeight);
    const auto chip = header.removeFromLeft (26).withSizeKeepingCentre (26, 26).toFloat();

    g.setColour (chipColour.withAlpha (0.15f));
    g.fillRoundedRectangle (chip, 8.0f);
    g.setColour (chipColour);
    g.fillPath (createIconPath (glyph, chip.reduced (6.0f)));

    header.removeFromLeft (8);

    const auto titleFont = uiFont (13.5f, true);
    const auto titleWidth = juce::GlyphArrangement::getStringWidth (titleFont, title);

    g.setColour (ui::textPrimary());
    g.setFont (titleFont);
    g.drawText (title,
                juce::Rectangle<float> ((float) header.getX(), (float) header.getY(), titleWidth + 6.0f, (float) header.getHeight()),
                juce::Justification::centredLeft, false);

    if (count < 0)
        return;

    const auto countText = juce::String (count) + " " + unit;
    const auto countFont = uiFont (10.5f);
    const auto pillWidth = juce::jmax (40.0f, juce::GlyphArrangement::getStringWidth (countFont, countText) + 18.0f);
    const auto pill = juce::Rectangle<float> (pillWidth, 20.0f)
                          .withCentre ({ (float) header.getX() + titleWidth + 10.0f + pillWidth * 0.5f, chip.getCentreY() });

    ui::drawPill (g, pill, juce::Colours::white.withAlpha (0.06f), juce::Colours::white.withAlpha (0.08f));
    g.setColour (ui::textSecondary());
    g.setFont (countFont);
    g.drawText (countText, pill, juce::Justification::centred, false);
}

/** 内嵌列表容器区域（paint 与 resized 共用）。 */
juce::Rectangle<int> getListContainerArea (juce::Rectangle<int> panelBounds, int bottomReservedHeight, int bottomGap)
{
    auto area = panelBounds.reduced (panelPaddingX, panelPaddingY);
    area.removeFromTop (panelHeaderHeight + 8);
    area.removeFromBottom (bottomReservedHeight + bottomGap);
    return area;
}

/** 效果层列表高度：优先保证下方设置区至少保留约 140px，列表本身限制在 84~210px。
    按钮区为两行：操作行（32）+ 间距（6）+ 图标行（32）= 70，较单行时多占 38px。 */
int computeLayerListHeight (juce::Rectangle<int> panelBounds)
{
    auto area = panelBounds.reduced (panelPaddingX, panelPaddingY);
    area.removeFromTop (panelHeaderHeight + 8);
    return juce::jlimit (84, 210, area.getHeight() - 32 - 6 - 32 - 8 - 10 - 140);
}

} // namespace

//==============================================================================
struct PlaylistListModel final : public juce::ListBoxModel
{
    explicit PlaylistListModel (PlaylistPanel& panel) : owner (panel) {}

    int getNumRows() override
    {
        return (int) owner.files.size();
    }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (! juce::isPositiveAndBelow (row, (int) owner.files.size()))
            return;

        const auto& file = owner.files[(size_t) row];
        const auto isCurrent = file == owner.currentFile;

        paintRowBackground (g, width, height, selected, ui::accent());

        const auto iconArea = juce::Rectangle<float> (15.0f, ((float) height - 13.0f) * 0.5f, 13.0f, 13.0f);
        g.setColour (isCurrent ? ui::accent() : ui::textMuted());
        g.fillPath (createIconPath (isCurrent ? IconGlyph::play : IconGlyph::musicNote, iconArea));

        g.setColour (isCurrent ? ui::accentBright() : (selected ? juce::Colours::white : ui::textPrimary()));
        g.setFont (uiFont (12.5f, isCurrent));
        g.drawText (file.getFileNameWithoutExtension(),
                    36, 0, juce::jmax (0, width - 46), height, juce::Justification::centredLeft, true);
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
    {
        owner.chooseFile (row);
    }

    void selectedRowsChanged (int row) override
    {
        owner.selectedIndex = row;
    }

    void deleteKeyPressed (int) override
    {
        owner.removeSelected();
    }

    PlaylistPanel& owner;
};

PlaylistPanel::PlaylistPanel()
    : model (std::make_unique<PlaylistListModel> (*this))
{
    list.setModel (model.get());
    list.setRowHeight (listRowHeight);
    list.setMultipleSelectionEnabled (false);
    list.setOutlineThickness (0);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (list);

    addButton.onClick = [this] { openAddDialog(); };
    folderButton.onClick = [this] { openAddFolderDialog(); };
    removeButton.onClick = [this] { removeSelected(); };
    addButton.setLabelText ("添加音乐");
    addButton.setIconSize (17.0f);
    addButton.setLabelFontHeight (12.5f);
    addButton.setTooltip ("添加音乐文件（支持拖拽文件或文件夹到列表）");
    folderButton.setTooltip ("添加文件夹（自动扫描文件夹及其子文件夹中的音乐）");
    folderButton.setIconSize (17.0f);
    removeButton.setTooltip ("移除选中的音乐");
    removeButton.setIconSize (17.0f);
    addAndMakeVisible (addButton);
    addAndMakeVisible (folderButton);
    addAndMakeVisible (removeButton);

    showCountToggle.setButtonText ("显示计数");
    showCountToggle.setToggleState (true, juce::dontSendNotification);
    showCountToggle.setColour (juce::ToggleButton::textColourId, ui::textMuted());
    showCountToggle.onStateChange = [this] { repaint(); };
    addAndMakeVisible (showCountToggle);
}

PlaylistPanel::~PlaylistPanel()
{
    list.setModel (nullptr);
}

void PlaylistPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    ui::drawCard (g, bounds, 14.0f);

    paintPanelHeader (g, getLocalBounds(), "播放列表",
                      showCountToggle.getToggleState() ? (int) files.size() : -1, "首",
                      IconGlyph::musicNote, ui::accent());

    const auto container = getListContainerArea (getLocalBounds(), 32, 8).toFloat();
    ui::drawInset (g, container, 10.0f);

    if (files.empty())
    {
        const auto area = container.reduced (16.0f, 0.0f);
        const auto centreY = area.getCentreY();
        const auto chip = juce::Rectangle<float> (36.0f, 36.0f).withCentre ({ area.getCentreX(), centreY - 20.0f });

        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillEllipse (chip);
        g.setColour (ui::textMuted());
        g.fillPath (createIconPath (IconGlyph::musicNote, chip.reduced (10.0f)));

        g.setColour (ui::textSecondary());
        g.setFont (uiFont (12.5f, true));
        g.drawText ("播放列表为空",
                    juce::Rectangle<float> (area.getX(), centreY + 4.0f, area.getWidth(), 20.0f),
                    juce::Justification::centred, false);

        g.setColour (ui::textMuted());
        g.setFont (uiFont (11.0f));
        g.drawText ("拖拽文件或文件夹到此处，或点击下方按钮",
                    juce::Rectangle<float> (area.getX(), centreY + 24.0f, area.getWidth(), 18.0f),
                    juce::Justification::centred, true);
    }
}

void PlaylistPanel::resized()
{
    auto area = getLocalBounds().reduced (panelPaddingX, panelPaddingY);
    auto header = area.removeFromTop (panelHeaderHeight);

    const auto toggleWidth = 86;
    showCountToggle.setBounds (header.removeFromRight (toggleWidth).withSizeKeepingCentre (toggleWidth, 22));

    area.removeFromTop (8);
    auto buttonsRow = area.removeFromBottom (32);
    area.removeFromBottom (8);
    listBounds = area;
    list.setBounds (area);

    removeButton.setBounds (buttonsRow.removeFromRight (32));
    buttonsRow.removeFromRight (8);
    folderButton.setBounds (buttonsRow.removeFromRight (32));
    buttonsRow.removeFromRight (6);
    addButton.setBounds (buttonsRow);
}

juce::File PlaylistPanel::getDialogStartDirectory() const
{
    // 优先定位到上次添加的音乐路径（文件夹本身，或文件所在目录）
    if (lastAddedPath.isNotEmpty())
    {
        const juce::File last (lastAddedPath);

        if (last.isDirectory())
            return last;

        if (last.getParentDirectory().isDirectory())
            return last.getParentDirectory();
    }

    if (currentFile != juce::File() && currentFile.getParentDirectory().isDirectory())
        return currentFile.getParentDirectory();

    return juce::File::getSpecialLocation (juce::File::userMusicDirectory);
}

void PlaylistPanel::saveState()
{
    PlaylistStore::State state;
    state.files.ensureStorageAllocated ((int) files.size());

    for (const auto& file : files)
        state.files.add (file.getFullPathName());

    state.currentFile = currentFile.getFullPathName();
    state.lastAddedPath = lastAddedPath;
    PlaylistStore::save (state);
}

juce::File PlaylistPanel::restoreLastState()
{
    PlaylistStore::State state;

    if (! PlaylistStore::load (state))
        return {};

    lastAddedPath = state.lastAddedPath;
    files.clear();
    selectedIndex = -1;
    currentFile = juce::File();

    for (const auto& path : state.files)
    {
        const juce::File file (path);

        if (PlaylistStore::isSupportedAudioFile (file) && file.existsAsFile() && ! isInPlaylist (file))
            files.push_back (file);
    }

    const juce::File savedCurrentFile (state.currentFile);

    if (savedCurrentFile != juce::File())
    {
        for (int i = 0; i < (int) files.size(); ++i)
        {
            if (files[(size_t) i] == savedCurrentFile)
            {
                selectedIndex = i;
                currentFile = files[(size_t) i];
                break;
            }
        }
    }

    list.updateContent();

    if (selectedIndex >= 0)
        list.selectRow (selectedIndex, true);

    list.repaint();
    repaint();
    return currentFile;
}

void PlaylistPanel::openAddDialog()
{
    fileChooser = std::make_unique<juce::FileChooser> ("添加音乐文件",
                                                       getDialogStartDirectory(),
                                                       PlaylistStore::getFileChooserWildcard());

    const auto flags = juce::FileBrowserComponent::openMode
                     | juce::FileBrowserComponent::canSelectFiles
                     | juce::FileBrowserComponent::canSelectMultipleItems;

    auto safeThis = juce::Component::SafePointer<PlaylistPanel> (this);

    fileChooser->launchAsync (flags, [safeThis] (const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;

        juce::StringArray paths;

        for (const auto& file : chooser.getResults())
            paths.add (file.getFullPathName());

        if (paths.isEmpty())
            return;

        safeThis->addFiles (paths, true);
    });
}

void PlaylistPanel::openAddFolderDialog()
{
    folderChooser = std::make_unique<juce::FileChooser> ("添加音乐文件夹", getDialogStartDirectory());

    const auto flags = juce::FileBrowserComponent::openMode
                     | juce::FileBrowserComponent::canSelectDirectories
                     | juce::FileBrowserComponent::canSelectMultipleItems;

    auto safeThis = juce::Component::SafePointer<PlaylistPanel> (this);

    folderChooser->launchAsync (flags, [safeThis] (const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;

        juce::StringArray paths;

        for (const auto& folder : chooser.getResults())
            if (folder.isDirectory())
                paths.add (folder.getFullPathName());

        if (paths.isEmpty())
            return;

        const auto added = safeThis->addFiles (paths, true);

        if (added == 0 && safeThis->onStatusMessage)
            safeThis->onStatusMessage ("所选文件夹中没有找到可添加的音频文件（或已全部在播放列表中）。");
    });
}

bool PlaylistPanel::isInPlaylist (const juce::File& file) const
{
    return std::find (files.begin(), files.end(), file) != files.end();
}

bool PlaylistPanel::appendFileIfNew (const juce::File& file)
{
    if (! file.existsAsFile() || ! PlaylistStore::isSupportedAudioFile (file))
        return false;

    if (isInPlaylist (file))
        return false;

    files.push_back (file);
    return true;
}

int PlaylistPanel::addFiles (const juce::StringArray& paths, bool loadFirst)
{
    const auto previousCount = (int) files.size();
    juce::String rememberedPath;

    for (const auto& path : paths)
    {
        const juce::File file (path);

        if (file.isDirectory())
        {
            if (rememberedPath.isEmpty())
                rememberedPath = file.getFullPathName();

            for (const auto& audioFile : PlaylistStore::scanFolderForAudioFiles (file))
                appendFileIfNew (audioFile);
        }
        else if (PlaylistStore::isSupportedAudioFile (file) && file.existsAsFile())
        {
            if (rememberedPath.isEmpty())
                rememberedPath = file.getFullPathName();

            appendFileIfNew (file);
        }
    }

    const auto added = (int) files.size() - previousCount;

    if (rememberedPath.isNotEmpty())
        lastAddedPath = rememberedPath;

    if (added == 0)
    {
        // 即使没有新增曲目，也记住这次选择的路径，下次打开对话框可直接定位
        if (rememberedPath.isNotEmpty())
            saveState();

        return 0;
    }

    list.updateContent();
    list.repaint();
    repaint();

    if (loadFirst)
        chooseFile (previousCount);   // chooseFile 内部会保存状态
    else
        saveState();

    return added;
}

void PlaylistPanel::removeSelected()
{
    if (! juce::isPositiveAndBelow (selectedIndex, (int) files.size()))
        return;

    const auto removedCurrent = files[(size_t) selectedIndex] == currentFile;

    files.erase (files.begin() + selectedIndex);
    selectedIndex = juce::jlimit (-1, (int) files.size() - 1, selectedIndex - 1);

    if (removedCurrent)
        currentFile = juce::File();

    if (selectedIndex >= 0)
        list.selectRow (selectedIndex, true);
    else
        list.deselectAllRows();

    list.updateContent();
    list.repaint();
    repaint();
    saveState();

    if (removedCurrent && onFileChosen)
        onFileChosen (juce::File());
}

void PlaylistPanel::chooseFile (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) files.size()))
        return;

    selectedIndex = index;
    currentFile = files[(size_t) index];
    list.selectRow (index, true);
    list.repaint();
    saveState();

    if (onFileChosen)
        onFileChosen (currentFile);
}

void PlaylistPanel::setCurrentFile (const juce::File& file)
{
    if (currentFile == file)
        return;

    currentFile = file;
    list.repaint();
    saveState();
}

bool PlaylistPanel::isInterestedInFileDrag (const juce::StringArray& filesToCheck)
{
    for (const auto& path : filesToCheck)
    {
        const juce::File file (path);

        if (file.isDirectory() || (PlaylistStore::isSupportedAudioFile (file) && file.existsAsFile()))
            return true;
    }

    return false;
}

void PlaylistPanel::filesDropped (const juce::StringArray& droppedFiles, int, int)
{
    if (addFiles (droppedFiles, true) == 0 && onStatusMessage)
        onStatusMessage ("拖入的文件 / 文件夹中没有可添加的新音乐。");
}

//==============================================================================
struct LayerListModel final : public juce::ListBoxModel
{
    explicit LayerListModel (LayerPanel& panel) : owner (panel) {}

    int getNumRows() override
    {
        return (int) owner.renderer.getLayers().size();
    }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        auto& layers = owner.renderer.getLayers();

        if (! juce::isPositiveAndBelow (row, (int) layers.size()))
            return;

        auto* layer = layers[(size_t) row].get();
        const auto visibleNow = layer->isVisible();

        paintRowBackground (g, width, height, selected, ui::accentViolet());

        const auto iconArea = juce::Rectangle<float> (15.0f, ((float) height - 13.0f) * 0.5f, 13.0f, 13.0f);
        g.setColour (visibleNow ? ui::accent() : ui::textMuted().withAlpha (0.75f));
        g.fillPath (createIconPath (visibleNow ? IconGlyph::eye : IconGlyph::eyeOff, iconArea));

        g.setColour (visibleNow ? (selected ? juce::Colours::white : ui::textPrimary()) : ui::textMuted());
        g.setFont (uiFont (12.5f, selected));
        g.drawText (layer->getEffectiveName(),
                    36, 0, juce::jmax (0, width - 104), height, juce::Justification::centredLeft, true);

        g.setColour (ui::textMuted().withAlpha (0.85f));
        g.setFont (uiFont (10.5f));
        g.drawText (isDanmakuTypeId (layer->getTypeId()) ? juce::String ("弹幕")
                                                         : LayerRegistry::getInstance().getDisplayName (layer->getTypeId()),
                    width - 74, 0, 64, height, juce::Justification::centredRight, true);
    }

    void selectedRowsChanged (int row) override
    {
        owner.selectedIndex = row;
        owner.refreshSettingsForSelection();
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
    {
        auto& layers = owner.renderer.getLayers();

        if (juce::isPositiveAndBelow (row, (int) layers.size()))
        {
            layers[(size_t) row]->setVisible (! layers[(size_t) row]->isVisible());
            owner.refresh();
            owner.notifyChanged();
        }
    }

    LayerPanel& owner;
};

//==============================================================================
class LayerSettingsComponent final : public juce::Component
{
public:
    LayerSettingsComponent()
    {
        title.setFont (uiFont (13.5f, true));
        title.setColour (juce::Label::textColourId, ui::textPrimary());
        addAndMakeVisible (title);

        showParamsToggle.setButtonText ("显示参数");
        showParamsToggle.setToggleState (true, juce::dontSendNotification);
        showParamsToggle.onStateChange = [this] { updateLayout(); };
        addAndMakeVisible (showParamsToggle);

        infoHint.setFont (uiFont (11.0f));
        infoHint.setColour (juce::Label::textColourId, ui::textMuted());
        infoHint.setJustificationType (juce::Justification::topLeft);
        infoHint.setVisible (false);
        addAndMakeVisible (infoHint);

        addAndMakeVisible (colourButton);
        colourButton.setCaption ("主色");
        colourButton.setTooltip ("图层主色，同时是颜色随机的起点");
        colourButton.onRequestColour = [this] { openColourSelector (false); };

        // 渐变开关
        gradientToggle.setButtonText ("启用双色渐变");
        gradientToggle.setTooltip ("按空间位置在主色与次色之间渐变");
        gradientToggle.onClick = [this]
        {
            if (layer != nullptr)
                layer->setGradientEnabled (gradientToggle.getToggleState());

            notifyChanged();
        };
        addAndMakeVisible (gradientToggle);

        // 次色按钮：双色渐变与颜色随机的第二端点，始终可编辑
        addAndMakeVisible (colour2Button);
        colour2Button.setCaption ("次色");
        colour2Button.setTooltip ("第二颜色，用于双色渐变与颜色随机的终点");
        colour2Button.onRequestColour = [this] { openColourSelector (true); };

        opacityLabel.setText ("不透明度", juce::dontSendNotification);
        opacityLabel.setFont (uiFont (12.0f));
        opacityLabel.setColour (juce::Label::textColourId, ui::textSecondary());
        addAndMakeVisible (opacityLabel);

        opacity.setSliderStyle (juce::Slider::LinearHorizontal);
        opacity.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
        opacity.setRange (0.0, 1.0, 0.01);
        opacity.onValueChange = [this]
        {
            if (layer != nullptr)
            {
                layer->setOpacity ((float) opacity.getValue());
                notifyChanged();
            }
        };
        addAndMakeVisible (opacity);

        blendLabel.setText ("混合模式", juce::dontSendNotification);
        blendLabel.setFont (uiFont (12.0f));
        blendLabel.setColour (juce::Label::textColourId, ui::textSecondary());
        addAndMakeVisible (blendLabel);

        blend.addItem ("正常", 1);
        blend.addItem ("叠加", 2);
        blend.addItem ("滤色", 3);
        blend.addItem ("正片叠底", 4);
        blend.onChange = [this]
        {
            if (layer != nullptr)
            {
                layer->setBlendMode (static_cast<BlendMode> (juce::jmax (0, blend.getSelectedId() - 1)));
                notifyChanged();
            }
        };
        addAndMakeVisible (blend);

        // 效果配置预设：按效果类型保存 / 选择已保存的参数配置
        configLabel.setText ("配置预设", juce::dontSendNotification);
        configLabel.setFont (uiFont (12.0f));
        configLabel.setColour (juce::Label::textColourId, ui::textSecondary());
        addAndMakeVisible (configLabel);

        configCombo.setTextWhenNothingSelected ("选择配置…");
        configCombo.setTextWhenNoChoicesAvailable ("（尚无配置）");
        configCombo.setTooltip ("选择该效果已保存的配置，套用到当前层");
        configCombo.onChange = [this] { onConfigChosen(); };
        addAndMakeVisible (configCombo);

        configSaveButton.setIconSize (15.0f);
        configSaveButton.setTooltip ("把当前参数保存为配置（同名覆盖）");
        configSaveButton.onClick = [this] { saveConfigWithDialog(); };
        addAndMakeVisible (configSaveButton);

        configDeleteButton.setIconSize (15.0f);
        configDeleteButton.setTooltip ("删除所选配置");
        configDeleteButton.setEnabled (false);
        configDeleteButton.onClick = [this] { deleteSelectedConfig(); };
        addAndMakeVisible (configDeleteButton);
    }

    void paint (juce::Graphics& g) override
    {
        if (layer != nullptr)
            return;

        const auto area = getLocalBounds().toFloat().reduced (12.0f, 8.0f).withTrimmedTop (28.0f);

        if (area.getHeight() < 60.0f)
            return;

        const auto chip = juce::Rectangle<float> (36.0f, 36.0f).withCentre ({ area.getCentreX(), area.getY() + 22.0f });
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillEllipse (chip);
        g.setColour (ui::textMuted());
        g.fillPath (createIconPath (IconGlyph::sparkle, chip.reduced (10.0f)));

        g.setFont (uiFont (11.5f));
        g.setColour (ui::textMuted());
        g.drawFittedText ("选择一个效果层\n即可调整颜色、不透明度与参数",
                          area.withTrimmedTop (48.0f).toNearestInt(), juce::Justification::centredTop, 2);
    }

    void setLayer (VisualizerLayer* newLayer)
    {
        layer = newLayer;
        clearParameters();
        currentParams.clear();

        if (layer == nullptr)
        {
            title.setText ("层设置", juce::dontSendNotification);
            showParamsToggle.setVisible (false);
            infoHint.setVisible (false);
            hasParams = true;
            setControlsVisible (false);
            refreshConfigList();
            resized();
            repaint();
            return;
        }

        currentParams = layer->getParameters();
        hasParams = ! currentParams.empty();
        showParamsToggle.setVisible (hasParams);
        infoHint.setVisible (! hasParams);

        if (! hasParams)
        {
            infoHint.setText (isDanmakuTypeId (layer->getTypeId())
                                  ? "弹幕规则请在「新建弹幕」中编辑并保存；这里可调整主色 / 次色（会覆盖弹幕配色）、不透明度与混合模式。"
                                  : "该效果没有可调参数，可调整颜色、不透明度与混合模式。",
                              juce::dontSendNotification);
        }

        setControlsVisible (true);
        title.setText ("层设置 · " + layer->getEffectiveName(), juce::dontSendNotification);
        colourButton.setSwatchColour (layer->getColour());
        colour2Button.setSwatchColour (layer->getColour2());
        gradientToggle.setToggleState (layer->isGradientEnabled(), juce::dontSendNotification);
        showParamsToggle.setToggleState (true, juce::dontSendNotification);
        paramsExpanded = true;
        opacity.setValue (layer->getOpacity(), juce::dontSendNotification);
        blend.setSelectedId (static_cast<int> (layer->getBlendMode()) + 1, juce::dontSendNotification);
        refreshConfigList();

        for (const auto& parameter : currentParams)
        {
            auto label = std::make_unique<juce::Label>();
            label->setText (parameter.name, juce::dontSendNotification);
            label->setFont (uiFont (12.0f));
            label->setColour (juce::Label::textColourId, ui::textSecondary());
            addAndMakeVisible (*label);
            paramLabels.push_back (std::move (label));

            const auto value = layer->getParam (parameter.id);

            if (parameter.kind == ParameterKind::choice)
            {
                auto combo = std::make_unique<juce::ComboBox>();
                const auto choiceCount = parameter.choices.size();

                for (int i = 0; i < choiceCount; ++i)
                    combo->addItem (parameter.choices[i], i + 1);

                combo->setSelectedId (juce::jlimit (0, juce::jmax (0, choiceCount - 1),
                                                    (int) std::round (value)) + 1,
                                      juce::dontSendNotification);
                auto* comboPtr = combo.get();
                combo->onChange = [this, comboPtr, parameter]
                {
                    if (layer != nullptr)
                    {
                        layer->setParam (parameter.id, (float) juce::jmax (0, comboPtr->getSelectedId() - 1));
                        notifyChanged();
                    }
                };
                addAndMakeVisible (*combo);
                paramControls.push_back (std::move (combo));
            }
            else if (parameter.kind == ParameterKind::range)
            {
                auto range = std::make_unique<RangeSliderControl>();
                range->configure (parameter.minValue, parameter.maxValue,
                                  value, layer->getParam (VisualizerLayer::maxParamId (parameter.id)),
                                  parameter.suffix);
                auto* rangePtr = range.get();
                range->onValueChanged = [this, rangePtr, parameter]
                {
                    if (layer != nullptr)
                    {
                        auto& slider = rangePtr->getSlider();
                        layer->setParam (parameter.id, (float) slider.getMinValue());
                        layer->setParam (VisualizerLayer::maxParamId (parameter.id), (float) slider.getMaxValue());
                        notifyChanged();
                    }
                };
                addAndMakeVisible (*range);
                paramControls.push_back (std::move (range));
            }
            else if (parameter.isBoolean)
            {
                auto toggle = std::make_unique<juce::ToggleButton>();
                toggle->setButtonText ("开启");
                toggle->setToggleState (value > 0.5f, juce::dontSendNotification);
                auto* togglePtr = toggle.get();
                toggle->onClick = [this, togglePtr, parameter]
                {
                    if (layer != nullptr)
                    {
                        layer->setParam (parameter.id, togglePtr->getToggleState() ? 1.0f : 0.0f);
                        notifyChanged();
                    }
                };
                addAndMakeVisible (*toggle);
                paramControls.push_back (std::move (toggle));
            }
            else
            {
                auto slider = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal,
                                                              juce::Slider::TextBoxRight);
                slider->setRange (parameter.minValue, parameter.maxValue, 0.01);
                slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
                slider->setValue (value, juce::dontSendNotification);
                auto* sliderPtr = slider.get();
                slider->onValueChange = [this, sliderPtr, parameter]
                {
                    if (layer != nullptr)
                    {
                        layer->setParam (parameter.id, (float) sliderPtr->getValue());
                        notifyChanged();
                    }
                };
                addAndMakeVisible (*slider);
                paramControls.push_back (std::move (slider));
            }
        }

        resized();
        repaint();
    }

    std::function<void()> onChange;
    std::function<void()> onLayoutChanged;

    int getPreferredHeight() const
    {
        // 与 resized() 的行距一致，供滚动视口计算内容高度
        int height = 22;

        if (layer == nullptr)
            return juce::jmax (height + 8, 112);

        height += 26 + 2 + 22 + 2 + 26 + 4 + 26 + 26;
        height += hasParams ? (26 + 4) : (46 + 6);
        height += 26 + 6;   // 配置预设行

        if (paramsExpanded)
            height += (int) paramLabels.size() * 26;

        return height + 8;
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (6, 4);
        title.setBounds (area.removeFromTop (22));

        if (layer == nullptr)
            return;

        if (hasParams)
        {
            showParamsToggle.setBounds (area.removeFromTop (26));
            area.removeFromTop (4);
        }
        else
        {
            infoHint.setBounds (area.removeFromTop (46));
            area.removeFromTop (6);
        }

        auto configRow = area.removeFromTop (26);
        configLabel.setBounds (configRow.removeFromLeft (66));
        configDeleteButton.setBounds (configRow.removeFromRight (26));
        configRow.removeFromRight (4);
        configSaveButton.setBounds (configRow.removeFromRight (26));
        configRow.removeFromRight (4);
        configCombo.setBounds (configRow);
        area.removeFromTop (6);

        colourButton.setBounds (area.removeFromTop (26));
        area.removeFromTop (2);

        gradientToggle.setBounds (area.removeFromTop (22));
        area.removeFromTop (2);

        colour2Button.setBounds (area.removeFromTop (26));
        area.removeFromTop (4);

        auto opacityRow = area.removeFromTop (26);
        opacityLabel.setBounds (opacityRow.removeFromLeft (66));
        opacity.setBounds (opacityRow);

        auto blendRow = area.removeFromTop (26);
        blendLabel.setBounds (blendRow.removeFromLeft (66));
        blend.setBounds (blendRow);

        for (size_t i = 0; i < paramLabels.size(); ++i)
        {
            const auto rowVisible = paramsExpanded;
            paramLabels[i]->setVisible (rowVisible);

            if (i < paramControls.size())
                paramControls[i]->setVisible (rowVisible);

            if (! rowVisible)
                continue;

            auto row = area.removeFromTop (26);
            paramLabels[i]->setBounds (row.removeFromLeft (66));

            if (i < paramControls.size())
                paramControls[i]->setBounds (row);
        }
    }

private:
    void notifyChanged()
    {
        colourButton.setSwatchColour (layer != nullptr ? layer->getColour() : colourButton.getSwatchColour());
        colour2Button.setSwatchColour (layer != nullptr ? layer->getColour2() : colour2Button.getSwatchColour());

        if (onChange != nullptr)
            onChange();
    }

    void applyColour (juce::Colour colour, bool isSecondary)
    {
        if (layer != nullptr)
        {
            if (isSecondary)
            {
                layer->setColour2 (colour);
                colour2Button.setSwatchColour (colour);
            }
            else
            {
                layer->setColour (colour);
                colourButton.setSwatchColour (colour);
            }
            notifyChanged();
        }
    }

    void openColourSelector (bool openSecondary)
    {
        auto& targetButton = openSecondary ? colour2Button : colourButton;
        auto box = std::make_unique<ColourSelectorBox> (targetButton.getSwatchColour());
        auto safeThis = juce::Component::SafePointer<LayerSettingsComponent> (this);
        auto secondary = openSecondary;

        box->onChange = [safeThis, secondary] (juce::Colour colour)
        {
            if (safeThis != nullptr)
                safeThis->applyColour (colour, secondary);
        };

        juce::CallOutBox::launchAsynchronously (std::move (box),
                                                targetButton.getScreenBounds(),
                                                nullptr);
    }

    void clearParameters()
    {
        paramLabels.clear();
        paramControls.clear();
    }

    void setControlsVisible (bool shouldBeVisible)
    {
        configLabel.setVisible (shouldBeVisible);
        configCombo.setVisible (shouldBeVisible);
        configSaveButton.setVisible (shouldBeVisible);
        configDeleteButton.setVisible (shouldBeVisible);
        colourButton.setVisible (shouldBeVisible);
        gradientToggle.setVisible (shouldBeVisible);
        colour2Button.setVisible (shouldBeVisible);
        opacityLabel.setVisible (shouldBeVisible);
        opacity.setVisible (shouldBeVisible);
        blendLabel.setVisible (shouldBeVisible);
        blend.setVisible (shouldBeVisible);
    }

    /** 重新读取当前效果类型已保存的配置列表（不触发套用回调）。 */
    void refreshConfigList()
    {
        updatingConfigUi = true;
        configCombo.clear (juce::dontSendNotification);

        if (layer != nullptr)
        {
            for (const auto& name : EffectPresetStore::listConfigs (layer->getTypeId()))
                configCombo.addItem (name, configCombo.getNumItems() + 1);
        }

        configCombo.setSelectedId (0, juce::dontSendNotification);
        updatingConfigUi = false;
        configDeleteButton.setEnabled (false);
    }

    void selectConfigByName (const juce::String& name)
    {
        for (int i = 0; i < configCombo.getNumItems(); ++i)
        {
            if (configCombo.getItemText (i) == name)
            {
                updatingConfigUi = true;
                configCombo.setSelectedItemIndex (i, juce::dontSendNotification);
                updatingConfigUi = false;
                configDeleteButton.setEnabled (true);
                break;
            }
        }
    }

    /** 把图层当前的颜色 / 渐变 / 不透明度 / 混合模式 / 参数同步回控件（不触发回调）。 */
    void refreshControlsFromLayer()
    {
        if (layer == nullptr)
            return;

        colourButton.setSwatchColour (layer->getColour());
        colour2Button.setSwatchColour (layer->getColour2());
        gradientToggle.setToggleState (layer->isGradientEnabled(), juce::dontSendNotification);
        opacity.setValue (layer->getOpacity(), juce::dontSendNotification);
        blend.setSelectedId (static_cast<int> (layer->getBlendMode()) + 1, juce::dontSendNotification);

        for (size_t i = 0; i < currentParams.size() && i < paramControls.size(); ++i)
        {
            const auto& parameter = currentParams[i];
            const auto value = layer->getParam (parameter.id);

            if (parameter.kind == ParameterKind::choice)
            {
                if (auto* combo = dynamic_cast<juce::ComboBox*> (paramControls[i].get()))
                {
                    const auto choiceCount = parameter.choices.size();
                    combo->setSelectedId (juce::jlimit (0, juce::jmax (0, choiceCount - 1),
                                                        (int) std::round (value)) + 1,
                                          juce::dontSendNotification);
                }
            }
            else if (parameter.kind == ParameterKind::range)
            {
                if (auto* range = dynamic_cast<RangeSliderControl*> (paramControls[i].get()))
                    range->configure (parameter.minValue, parameter.maxValue, value,
                                      layer->getParam (VisualizerLayer::maxParamId (parameter.id)),
                                      parameter.suffix);
            }
            else if (parameter.isBoolean)
            {
                if (auto* toggle = dynamic_cast<juce::ToggleButton*> (paramControls[i].get()))
                    toggle->setToggleState (value > 0.5f, juce::dontSendNotification);
            }
            else if (auto* slider = dynamic_cast<juce::Slider*> (paramControls[i].get()))
            {
                slider->setValue (value, juce::dontSendNotification);
            }
        }
    }

    void onConfigChosen()
    {
        if (updatingConfigUi)
            return;

        const auto selectedId = configCombo.getSelectedId();
        configDeleteButton.setEnabled (selectedId > 0);

        if (selectedId <= 0 || layer == nullptr)
            return;

        if (EffectPresetStore::applyConfig (layer->getTypeId(), configCombo.getText(), *layer))
        {
            refreshControlsFromLayer();
            notifyChanged();
        }
    }

    void saveConfigWithDialog()
    {
        if (layer == nullptr)
            return;

        const auto typeId = layer->getTypeId();
        const auto layerName = layer->getEffectiveName();
        auto suggested = configCombo.getSelectedId() > 0 ? configCombo.getText() : juce::String();

        if (suggested.isEmpty())
        {
            const auto existing = EffectPresetStore::listConfigs (typeId);
            int suffix = 1;

            do
            {
                suggested = "配置 " + juce::String (suffix++);
            }
            while (existing.contains (suggested));
        }

        juce::Component::SafePointer<LayerSettingsComponent> safeThis (this);
        juce::AlertWindow nameWindow ("保存效果配置",
                                      "把「" + layerName + "」的当前设置保存为配置（同名将覆盖）：",
                                      juce::AlertWindow::NoIcon, this);
        nameWindow.addTextEditor ("name", suggested);
        nameWindow.addButton ("保存", 1, juce::KeyPress (juce::KeyPress::returnKey));
        nameWindow.addButton ("取消", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        if (nameWindow.runModalLoop() != 1 || safeThis == nullptr)
            return;

        const auto name = nameWindow.getTextEditorContents ("name").trim();

        if (name.isEmpty() || safeThis->layer == nullptr)
            return;

        const auto selectedName = configCombo.getSelectedId() > 0 ? configCombo.getText() : juce::String();

        if (name != selectedName && EffectPresetStore::listConfigs (safeThis->layer->getTypeId()).contains (name))
        {
            const bool confirmed = juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon,
                                                                       "覆盖已有配置",
                                                                       "该效果已存在同名配置「" + name + "」，是否覆盖？",
                                                                       "覆盖", "取消", safeThis.getComponent());
            if (! confirmed || safeThis == nullptr)
                return;
        }

        if (safeThis->layer == nullptr)
            return;

        if (EffectPresetStore::saveConfig (safeThis->layer->getTypeId(), name, *safeThis->layer))
        {
            refreshConfigList();
            selectConfigByName (name);
        }
    }

    void deleteSelectedConfig()
    {
        if (layer == nullptr || configCombo.getSelectedId() <= 0)
            return;

        const auto typeId = layer->getTypeId();
        const auto name = configCombo.getText();
        const auto layerName = layer->getEffectiveName();
        juce::Component::SafePointer<LayerSettingsComponent> safeThis (this);

        const bool confirmed = juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon,
                                                                   "删除配置",
                                                                   "确定删除「" + layerName + "」的配置「" + name + "」吗？",
                                                                   "删除", "取消", this);

        if (! confirmed || safeThis == nullptr)
            return;

        if (EffectPresetStore::deleteConfig (typeId, name))
            refreshConfigList();
    }

    void updateLayout()
    {
        if (layer == nullptr)
            return;

        paramsExpanded = showParamsToggle.getToggleState();
        resized();
        repaint();

        if (onLayoutChanged != nullptr)
            onLayoutChanged();
    }

    VisualizerLayer* layer = nullptr;
    bool hasParams = true;
    juce::Label title;
    juce::ToggleButton showParamsToggle;
    juce::Label infoHint;
    juce::Label configLabel;
    juce::ComboBox configCombo;
    IconButton configSaveButton { "保存配置", IconGlyph::save };
    IconButton configDeleteButton { "删除配置", IconGlyph::trash, IconButton::Style::ghost };
    ColourSwatchButton colourButton;
    juce::ToggleButton gradientToggle;
    ColourSwatchButton colour2Button;
    juce::Label opacityLabel;
    juce::Slider opacity;
    juce::Label blendLabel;
    juce::ComboBox blend;
    std::vector<LayerParameter> currentParams;
    std::vector<std::unique_ptr<juce::Label>> paramLabels;
    std::vector<std::unique_ptr<juce::Component>> paramControls;
    bool paramsExpanded = true;
    bool updatingConfigUi = false;
};

void LayerPanel::refreshSettingsForSelection()
{
    if (settings != nullptr)
    {
        settings->setLayer (getSelectedLayer());
        updateSettingsViewportSize();
        settingsViewport.setViewPosition (0, 0);
    }
}

void LayerPanel::updateSettingsViewportSize()
{
    if (settings == nullptr)
        return;

    const auto width = juce::jmax (0, settingsViewport.getMaximumVisibleWidth());
    const auto height = juce::jmax (settingsViewport.getMaximumVisibleHeight(),
                                    settings->getPreferredHeight());
    settings->setSize (width, height);
}

//==============================================================================
LayerPanel::LayerPanel (VisualizerRenderer& rendererToUse, std::function<void()> onChangedCallback)
    : renderer (rendererToUse), onChanged (std::move (onChangedCallback))
{
    model = std::make_unique<LayerListModel> (*this);
    list.setModel (model.get());
    list.setRowHeight (listRowHeight);
    list.setMultipleSelectionEnabled (false);
    list.setOutlineThickness (0);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (list);

    for (auto* button : { &addButton, &danmakuButton, &removeButton, &upButton, &downButton, &visibleButton })
        addAndMakeVisible (*button);

    addButton.onClick = [this] { addEffect(); };
    danmakuButton.onClick = [this] { openDanmakuDialog(); };
    removeButton.onClick = [this] { removeSelected(); };
    upButton.onClick = [this] { moveSelected (-1); };
    downButton.onClick = [this] { moveSelected (1); };
    visibleButton.onClick = [this] { toggleSelectedVisibility(); };

    addButton.setLabelText ("添加效果");
    addButton.setIconSize (17.0f);
    addButton.setLabelFontHeight (12.5f);
    addButton.setTooltip ("添加效果层");
    danmakuButton.setLabelText ("新建弹幕");
    danmakuButton.setIconSize (17.0f);
    danmakuButton.setLabelFontHeight (12.5f);
    danmakuButton.setTooltip ("设计并保存自定义弹幕规则");
    removeButton.setIconSize (17.0f);
    removeButton.setTooltip ("删除选中层");
    upButton.setIconSize (17.0f);
    upButton.setTooltip ("上移一层");
    downButton.setIconSize (17.0f);
    downButton.setTooltip ("下移一层");
    visibleButton.setIconSize (17.0f);
    visibleButton.setTooltip ("显示 / 隐藏选中层");

    settings = std::make_unique<LayerSettingsComponent>();
    settings->onChange = [this]
    {
        if (list.getListBoxModel() != nullptr)
            list.repaint();

        notifyChanged();
    };

    // 参数展开/收起会改变内容高度，需要同步滚动视口
    settings->onLayoutChanged = [this] { updateSettingsViewportSize(); };

    // 设置区域放进滚动视口：参数较多的效果层也能完整编辑
    settingsViewport.setViewedComponent (settings.get(), false);
    settingsViewport.setScrollBarsShown (true, false);
    settingsViewport.setScrollBarThickness (8);
    addAndMakeVisible (settingsViewport);
}

LayerPanel::~LayerPanel()
{
    list.setModel (nullptr);
}

void LayerPanel::paint (juce::Graphics& g)
{
    ui::drawCard (g, getLocalBounds().toFloat().reduced (0.5f), 14.0f);

    paintPanelHeader (g, getLocalBounds(), "效果层", (int) renderer.getLayers().size(), "层",
                      IconGlyph::sparkle, ui::accentViolet());

    const auto listArea = juce::Rectangle<int> (panelPaddingX, panelPaddingY + panelHeaderHeight + 8,
                                                juce::jmax (0, getWidth() - panelPaddingX * 2),
                                                computeLayerListHeight (getLocalBounds()));
    ui::drawInset (g, listArea.toFloat(), 10.0f);

    if (renderer.getLayers().empty())
    {
        const auto area = listArea.toFloat().reduced (16.0f, 0.0f);
        const auto centreY = area.getCentreY();
        const auto chip = juce::Rectangle<float> (32.0f, 32.0f).withCentre ({ area.getCentreX(), centreY - 14.0f });

        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillEllipse (chip);
        g.setColour (ui::textMuted());
        g.fillPath (createIconPath (IconGlyph::sparkle, chip.reduced (9.0f)));

        g.setColour (ui::textSecondary());
        g.setFont (uiFont (12.0f, true));
        g.drawText ("还没有效果层",
                    juce::Rectangle<float> (area.getX(), centreY + 7.0f, area.getWidth(), 18.0f),
                    juce::Justification::centred, false);

        g.setColour (ui::textMuted());
        g.setFont (uiFont (10.5f));
        g.drawText ("点击下方「添加效果」开始组合画面",
                    juce::Rectangle<float> (area.getX(), centreY + 25.0f, area.getWidth(), 16.0f),
                    juce::Justification::centred, true);
    }
}

void LayerPanel::resized()
{
    auto area = getLocalBounds().reduced (panelPaddingX, panelPaddingY);
    area.removeFromTop (panelHeaderHeight + 8);   // 头部由 paint() 绘制

    const auto listHeight = computeLayerListHeight (getLocalBounds());
    listBounds = area.removeFromTop (listHeight);
    list.setBounds (listBounds);
    area.removeFromTop (8);

    auto actionRow = area.removeFromTop (32);
    const auto gap = 8;
    const auto halfWidth = (actionRow.getWidth() - gap) / 2;
    addButton.setBounds (actionRow.removeFromLeft (halfWidth));
    actionRow.removeFromLeft (gap);
    danmakuButton.setBounds (actionRow);
    area.removeFromTop (6);

    auto iconRow = area.removeFromTop (32);
    const auto iconWidth = 32;
    const auto iconGap = 6;

    removeButton.setBounds (iconRow.removeFromRight (iconWidth));
    iconRow.removeFromRight (iconGap);
    downButton.setBounds (iconRow.removeFromRight (iconWidth));
    iconRow.removeFromRight (iconGap);
    upButton.setBounds (iconRow.removeFromRight (iconWidth));
    iconRow.removeFromRight (iconGap);
    visibleButton.setBounds (iconRow.removeFromRight (iconWidth));

    area.removeFromTop (10);

    settingsViewport.setBounds (area);
    updateSettingsViewportSize();

    // 布局完成后强制刷新列表内容，避免首次 resized 前 updateContent 导致行不绘制
    list.updateContent();
    list.repaint();
}

void LayerPanel::refresh()
{
    auto& layers = renderer.getLayers();

    if (layers.empty())
        selectedIndex = -1;
    else
        selectedIndex = juce::jlimit (0, (int) layers.size() - 1, selectedIndex);

    // 无论是否有图层都同步列表内容：空列表时清空残留行
    list.updateContent();

    if (! layers.empty() && selectedIndex >= 0)
        list.selectRow (selectedIndex, true);
    else
        list.deselectAllRows();

    list.repaint();

    if (settings != nullptr)
    {
        settings->setLayer (getSelectedLayer());
        updateSettingsViewportSize();
    }

    // 同步「显隐」按钮的图标与开关状态
    if (auto* layer = getSelectedLayer())
    {
        const auto layerVisible = layer->isVisible();
        visibleButton.setGlyph (layerVisible ? IconGlyph::eye : IconGlyph::eyeOff);
        visibleButton.setToggleState (layerVisible, juce::dontSendNotification);
    }
    else
    {
        visibleButton.setGlyph (IconGlyph::eye);
        visibleButton.setToggleState (false, juce::dontSendNotification);
    }

    repaint();
}

void LayerPanel::selectLayer (int index)
{
    auto& layers = renderer.getLayers();

    if (! juce::isPositiveAndBelow (index, (int) layers.size()))
        return;

    selectedIndex = index;
    list.selectRow (index, true);

    if (settings != nullptr)
        settings->setLayer (getSelectedLayer());
}

std::unique_ptr<juce::Component> createEffectGallery (VisualizerRenderer& renderer,
                                                      std::function<void (int selectedIndex)> onLayersChanged)
{
    // 画廊式内容：内置效果与自定义弹幕分区显示，点击卡片即添加，再次点击取消
    auto& registry = LayerRegistry::getInstance();
    const auto builtinIds = registry.getBuiltinTypeIds();
    const auto& patterns = DanmakuStore::getInstance().getPatterns();

    auto content = std::make_unique<juce::Component>();

    const int columns = 3;
    const int gap = 12;
    const int cardW = (720 - 40 - gap * (columns - 1)) / columns;
    const int cardH = 78;
    const int padX = 20;
    const int placeholderHeight = 62;

    auto rowsFor = [columns] (int count) { return count <= 0 ? 0 : (count + columns - 1) / columns; };
    auto gridHeight = [&] (int rows) { return rows <= 0 ? 0 : rows * (cardH + gap) - gap; };

    const int builtinRows = rowsFor (builtinIds.size());
    const int customRows = rowsFor ((int) patterns.size());

    int contentHeight = 16 + 30 + 10;                       // 标题
    contentHeight += 22 + 8;                                // 「内置效果」分区头
    contentHeight += gridHeight (builtinRows) + 18;
    contentHeight += 22 + 8;                                // 「自定义弹幕」分区头
    contentHeight += customRows == 0 ? placeholderHeight : gridHeight (customRows);
    contentHeight += 18;
    content->setSize (720, contentHeight);

    // 标题
    auto* title = new juce::Label ("title", "选择可视化效果（再次点击可取消）");
    title->setFont (uiFont (15.5f, true));
    title->setColour (juce::Label::textColourId, ui::textPrimary());
    title->setJustificationType (juce::Justification::centredLeft);
    content->addAndMakeVisible (title);
    title->setBounds (padX, 16, 680, 30);

    auto addCaption = [&content] (const juce::String& text, juce::Rectangle<int> bounds,
                                  juce::Colour colour, float fontHeight, bool bold,
                                  juce::Justification justification)
    {
        auto* label = new juce::Label();
        label->setText (text, juce::dontSendNotification);
        label->setFont (uiFont (fontHeight, bold));
        label->setColour (juce::Label::textColourId, colour);
        label->setJustificationType (justification);
        content->addAndMakeVisible (label);
        label->setBounds (bounds);
    };

    auto addCard = [&] (const juce::String& typeId, const juce::String& displayName,
                        juce::Colour baseFill, juce::Colour onFill,
                        juce::Colour textOff, juce::Colour textOn,
                        int index, int gridTop)
    {
        auto* card = new juce::TextButton (displayName, displayName);
        card->setColour (juce::TextButton::buttonColourId, baseFill);
        card->setColour (juce::TextButton::buttonOnColourId, onFill);
        card->setColour (juce::TextButton::textColourOffId, textOff);
        card->setColour (juce::TextButton::textColourOnId, textOn);
        card->setClickingTogglesState (false);

        // 已存在的同类效果，卡片进入"已选中"状态
        bool installed = false;

        for (const auto& layer : renderer.getLayers())
            if (layer != nullptr && layer->getTypeId() == typeId)
                installed = true;

        card->setToggleState (installed, juce::dontSendNotification);
        card->setButtonText ((installed ? "已添加 · " : "") + displayName);

        content->addAndMakeVisible (card);

        const int col = index % columns;
        const int row = index / columns;
        const int cardX = padX + col * (cardW + gap);
        const int cardY = gridTop + row * (cardH + gap);

        // 该效果有已保存的配置时，卡片下方显示配置下拉框：
        // 未添加时选配置即按配置添加；已添加时切换配置即套用（选「默认参数」恢复默认）
        const auto savedConfigs = EffectPresetStore::listConfigs (typeId);
        juce::Component::SafePointer<juce::ComboBox> safeCombo;

        if (savedConfigs.isEmpty())
        {
            card->setBounds (cardX, cardY, cardW, cardH);
        }
        else
        {
            card->setBounds (cardX, cardY, cardW, cardH - 30);

            auto* configCombo = new juce::ComboBox();
            configCombo->setTextWhenNothingSelected ("默认参数");
            configCombo->addItem ("默认参数", 1);

            for (int c = 0; c < savedConfigs.size(); ++c)
                configCombo->addItem (savedConfigs[c], c + 2);

            configCombo->setSelectedId (1, juce::dontSendNotification);
            configCombo->setTooltip ("选择已保存的效果配置，添加 / 套用到该效果（「默认参数」恢复默认）");
            content->addAndMakeVisible (configCombo);
            configCombo->setBounds (cardX, cardY + cardH - 24, cardW, 24);
            safeCombo = configCombo;
        }

        juce::Component::SafePointer<juce::Button> safeCard (card);

        card->onClick = [&renderer, safeCard, safeCombo, typeId, displayName, onLayersChanged]
        {
            auto& layers = renderer.getLayers();
            int existingIndex = -1;

            for (int idx = 0; idx < (int) layers.size(); ++idx)
                if (layers[(size_t) idx] != nullptr && layers[(size_t) idx]->getTypeId() == typeId)
                {
                    existingIndex = idx;
                    break;
                }

            bool installed;
            int newSelection;

            if (existingIndex >= 0)
            {
                // 第二次点击同一效果：取消（移除该效果）
                renderer.removeLayer (existingIndex);
                newSelection = juce::jmin (existingIndex, (int) renderer.getLayers().size() - 1);
                installed = false;
            }
            else
            {
                // 第一次点击：添加效果（下拉框选中了已保存配置时先套用该配置）
                if (auto layer = LayerRegistry::getInstance().create (typeId))
                {
                    if (safeCombo != nullptr && safeCombo->getSelectedId() > 1)
                        EffectPresetStore::applyConfig (typeId, safeCombo->getText(), *layer);

                    renderer.addLayer (std::move (layer));
                }

                newSelection = (int) renderer.getLayers().size() - 1;
                installed = true;
            }

            if (safeCard != nullptr)
            {
                safeCard->setToggleState (installed, juce::dontSendNotification);
                safeCard->setButtonText ((installed ? "已添加 · " : "") + displayName);
            }

            if (onLayersChanged != nullptr)
                onLayersChanged (newSelection);
        };

        if (safeCombo != nullptr)
        {
            safeCombo->onChange = [&renderer, safeCard, safeCombo, typeId, displayName, onLayersChanged]
            {
                if (safeCombo == nullptr)
                    return;

                const auto useConfig = safeCombo->getSelectedId() > 1;
                const auto configName = safeCombo->getText();

                auto& layers = renderer.getLayers();
                int existingIndex = -1;

                for (int idx = 0; idx < (int) layers.size(); ++idx)
                    if (layers[(size_t) idx] != nullptr && layers[(size_t) idx]->getTypeId() == typeId)
                    {
                        existingIndex = idx;
                        break;
                    }

                int newSelection;

                if (existingIndex >= 0)
                {
                    // 效果已添加：直接把所选配置套用到该层
                    auto& existing = *layers[(size_t) existingIndex];
                    newSelection = existingIndex;

                    if (useConfig)
                    {
                        EffectPresetStore::applyConfig (typeId, configName, existing);
                    }
                    else if (auto defaults = LayerRegistry::getInstance().create (typeId))
                    {
                        // 选「默认参数」：恢复默认参数与配色，保留自定义名称与显隐状态
                        const auto keepName = existing.getCustomName();
                        const auto keepVisible = existing.isVisible();
                        existing.copySettingsFrom (*defaults);
                        existing.setCustomName (keepName);
                        existing.setVisible (keepVisible);
                    }
                }
                else
                {
                    // 还没添加：按所选配置直接添加该效果（选「默认参数」时仅保留选择，点击卡片再添加）
                    if (! useConfig)
                        return;

                    if (auto layer = LayerRegistry::getInstance().create (typeId))
                    {
                        EffectPresetStore::applyConfig (typeId, configName, *layer);
                        renderer.addLayer (std::move (layer));
                    }

                    newSelection = (int) renderer.getLayers().size() - 1;

                    if (safeCard != nullptr)
                    {
                        safeCard->setToggleState (true, juce::dontSendNotification);
                        safeCard->setButtonText ("已添加 · " + displayName);
                    }
                }

                if (onLayersChanged != nullptr)
                    onLayersChanged (newSelection);
            };
        }
    };

    int y = 16 + 30 + 10;

    // —— 内置效果 ——
    addCaption ("内置效果", { padX, y, 300, 22 }, ui::textSecondary(), 13.0f, true, juce::Justification::centredLeft);
    addCaption (juce::String (builtinIds.size()) + " 个", { 720 - padX - 200, y, 200, 22 },
                ui::textMuted(), 11.5f, false, juce::Justification::centredRight);
    y += 22 + 8;

    for (int i = 0; i < builtinIds.size(); ++i)
        addCard (builtinIds[i], registry.getDisplayName (builtinIds[i]),
                 juce::Colour (0xff0f1829), juce::Colour (0xff1c3a56),
                 ui::textPrimary(), juce::Colour (0xff8eeaf4),
                 i, y);

    y += gridHeight (builtinRows) + 18;

    // —— 自定义弹幕 ——
    addCaption ("自定义弹幕", { padX, y, 300, 22 }, ui::textSecondary(), 13.0f, true, juce::Justification::centredLeft);
    addCaption ("由「新建弹幕」创建 · 点击添加 / 取消", { 720 - padX - 320, y, 320, 22 },
                ui::textMuted(), 11.5f, false, juce::Justification::centredRight);
    y += 22 + 8;

    if (patterns.empty())
    {
        auto* empty = new juce::Label ({}, "还没有自定义弹幕，点击左侧「新建弹幕」设计并保存，保存后会出现在这里。");
        empty->setFont (uiFont (12.0f));
        empty->setColour (juce::Label::textColourId, ui::textMuted());
        empty->setColour (juce::Label::backgroundColourId, juce::Colour (0xff0d1626));
        empty->setJustificationType (juce::Justification::centred);
        content->addAndMakeVisible (empty);
        empty->setBounds (padX, y, 720 - padX * 2, placeholderHeight);
    }
    else
    {
        for (int i = 0; i < (int) patterns.size(); ++i)
        {
            const auto& pattern = patterns[(size_t) i];
            const auto accent = pattern.colour;

            addCard (danmakuTypeIdFor (pattern.id), pattern.name,
                     juce::Colour (0xff0f1829).interpolatedWith (accent, 0.18f),
                     juce::Colour (0xff1c3a56).interpolatedWith (accent, 0.38f),
                     accent.interpolatedWith (juce::Colours::white, 0.58f),
                     accent.interpolatedWith (juce::Colours::white, 0.22f),
                     i, y);
        }
    }

    return content;
}

void LayerPanel::addEffect()
{
    auto safeThis = juce::Component::SafePointer<LayerPanel> (this);
    auto content = createEffectGallery (renderer, [safeThis] (int newSelection)
    {
        if (safeThis == nullptr)
            return;

        safeThis->selectedIndex = newSelection;
        safeThis->refresh();
        safeThis->notifyChanged();
    });

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (content.release());
    options.dialogTitle = "添加效果";
    options.dialogBackgroundColour = juce::Colour (0xff0c1423);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}

void LayerPanel::openDanmakuDialog()
{
    auto* editor = new DanmakuEditorComponent();
    auto safeThis = juce::Component::SafePointer<LayerPanel> (this);

    // 保存 / 删除后刷新面板与画布（预设与画廊在打开时读取最新存储）
    editor->onPatternsChanged = [safeThis]
    {
        if (safeThis != nullptr)
        {
            safeThis->repaint();
            safeThis->notifyChanged();
        }
    };

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (editor);
    options.dialogTitle = "弹幕工坊 · 新建弹幕";
    options.dialogBackgroundColour = juce::Colour (0xff070b13);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}

void LayerPanel::removeSelected()
{
    if (! juce::isPositiveAndBelow (selectedIndex, (int) renderer.getLayers().size()))
        return;

    renderer.removeLayer (selectedIndex);
    selectedIndex = juce::jmin (selectedIndex, (int) renderer.getLayers().size() - 1);
    refresh();
    notifyChanged();
}

void LayerPanel::moveSelected (int delta)
{
    const auto target = selectedIndex + delta;

    if (! juce::isPositiveAndBelow (selectedIndex, (int) renderer.getLayers().size())
        || ! juce::isPositiveAndBelow (target, (int) renderer.getLayers().size()))
        return;

    renderer.moveLayer (selectedIndex, target);
    selectedIndex = target;
    refresh();
    notifyChanged();
}

void LayerPanel::toggleSelectedVisibility()
{
    if (auto* layer = getSelectedLayer())
    {
        layer->setVisible (! layer->isVisible());
        refresh();
        notifyChanged();
    }
}

void LayerPanel::notifyChanged()
{
    if (onChanged != nullptr)
        onChanged();
}

int LayerPanel::getSelectedIndex() const
{
    return juce::isPositiveAndBelow (selectedIndex, (int) renderer.getLayers().size())
             ? selectedIndex : -1;
}

VisualizerLayer* LayerPanel::getSelectedLayer() const
{
    auto& layers = renderer.getLayers();
    const auto index = getSelectedIndex();
    return index >= 0 ? layers[(size_t) index].get() : nullptr;
}

} // namespace ms
