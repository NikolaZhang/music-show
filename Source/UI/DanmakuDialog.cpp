#include "DanmakuDialog.h"
#include "AppLookAndFeel.h"
#include "../Core/DanmakuStore.h"
#include <cmath>

namespace ms
{

namespace
{

/** 参数分类页签（胶囊按钮）。 */
class GroupPillButton final : public juce::Button
{
public:
    explicit GroupPillButton (const juce::String& text)
        : juce::Button (text), title (text)
    {
        setClickingTogglesState (false);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    int getPreferredWidth() const
    {
        return juce::roundToInt (juce::GlyphArrangement::getStringWidth (uiFont (12.5f, true), title)) + 30;
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
        const auto radius = bounds.getHeight() * 0.5f;
        const auto toggled = getToggleState();

        if (toggled)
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
            g.setColour (down ? juce::Colour (0xff101c30) : (highlighted ? juce::Colour (0xff142036) : juce::Colour (0xff0d1626)));
            g.fillRoundedRectangle (bounds, radius);
            g.setColour (highlighted ? juce::Colour (0xff3d6d8f) : juce::Colour (0xff263550));
            g.drawRoundedRectangle (bounds, radius, 1.0f);
        }

        g.setColour (toggled ? juce::Colour (0xffeffdff) : (highlighted ? juce::Colours::white : ui::textSecondary()));
        g.setFont (uiFont (12.5f, toggled));
        g.drawText (title, bounds, juce::Justification::centred, false);
    }

private:
    juce::String title;
};

constexpr int editorPad = 16;

} // namespace

//==============================================================================
struct DanmakuSavedListModel final : public juce::ListBoxModel
{
    explicit DanmakuSavedListModel (DanmakuEditorComponent& editor) : owner (editor) {}

    int getNumRows() override
    {
        return (int) DanmakuStore::getInstance().getPatterns().size();
    }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        const auto& patterns = DanmakuStore::getInstance().getPatterns();

        if (! juce::isPositiveAndBelow (row, (int) patterns.size()))
            return;

        const auto& pattern = patterns[(size_t) row];
        const bool editing = pattern.id == owner.getEditingId();

        if (selected || editing)
        {
            g.setColour (ui::selectionFill().withAlpha (selected ? 1.0f : 0.5f));
            g.fillRoundedRectangle (4.0f, 2.0f, (float) width - 8.0f, (float) height - 4.0f, 8.0f);

            if (selected)
            {
                g.setColour (ui::accent());
                g.fillRoundedRectangle (7.0f, (float) height * 0.5f - 7.0f, 2.5f, 14.0f, 1.25f);
            }
        }

        const auto dot = juce::Rectangle<float> (15.0f, ((float) height - 11.0f) * 0.5f, 11.0f, 11.0f);
        g.setGradientFill (juce::ColourGradient (pattern.colour, dot.getX(), dot.getY(),
                                                 pattern.colour2, dot.getRight(), dot.getBottom(), false));
        g.fillEllipse (dot);
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.drawEllipse (dot.reduced (0.5f), 1.0f);

        const int textRight = editing ? 52 : 10;
        g.setColour (selected ? juce::Colours::white : ui::textPrimary());
        g.setFont (uiFont (12.5f, selected || editing));
        g.drawText (pattern.name, 34, 0, juce::jmax (0, width - 34 - textRight), height,
                    juce::Justification::centredLeft, true);

        if (editing)
        {
            g.setColour (ui::accent().withAlpha (0.9f));
            g.setFont (uiFont (10.0f));
            g.drawText ("编辑中", width - 48, 0, 40, height, juce::Justification::centredRight, false);
        }
    }

    void selectedRowsChanged (int row) override
    {
        owner.onSavedRowSelected (row);
    }

    DanmakuEditorComponent& owner;
};

//==============================================================================
DanmakuPreviewComponent::DanmakuPreviewComponent()
{
    lastTickMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

DanmakuPreviewComponent::~DanmakuPreviewComponent()
{
    stopTimer();
}

void DanmakuPreviewComponent::setPattern (const DanmakuPattern& pattern)
{
    engine.setPattern (pattern);
    palette.primary = pattern.colour;
    palette.secondary = pattern.colour2;
    palette.gradient = pattern.getBool ("gradient");
    repaint();
}

void DanmakuPreviewComponent::setSimulateBeat (bool shouldSimulate)
{
    simulateBeat = shouldSimulate;
}

void DanmakuPreviewComponent::setPlaying (bool shouldPlay)
{
    playing = shouldPlay;
    lastTickMs = juce::Time::getMillisecondCounterHiRes();
    repaint();
}

void DanmakuPreviewComponent::restart()
{
    engine.reset();
    previewTime = 0.0;
    lastTickMs = juce::Time::getMillisecondCounterHiRes();

    // 预演 0.75 秒，让暂停与首帧也能看到成形的弹幕
    const int w = getWidth() > 0 ? getWidth() : preferredWidth;
    const int h = getHeight() > 0 ? getHeight() : preferredHeight;
    AnalysisFrame frame;

    for (int i = 0; i < 45; ++i)
    {
        const float dt = 1.0f / 60.0f;
        previewTime += dt;
        makeBeatFrame (previewTime, frame);
        engine.update (dt, frame, w, h);
    }

    repaint();
}

void DanmakuPreviewComponent::makeBeatFrame (double t, AnalysisFrame& frame) const
{
    frame.timeSeconds = t;
    frame.deltaSeconds = 1.0f / 60.0f;

    if (! simulateBeat)
    {
        frame.level = 0.0f;
        frame.bass = 0.0f;
        frame.mid = 0.0f;
        frame.treble = 0.0f;
        return;
    }

    // 120 BPM 合成鼓点：底鼓 → 低音；踩镲 → 高频；整体响度做缓慢起伏
    const float kick = (float) std::exp (-std::fmod (t, 0.5) * 7.5);
    const float sustain = (float) std::exp (-std::fmod (t, 0.5) * 2.6);
    const float hatPos = (float) std::fmod (t, 0.25);
    const float hatAccent = std::fmod (t, 0.5) > 0.225 ? 1.0f : 0.5f;

    frame.bass = juce::jlimit (0.0f, 1.0f, 0.14f + 0.72f * kick + 0.10f * sustain);
    frame.level = juce::jlimit (0.0f, 1.0f, 0.32f + 0.34f * sustain + 0.07f * (float) std::sin ((float) t * 1.9f));
    frame.mid = juce::jlimit (0.0f, 1.0f, 0.25f + 0.28f * (0.5f + 0.5f * (float) std::sin ((float) t * 3.1f)));
    frame.treble = juce::jlimit (0.0f, 1.0f, 0.10f + 0.52f * (float) std::exp (-hatPos * 15.0) * hatAccent);
}

void DanmakuPreviewComponent::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.001, 0.05, (now - lastTickMs) * 0.001);
    lastTickMs = now;

    if (! playing)
        return;

    previewTime += dt;

    AnalysisFrame frame;
    makeBeatFrame (previewTime, frame);
    engine.update (dt, frame, getWidth(), getHeight());
    repaint();
}

void DanmakuPreviewComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto area = bounds.reduced (0.5f);
    const auto radius = 12.0f;

    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (area, radius);
        g.reduceClipRegion (clip);

        // 舞台背景
        juce::ColourGradient bg (juce::Colour (0xff0c1729), 0.0f, 0.0f,
                                 juce::Colour (0xff04070d), 0.0f, bounds.getHeight(), false);
        g.setGradientFill (bg);
        g.fillRect (bounds);

        // 中心柔光
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff27406b).withAlpha (0.38f),
                                                 bounds.getCentreX(), bounds.getCentreY() * 0.85f,
                                                 juce::Colour (0x0027406b),
                                                 bounds.getCentreX(), bounds.getCentreY() * 0.85f + bounds.getHeight() * 0.72f,
                                                 true));
        g.fillRect (bounds);

        // 细微点阵网格，增强空间感
        g.setColour (juce::Colours::white.withAlpha (0.04f));

        for (float y = 16.0f; y < bounds.getHeight(); y += 26.0f)
            for (float x = 16.0f; x < bounds.getWidth(); x += 26.0f)
                g.fillRect (x, y, 1.4f, 1.4f);

        // 弹幕
        engine.render (g, getWidth(), getHeight(), palette);

        // 底部渐隐
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x00030810), 0.0f, bounds.getHeight() - 44.0f,
                                                 juce::Colour (0xaa030810), 0.0f, bounds.getHeight(), false));
        g.fillRect (bounds.withTop (juce::jmax (0.0f, bounds.getHeight() - 44.0f)));
    }

    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (area, radius, 1.0f);

    // 左上角「实时预览」徽标
    {
        const juce::Rectangle<float> pill (8.0f, 8.0f, 76.0f, 22.0f);
        ui::drawPill (g, pill, juce::Colour (0xcc0a1322), juce::Colours::white.withAlpha (0.10f));
        g.setColour (juce::Colour (0xff5fe6d6));
        g.fillEllipse (pill.getX() + 9.0f, pill.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (ui::textSecondary());
        g.setFont (uiFont (10.5f));
        g.drawText ("实时预览", pill.withTrimmedLeft (20.0f), juce::Justification::centredLeft, false);
    }

    // 右下角舞台标注
    {
        g.setColour (ui::textMuted().withAlpha (0.85f));
        g.setFont (uiFont (10.0f));
        g.drawText (simulateBeat ? "120 BPM 模拟节拍驱动" : "安静模式（无节拍驱动）",
                    area.withTrimmedRight (10.0f).withTrimmedBottom (6.0f),
                    juce::Justification::bottomRight, false);
    }

    if (! playing)
    {
        const auto pill = juce::Rectangle<float> (100.0f, 30.0f).withCentre (bounds.getCentre());
        ui::drawPill (g, pill, juce::Colour (0xdd0a1322), ui::accent().withAlpha (0.5f));
        g.setColour (ui::textPrimary());
        g.setFont (uiFont (12.5f, true));
        g.drawText ("已暂停预览", pill, juce::Justification::centred, false);
    }
}

//==============================================================================
DanmakuEditorComponent::DanmakuEditorComponent()
{
    setOpaque (true);
    setSize (preferredWidth, preferredHeight);

    const auto& schema = DanmakuPattern::getSchema();

    for (int i = 0; i < (int) schema.size(); ++i)
    {
        if (schema[(size_t) i].id == "appearance")
            appearanceGroupIndex = i;
    }

    // ---- 预览与播放控制 ----
    addAndMakeVisible (preview);

    playButton.setLabelText ("暂停");
    playButton.setIconSize (15.0f);
    playButton.setLabelFontHeight (12.5f);
    playButton.setTooltip ("暂停 / 继续预览动画");
    playButton.onClick = [this]
    {
        preview.setPlaying (! preview.isPlaying());
        updatePlayButton();
    };
    addAndMakeVisible (playButton);

    restartButton.setLabelText ("重播");
    restartButton.setIconSize (15.0f);
    restartButton.setLabelFontHeight (12.5f);
    restartButton.setTooltip ("清空弹幕并从头开始预览");
    restartButton.onClick = [this] { preview.restart(); };
    addAndMakeVisible (restartButton);

    beatToggle.setButtonText ("模拟节拍");
    beatToggle.setToggleState (true, juce::dontSendNotification);
    beatToggle.setTooltip ("开启：用 120 BPM 合成鼓点驱动低音律动 / 低音连射 / 高频闪烁；关闭：安静模式，仅按固定节奏发射");
    beatToggle.onClick = [this]
    {
        preview.setSimulateBeat (beatToggle.getToggleState());
        preview.repaint();
    };
    addAndMakeVisible (beatToggle);

    timeLabel.setFont (uiFont (11.5f));
    timeLabel.setColour (juce::Label::textColourId, ui::textMuted());
    timeLabel.setJustificationType (juce::Justification::centredRight);
    timeLabel.setText ("0.0 s", juce::dontSendNotification);
    addAndMakeVisible (timeLabel);

    // ---- 已保存列表 ----
    savedModel = std::make_unique<DanmakuSavedListModel> (*this);
    savedList.setModel (savedModel.get());
    savedList.setRowHeight (34);
    savedList.setMultipleSelectionEnabled (false);
    savedList.setOutlineThickness (0);
    savedList.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    savedList.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (savedList);

    newBlankButton.setLabelText ("新建空白");
    newBlankButton.setIconSize (15.0f);
    newBlankButton.setLabelFontHeight (12.0f);
    newBlankButton.setTooltip ("以默认规则新建一条未保存的弹幕");
    newBlankButton.onClick = [this] { startNewBlank(); };
    addAndMakeVisible (newBlankButton);

    deleteButton.setLabelText ("删除");
    deleteButton.setIconSize (15.0f);
    deleteButton.setLabelFontHeight (12.0f);
    deleteButton.setTooltip ("删除当前正在编辑的已保存弹幕");
    deleteButton.onClick = [this] { deleteCurrentSaved(); };
    addAndMakeVisible (deleteButton);

    // ---- 命名与信息 ----
    nameEditor.setMultiLine (false);
    nameEditor.setReturnKeyStartsNewLine (false);
    nameEditor.setFont (uiFont (13.5f));
    nameEditor.setTextToShowWhenEmpty ("给这条弹幕起个名字…", ui::textMuted());
    nameEditor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0d1626));
    nameEditor.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff263550));
    nameEditor.setColour (juce::TextEditor::focusedOutlineColourId, ui::accent());
    nameEditor.setColour (juce::TextEditor::textColourId, ui::textPrimary());
    nameEditor.setColour (juce::TextEditor::highlightColourId, juce::Colour (0x664dd0e1));
    nameEditor.setColour (juce::CaretComponent::caretColourId, ui::accent());
    nameEditor.setIndents (10, 7);
    nameEditor.setTooltip ("弹幕名称，也是保存后的标识；与已有弹幕同名时会询问是否覆盖");
    nameEditor.onReturnKey = [this] { saveCurrent(); };
    addAndMakeVisible (nameEditor);

    saveButton.setLabelText ("保存弹幕");
    saveButton.setIconSize (15.0f);
    saveButton.setLabelFontHeight (13.0f);
    saveButton.setTooltip ("保存当前弹幕规则，保存后可在「添加效果」→「自定义弹幕」中找到");
    saveButton.onClick = [this] { saveCurrent(); };
    addAndMakeVisible (saveButton);

    resetButton.setLabelText ("恢复默认");
    resetButton.setIconSize (15.0f);
    resetButton.setLabelFontHeight (12.5f);
    resetButton.setTooltip ("把配色与下方所有参数恢复为默认值（保留名称）");
    resetButton.onClick = [this]
    {
        const auto defaults = DanmakuPattern::makeDefault();
        working.params = defaults.params;
        working.colour = defaults.colour;
        working.colour2 = defaults.colour2;
        refreshControlsFromWorking();
        preview.restart();
        setStatus ("已恢复默认参数。");
    };
    addAndMakeVisible (resetButton);

    summaryLabel.setFont (uiFont (11.5f));
    summaryLabel.setColour (juce::Label::textColourId, ui::textSecondary());
    summaryLabel.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (summaryLabel);

    statusLabel.setFont (uiFont (11.5f));
    statusLabel.setColour (juce::Label::textColourId, ui::textMuted());
    statusLabel.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (statusLabel);

    // ---- 外观颜色按钮 ----
    colourButton.setCaption ("主色");
    colourButton.setTooltip ("弹幕主色；添加为图层后仍可在「层设置」中覆盖");
    colourButton.onRequestColour = [this] { openColourSelector (false); };
    addAndMakeVisible (colourButton);

    colour2Button.setCaption ("次色");
    colour2Button.setTooltip ("第二颜色，用于角度双色渐变与颜色随机的终点");
    colour2Button.onRequestColour = [this] { openColourSelector (true); };
    addAndMakeVisible (colour2Button);

    // ---- 分类页签 ----
    for (int i = 0; i < (int) schema.size(); ++i)
    {
        auto pill = std::make_unique<GroupPillButton> (schema[(size_t) i].title);
        pill->setTooltip (schema[(size_t) i].subtitle);
        const int groupIndex = i;
        pill->onClick = [this, groupIndex] { setActiveGroup (groupIndex); };
        addAndMakeVisible (*pill);
        groupPills.push_back (std::move (pill));
    }

    working = DanmakuPattern::makeDefault();
    working.name.clear();
    editingId.clear();

    buildControls();
    refreshControlsFromWorking();
    updateSavedList();
    setActiveGroup (1); // 默认展示「阵型」页签
    setStatus ("调整参数后预览会实时更新。设好规则后在上方命名并点击「保存弹幕」，即可在「添加效果」→「自定义弹幕」中找到它。");

    // 构造函数开头 setSize 时子控件尚未创建，这里再布局一次，确保页签等控件获得正确位置
    resized();
    preview.restart(); // 预演一小段，打开对话框即可看到成形的弹幕

    startTimerHz (10);
}

DanmakuEditorComponent::~DanmakuEditorComponent()
{
    stopTimer();
    savedList.setModel (nullptr);
}

void DanmakuEditorComponent::timerCallback()
{
    timeLabel.setText (juce::String (preview.getPreviewTime(), 1) + " s", juce::dontSendNotification);
}

void DanmakuEditorComponent::updatePlayButton()
{
    if (preview.isPlaying())
    {
        playButton.setGlyph (IconGlyph::pause);
        playButton.setLabelText ("暂停");
    }
    else
    {
        playButton.setGlyph (IconGlyph::play);
        playButton.setLabelText ("继续");
    }
}

//==============================================================================
void DanmakuEditorComponent::buildControls()
{
    for (const auto& group : DanmakuPattern::getSchema())
    {
        int groupIndex = 0;

        for (int i = 0; i < (int) DanmakuPattern::getSchema().size(); ++i)
            if (DanmakuPattern::getSchema()[(size_t) i].id == group.id)
                groupIndex = i;

        for (const auto& p : group.params)
        {
            ParamRow row;
            row.groupIndex = groupIndex;
            row.paramId = p.id;

            row.label = std::make_unique<juce::Label>();
            juce::String labelText = p.name;

            if (p.suffix.isNotEmpty())
                labelText << " (" << p.suffix << ")";

            row.label->setText (labelText, juce::dontSendNotification);
            row.label->setFont (uiFont (12.0f));
            row.label->setColour (juce::Label::textColourId, ui::textSecondary());
            row.label->setTooltip (p.tooltip);
            addAndMakeVisible (*row.label);

            const auto paramId = p.id;

            switch (p.kind)
            {
                case DanmakuParameter::Kind::number:
                {
                    auto slider = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
                    slider->setRange (p.minValue, p.maxValue, p.step);
                    slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 54, 20);
                    slider->setValue (working.get (paramId), juce::dontSendNotification);
                    slider->setDoubleClickReturnValue (true, p.defaultValue);
                    slider->setTooltip (p.tooltip);
                    auto* sliderPtr = slider.get();

                    slider->onValueChange = [this, sliderPtr, paramId]
                    {
                        if (updatingControls)
                            return;

                        working.set (paramId, (float) sliderPtr->getValue());
                        onWorkingChanged();
                    };

                    row.refresh = [this, sliderPtr, paramId]
                    {
                        sliderPtr->setValue (working.get (paramId), juce::dontSendNotification);
                    };

                    row.control = std::move (slider);
                    break;
                }

                case DanmakuParameter::Kind::range:
                {
                    auto range = std::make_unique<RangeSliderControl>();
                    const auto values = working.getRange (paramId);
                    range->configure (p.minValue, p.maxValue, values.first, values.second, p.suffix, p.step, 86);
                    range->setTooltip (p.tooltip);
                    auto* rangePtr = range.get();

                    range->onValueChanged = [this, rangePtr, paramId]
                    {
                        if (updatingControls)
                            return;

                        auto& s = rangePtr->getSlider();
                        working.setRange (paramId, (float) s.getMinValue(), (float) s.getMaxValue());
                        onWorkingChanged();
                    };

                    row.refresh = [this, rangePtr, paramId, p]
                    {
                        const auto rangeValues = working.getRange (paramId);
                        rangePtr->configure (p.minValue, p.maxValue, rangeValues.first, rangeValues.second, p.suffix, p.step, 86);
                    };

                    row.control = std::move (range);
                    break;
                }

                case DanmakuParameter::Kind::toggle:
                {
                    auto toggle = std::make_unique<juce::ToggleButton>();
                    toggle->setButtonText ("开启");
                    toggle->setToggleState (working.getBool (paramId), juce::dontSendNotification);
                    toggle->setTooltip (p.tooltip);
                    auto* togglePtr = toggle.get();

                    toggle->onClick = [this, togglePtr, paramId]
                    {
                        if (updatingControls)
                            return;

                        working.set (paramId, togglePtr->getToggleState() ? 1.0f : 0.0f);
                        onWorkingChanged();
                    };

                    row.refresh = [this, togglePtr, paramId]
                    {
                        togglePtr->setToggleState (working.getBool (paramId), juce::dontSendNotification);
                    };

                    row.control = std::move (toggle);
                    break;
                }

                case DanmakuParameter::Kind::choice:
                default:
                {
                    auto combo = std::make_unique<juce::ComboBox>();

                    for (int i = 0; i < p.choices.size(); ++i)
                        combo->addItem (p.choices[i], i + 1);

                    combo->setSelectedId (juce::jlimit (1, juce::jmax (1, p.choices.size()), working.getChoice (paramId) + 1),
                                          juce::dontSendNotification);
                    combo->setTooltip (p.tooltip);
                    auto* comboPtr = combo.get();

                    combo->onChange = [this, comboPtr, paramId]
                    {
                        if (updatingControls)
                            return;

                        working.set (paramId, (float) juce::jmax (0, comboPtr->getSelectedId() - 1));
                        onWorkingChanged();
                    };

                    row.refresh = [this, comboPtr, paramId]
                    {
                        comboPtr->setSelectedId (juce::jlimit (1, juce::jmax (1, comboPtr->getNumItems()), working.getChoice (paramId) + 1),
                                                 juce::dontSendNotification);
                    };

                    row.control = std::move (combo);
                    break;
                }
            }

            addAndMakeVisible (*row.control);
            rows.push_back (std::move (row));
        }
    }
}

//==============================================================================
void DanmakuEditorComponent::refreshControlsFromWorking()
{
    updatingControls = true;

    nameEditor.setText (working.name, false);
    colourButton.setSwatchColour (working.colour);
    colour2Button.setSwatchColour (working.colour2);

    for (auto& row : rows)
        if (row.refresh != nullptr)
            row.refresh();

    updatingControls = false;

    preview.setPattern (working);
    updateSummary();
}

void DanmakuEditorComponent::onWorkingChanged()
{
    preview.setPattern (working);
    updateSummary();
}

void DanmakuEditorComponent::updateSummary()
{
    summaryLabel.setText (working.describe(), juce::dontSendNotification);
}

void DanmakuEditorComponent::setStatus (const juce::String& text, bool error)
{
    statusLabel.setColour (juce::Label::textColourId, error ? juce::Colour (0xffff8f8f) : ui::textSecondary());
    statusLabel.setText (text, juce::dontSendNotification);
}

void DanmakuEditorComponent::setActiveGroup (int index)
{
    const auto& schema = DanmakuPattern::getSchema();

    if (! juce::isPositiveAndBelow (index, (int) schema.size()))
        return;

    activeGroup = index;

    for (int i = 0; i < (int) groupPills.size(); ++i)
        groupPills[(size_t) i]->setToggleState (i == index, juce::dontSendNotification);

    layoutParamRows();
    repaint();
}

void DanmakuEditorComponent::layoutParamRows()
{
    const bool showColours = activeGroup == appearanceGroupIndex;
    colourButton.setVisible (showColours);
    colour2Button.setVisible (showColours);

    const int gapX = 20;
    const int colW = juce::jmax (0, (paramGridBounds.getWidth() - gapX) / 2);
    const int rowH = 32;
    const int rowGap = 4;

    const auto cellRect = [&] (int col, int rowIndex)
    {
        return juce::Rectangle<int> (paramGridBounds.getX() + col * (colW + gapX),
                                     paramGridBounds.getY() + rowIndex * (rowH + rowGap),
                                     colW, rowH);
    };

    int startRow = 0;

    if (showColours)
    {
        colourButton.setBounds (cellRect (0, 0));
        colour2Button.setBounds (cellRect (1, 0));
        startRow = 1;
    }

    int counter = 0;

    for (auto& row : rows)
    {
        const bool visible = row.groupIndex == activeGroup;
        row.label->setVisible (visible);
        row.control->setVisible (visible);

        if (! visible)
            continue;

        const int col = counter % 2;
        const int rowIndex = startRow + counter / 2;
        ++counter;

        auto cell = cellRect (col, rowIndex);
        row.label->setBounds (cell.removeFromLeft (112));
        row.control->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), 28));
    }
}

//==============================================================================
void DanmakuEditorComponent::updateSavedList()
{
    suppressSelection = true;

    savedList.updateContent();

    int editingRow = -1;
    const auto& patterns = DanmakuStore::getInstance().getPatterns();

    if (editingId.isNotEmpty())
    {
        for (int i = 0; i < (int) patterns.size(); ++i)
        {
            if (patterns[(size_t) i].id == editingId)
            {
                editingRow = i;
                break;
            }
        }
    }

    if (editingRow >= 0)
        savedList.selectRow (editingRow, true);
    else
        savedList.deselectAllRows();

    suppressSelection = false;

    savedList.repaint();
    repaint();
}

void DanmakuEditorComponent::onSavedRowSelected (int row)
{
    if (suppressSelection)
        return;

    loadSaved (row);
}

void DanmakuEditorComponent::loadSaved (int row)
{
    const auto& patterns = DanmakuStore::getInstance().getPatterns();

    if (! juce::isPositiveAndBelow (row, (int) patterns.size()))
        return;

    working = patterns[(size_t) row];
    editingId = working.id;

    refreshControlsFromWorking();
    preview.restart();
    setStatus ("已载入「" + working.name + "」，修改后点击「保存弹幕」更新该规则。");
    updateSavedList();
}

void DanmakuEditorComponent::loadPattern (const DanmakuPattern& pattern, bool isSaved)
{
    working = pattern;
    editingId = isSaved ? pattern.id : juce::String();

    refreshControlsFromWorking();
    preview.restart();
    updateSavedList();

    if (isSaved)
        setStatus ("正在编辑「" + working.name + "」。");
}

void DanmakuEditorComponent::startNewBlank()
{
    working = DanmakuPattern::makeDefault();
    working.name.clear();
    editingId.clear();

    refreshControlsFromWorking();
    preview.restart();
    updateSavedList();
    setStatus ("已按默认规则新建空白弹幕，设定规则并命名后保存。");
}

void DanmakuEditorComponent::deleteCurrentSaved()
{
    if (editingId.isEmpty() || DanmakuStore::getInstance().find (editingId) == nullptr)
    {
        setStatus ("当前是未保存的新弹幕，请先在左侧选中一条已保存的弹幕再删除。", true);
        return;
    }

    const auto name = working.name;
    const bool confirmed = juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon,
                                                               "删除弹幕",
                                                               "确定删除已保存的弹幕「" + name + "」吗？\n删除后「添加效果」中将不再显示它，此操作不可撤销。",
                                                               "删除", "取消", this);
    if (! confirmed)
        return;

    DanmakuStore::getInstance().deletePattern (editingId);

    // 删除后保留当前编辑内容，转为「未保存的新弹幕」状态
    working.id.clear();
    editingId.clear();

    updateSavedList();
    setStatus ("已删除弹幕「" + name + "」。");

    if (onPatternsChanged != nullptr)
        onPatternsChanged();
}

void DanmakuEditorComponent::saveCurrent()
{
    const auto name = nameEditor.getText().trim();

    if (name.isEmpty())
    {
        setStatus ("请先为弹幕命名：在上方名称输入框填写一个名称。", true);
        return;
    }

    working.name = name;

    const auto newId = DanmakuStore::sanitizeId (name);
    const auto* existing = DanmakuStore::getInstance().find (newId);

    // 只要已存在同名弹幕（包括正在编辑的这条）就询问是否覆盖；名称不存在时直接保存
    if (existing != nullptr)
    {
        const bool confirmed = juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon,
                                                                   "覆盖已有弹幕",
                                                                   "已存在同名弹幕「" + existing->name + "」。\n覆盖后原规则将被替换，是否继续？",
                                                                   "覆盖", "取消", this);
        if (! confirmed)
            return;
    }

    const auto oldId = editingId;

    if (! DanmakuStore::getInstance().savePattern (working))
    {
        setStatus ("保存失败：无法写入弹幕存储目录，请检查磁盘权限。", true);
        return;
    }

    // 重命名：删除旧文件并注销旧 typeId
    if (oldId.isNotEmpty() && oldId != newId)
        DanmakuStore::getInstance().deletePattern (oldId);

    working.id = newId;
    editingId = newId;

    updateSavedList();
    setStatus ("已保存「" + working.name + "」。现在可以在「添加效果」→「自定义弹幕」中找到并添加它。");
    preview.restart();

    if (onPatternsChanged != nullptr)
        onPatternsChanged();
}

void DanmakuEditorComponent::openColourSelector (bool secondary)
{
    auto& targetButton = secondary ? colour2Button : colourButton;
    auto box = std::make_unique<ColourSelectorBox> (targetButton.getSwatchColour());
    auto safeThis = juce::Component::SafePointer<DanmakuEditorComponent> (this);

    box->onChange = [safeThis, secondary] (juce::Colour colour)
    {
        if (safeThis == nullptr)
            return;

        if (secondary)
        {
            safeThis->working.colour2 = colour;
            safeThis->colour2Button.setSwatchColour (colour);
        }
        else
        {
            safeThis->working.colour = colour;
            safeThis->colourButton.setSwatchColour (colour);
        }

        safeThis->onWorkingChanged();
    };

    juce::CallOutBox::launchAsynchronously (std::move (box), targetButton.getScreenBounds(), nullptr);
}

//==============================================================================
void DanmakuEditorComponent::resized()
{
    const auto bounds = getLocalBounds();
    headerBounds = juce::Rectangle<int> (editorPad, 10, bounds.getWidth() - editorPad * 2, 38);

    const int contentTop = headerBounds.getBottom() + 8;
    const int contentBottom = bounds.getHeight() - editorPad;
    const int contentH = contentBottom - contentTop;

    // ---- 左侧：已保存弹幕 ----
    leftCardBounds = juce::Rectangle<int> (editorPad, contentTop, 206, contentH);

    {
        auto leftInner = leftCardBounds.reduced (12, 10);
        savedTitleRow = leftInner.removeFromTop (22);
        leftInner.removeFromTop (8);

        auto buttonsRow = leftInner.removeFromBottom (30);
        leftInner.removeFromBottom (8);

        savedListInsetBounds = leftInner;
        savedList.setBounds (savedListInsetBounds.reduced (3, 3));

        newBlankButton.setBounds (buttonsRow.removeFromLeft (94));
        buttonsRow.removeFromLeft (6);
        deleteButton.setBounds (buttonsRow);
    }

    // ---- 右侧上：预览 + 播放条 + 命名信息 ----
    const int rightX = leftCardBounds.getRight() + 12;
    const int rightW = bounds.getWidth() - rightX - editorPad;
    const int topBlockH = 331;

    preview.setBounds (rightX, contentTop,
                       DanmakuPreviewComponent::preferredWidth,
                       DanmakuPreviewComponent::preferredHeight);

    {
        auto transport = juce::Rectangle<int> (rightX, preview.getBottom() + 8, preview.getWidth(), 26);
        playButton.setBounds (transport.removeFromLeft (92));
        transport.removeFromLeft (6);
        restartButton.setBounds (transport.removeFromLeft (84));
        transport.removeFromLeft (12);
        beatToggle.setBounds (transport.removeFromLeft (104).withSizeKeepingCentre (104, 24));
        timeLabel.setBounds (transport);
    }

    const int infoX = preview.getRight() + 12;
    const int infoW = rightX + rightW - infoX;
    infoCardBounds = juce::Rectangle<int> (infoX, contentTop, infoW, topBlockH);

    {
        auto info = infoCardBounds.reduced (16, 12);
        nameHeaderBounds = info.removeFromTop (18);
        info.removeFromTop (6);
        nameEditor.setBounds (info.removeFromTop (32));
        info.removeFromTop (8);

        auto saveRow = info.removeFromTop (34);
        saveButton.setBounds (saveRow.removeFromLeft (134));
        saveRow.removeFromLeft (8);
        resetButton.setBounds (saveRow.removeFromLeft (118));

        info.removeFromTop (10);
        summaryDividerBounds = info.removeFromTop (1);
        info.removeFromTop (8);
        summaryHeaderBounds = info.removeFromTop (18);
        info.removeFromTop (4);
        summaryLabel.setBounds (info.removeFromTop (76));
        info.removeFromTop (4);
        statusLabel.setBounds (info);
    }

    // ---- 右侧下：分类页签 + 参数卡片 ----
    const int paramsTop = contentTop + topBlockH + 12;
    pillsRowBounds = juce::Rectangle<int> (rightX, paramsTop, rightW, 30);

    int pillX = rightX;

    for (auto& pill : groupPills)
    {
        auto* groupPill = static_cast<GroupPillButton*> (pill.get());
        const int pillW = groupPill->getPreferredWidth();
        pill->setBounds (pillX, paramsTop + 1, pillW, 28);
        pillX += pillW + 6;
    }

    paramCardBounds = juce::Rectangle<int> (rightX, paramsTop + 38, rightW, contentBottom - paramsTop - 38);
    paramGridBounds = paramCardBounds.reduced (16, 12).withTrimmedTop (22);

    layoutParamRows();
}

//==============================================================================
void DanmakuEditorComponent::paint (juce::Graphics& g)
{
    // 整体背景
    juce::ColourGradient bg (juce::Colour (0xff0e1729), 0.0f, 0.0f,
                             juce::Colour (0xff060a12), 0.0f, (float) getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    // 左上角柔光
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a4fd0).withAlpha (0.16f), 90.0f, 0.0f,
                                             juce::Colour (0xff5a4fd0).withAlpha (0.0f), 560.0f, 0.0f, true));
    g.fillRect (0, 0, getWidth(), juce::jmin (getHeight(), 380));

    // ---- 顶部标题 ----
    {
        auto header = headerBounds;
        const auto chip = header.removeFromLeft (36).withSizeKeepingCentre (36, 36).toFloat();

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5fe6da), chip.getX(), chip.getY(),
                                                 juce::Colour (0xff7a6cf0), chip.getRight(), chip.getBottom(), false));
        g.fillRoundedRectangle (chip, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.95f));
        g.fillPath (createIconPath (IconGlyph::danmaku, chip.reduced (7.0f)));

        header.removeFromLeft (10);
        g.setColour (ui::textPrimary());
        g.setFont (uiFont (17.0f, true));
        g.drawText ("弹幕工坊", header.removeFromTop (22), juce::Justification::centredLeft, false);

        g.setColour (ui::textSecondary());
        g.setFont (uiFont (11.5f));
        g.drawText ("参考东方 Project 弹幕规则 · 设计发射方式并实时预览，保存后即可在「添加效果」中选用",
                    header.removeFromTop (15), juce::Justification::centredLeft, false);

        // 右上角状态徽标
        const bool isSaved = editingId.isNotEmpty();
        const auto badge = isSaved ? juce::String ("正在编辑已保存弹幕") : juce::String ("未保存的新弹幕");
        const auto badgeFont = uiFont (11.0f);
        const auto badgeW = juce::GlyphArrangement::getStringWidth (badgeFont, badge) + 32.0f;
        const auto badgeRect = juce::Rectangle<float> (badgeW, 24.0f)
                                   .withCentre ({ (float) headerBounds.getRight() - badgeW * 0.5f,
                                                  (float) headerBounds.getCentreY() });
        const auto tint = isSaved ? ui::accent() : juce::Colour (0xffffc94d);

        ui::drawPill (g, badgeRect, juce::Colours::white.withAlpha (0.05f), tint.withAlpha (0.38f));
        g.setColour (tint);
        g.fillEllipse (badgeRect.getX() + 11.0f, badgeRect.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (ui::textSecondary());
        g.setFont (badgeFont);
        g.drawText (badge, badgeRect.withTrimmedLeft (22.0f), juce::Justification::centredLeft, false);
    }

    // ---- 左侧卡片 ----
    ui::drawCard (g, leftCardBounds.toFloat(), 14.0f);

    {
        auto titleRow = savedTitleRow;
        g.setColour (ui::textSecondary());
        g.setFont (uiFont (12.5f, true));
        g.drawText ("已保存弹幕", titleRow.removeFromLeft (90), juce::Justification::centredLeft, false);

        const auto count = (int) DanmakuStore::getInstance().getPatterns().size();
        const auto countText = juce::String (count) + " 个";
        const auto pillFont = uiFont (10.5f);
        const auto pillW = juce::jmax (40.0f, juce::GlyphArrangement::getStringWidth (pillFont, countText) + 18.0f);
        const auto pillRect = juce::Rectangle<float> (pillW, 20.0f)
                                  .withCentre ({ (float) savedTitleRow.getRight() - pillW * 0.5f,
                                                 (float) savedTitleRow.getCentreY() });
        ui::drawPill (g, pillRect, juce::Colours::white.withAlpha (0.06f), juce::Colours::white.withAlpha (0.08f));
        g.setColour (ui::textSecondary());
        g.setFont (pillFont);
        g.drawText (countText, pillRect, juce::Justification::centred, false);
    }

    ui::drawInset (g, savedListInsetBounds.toFloat(), 10.0f);

    if (DanmakuStore::getInstance().getPatterns().empty())
    {
        g.setColour (ui::textMuted());
        g.setFont (uiFont (11.5f));
        g.drawFittedText ("还没有已保存的弹幕\n\n在右侧命名并点击\n「保存弹幕」后会出现在这里，\n同时加入「添加效果」画廊",
                          savedListInsetBounds.reduced (10, 8), juce::Justification::centred, 7);
    }

    // ---- 信息卡片 ----
    ui::drawCard (g, infoCardBounds.toFloat(), 14.0f);
    g.setColour (ui::textSecondary());
    g.setFont (uiFont (11.5f, true));
    g.drawText ("命名与保存", nameHeaderBounds, juce::Justification::centredLeft, false);
    g.drawText ("规则概要", summaryHeaderBounds, juce::Justification::centredLeft, false);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRect (summaryDividerBounds);

    // ---- 页签行右侧提示 ----
    if (! pillsRowBounds.isEmpty())
    {
        g.setColour (ui::textMuted());
        g.setFont (uiFont (11.0f));
        g.drawText ("参数修改后实时生效 · 悬停可查看说明 · 双击滑块恢复默认",
                    pillsRowBounds.withTrimmedLeft (pillsRowBounds.getWidth() / 2),
                    juce::Justification::centredRight, false);
    }

    // ---- 参数卡片 ----
    ui::drawCard (g, paramCardBounds.toFloat(), 14.0f);

    {
        const auto& schema = DanmakuPattern::getSchema();
        const auto& group = schema[(size_t) juce::jlimit (0, (int) schema.size() - 1, activeGroup)];
        auto header = juce::Rectangle<int> (paramCardBounds.getX() + 16, paramCardBounds.getY() + 9,
                                            paramCardBounds.getWidth() - 32, 20);
        const auto titleFont = uiFont (12.5f, true);
        const auto titleWidth = juce::GlyphArrangement::getStringWidth (titleFont, group.title);

        g.setColour (ui::textPrimary());
        g.setFont (titleFont);
        g.drawText (group.title, header.removeFromLeft ((int) std::ceil (titleWidth) + 6),
                    juce::Justification::centredLeft, false);

        g.setColour (ui::textMuted());
        g.setFont (uiFont (11.5f));
        header.removeFromLeft (4);
        g.drawText ("·  " + group.subtitle, header, juce::Justification::centredLeft, false);
    }
}

} // namespace ms
