#include "ExportDialog.h"
#include "AppLookAndFeel.h"
#include <cmath>

namespace ms
{

ExportDialog::ExportDialog (const juce::File& file,
                            VisualizerRenderer& visualizer,
                            const Theme& themeSettings,
                            const juce::File& lastUsedDirectory)
    : audioFile (file),
      renderer (visualizer),
      theme (themeSettings),
      lastDirectory (lastUsedDirectory)
{
    setOpaque (true);

    titleLabel.setText ("导出可视化视频", juce::dontSendNotification);
    titleLabel.setFont (uiFont (21.0f, true));
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::white);

    audioLabel.setText ("音频：" + (audioFile.existsAsFile() ? audioFile.getFileName() : juce::String ("未选择")),
                        juce::dontSendNotification);
    audioLabel.setFont (uiFont (12.5f));
    audioLabel.setColour (juce::Label::textColourId, juce::Colour (0xff9fb0cc));

    auto initialDirectory = lastDirectory;

    if (! initialDirectory.isDirectory())
        initialDirectory = juce::File::getSpecialLocation (juce::File::userMoviesDirectory);

    const auto suggestedName = (audioFile.existsAsFile() ? audioFile.getFileNameWithoutExtension() : juce::String ("可视化"))
                                 + "_可视化.mp4";

    outputLabel.setText ("输出文件", juce::dontSendNotification);
    outputLabel.setFont (uiFont (12.5f));

    outputEditor.setMultiLine (false);
    outputEditor.setFont (uiFont (12.5f));
    outputEditor.setText (initialDirectory.getChildFile (suggestedName).getFullPathName());

    browseOutputButton.onClick = [this] { browseOutput(); };

    backgroundLabel.setText ("背景图片（可选）", juce::dontSendNotification);
    backgroundLabel.setFont (uiFont (12.5f));

    backgroundEditor.setMultiLine (false);
    backgroundEditor.setFont (uiFont (12.5f));
    backgroundEditor.setText (theme.backgroundMode == Theme::BackgroundMode::image && theme.backgroundImage.existsAsFile()
                                ? theme.backgroundImage.getFullPathName()
                                : juce::String());

    browseBackgroundButton.onClick = [this] { browseBackground(); };
    clearBackgroundButton.onClick = [this]
    {
        backgroundEditor.setText ({});
        backgroundEditor.repaint();
    };

    resolutionLabel.setText ("分辨率", juce::dontSendNotification);
    resolutionLabel.setFont (uiFont (12.5f));
    resolutionBox.addItem ("1280 × 720", 1);
    resolutionBox.addItem ("1920 × 1080", 2);
    resolutionBox.addItem ("2560 × 1440", 3);
    resolutionBox.addItem ("竖屏 1080 × 1920", 4);
    resolutionBox.setSelectedId (2);

    fpsLabel.setText ("帧率", juce::dontSendNotification);
    fpsLabel.setFont (uiFont (12.5f));
    fpsBox.addItem ("30 FPS", 1);
    fpsBox.addItem ("60 FPS", 2);
    fpsBox.setSelectedId (1);

    durationLabel.setText ("时长", juce::dontSendNotification);
    durationLabel.setFont (uiFont (12.5f));
    durationBox.addItem ("整首", 1);
    durationBox.addItem ("10 秒", 2);
    durationBox.addItem ("30 秒", 3);
    durationBox.addItem ("60 秒", 4);
    durationBox.addItem ("120 秒", 5);
    durationBox.setSelectedId (1);

    formatLabel.setText ("输出格式", juce::dontSendNotification);
    formatLabel.setFont (uiFont (12.5f));
    formatBox.addItem ("MP4 (H.264，无透明)", 1);
    formatBox.addItem ("MOV (ProRes 4444，含透明)", 2);
    formatBox.addItem ("WebM (VP9 Alpha，含透明)", 3);
    formatBox.setSelectedId (1);
    formatBox.onChange = [this]
    {
        // 切换格式时自动更新文件扩展名
        const auto current = outputEditor.getText().trim();
        const auto parent = juce::File (current).getParentDirectory();
        const auto name = juce::File (current).getFileNameWithoutExtension();

        if (parent == juce::File())
            return;

        juce::String ext;

        switch (formatBox.getSelectedId())
        {
            case 2: ext = ".mov"; break;
            case 3: ext = ".webm"; break;
            default: ext = ".mp4"; break;
        }

        outputEditor.setText (parent.getChildFile (name + ext).getFullPathName());
    };

    ffmpegLabel.setText ("ffmpeg 路径", juce::dontSendNotification);
    ffmpegLabel.setFont (uiFont (12.5f));

    ffmpegEditor.setMultiLine (false);
    ffmpegEditor.setFont (uiFont (12.5f));
    ffmpegEditor.setText ("ffmpeg");

    hintLabel.setText ("需要系统已安装 ffmpeg 并在 PATH 中可调用，也可填写 ffmpeg.exe 完整路径。\n"
                       "MOV/WebM 始终导出透明背景（忽略当前背景）；MP4 不支持透明，按当前画布背景渲染：\n"
                       "视频背景使用所选视频，未选择或无背景时以自定义颜色渐变铺底。",
                       juce::dontSendNotification);
    hintLabel.setFont (uiFont (11.0f));
    hintLabel.setColour (juce::Label::textColourId, juce::Colour (0xff8090a8));
    hintLabel.setJustificationType (juce::Justification::topLeft);
    hintLabel.setMinimumHorizontalScale (1.0f);

    progressBar.setPercentageDisplay (true);
    progressBar.setColour (juce::ProgressBar::backgroundColourId, juce::Colour (0xff18233a));
    progressBar.setColour (juce::ProgressBar::foregroundColourId, juce::Colour (0xff4dd0e1));

    statusLabel.setFont (uiFont (12.0f));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xffaab8ce));
    statusLabel.setJustificationType (juce::Justification::topLeft);
    statusLabel.setMinimumHorizontalScale (1.0f);

    startButton.onClick = [this] { startExport(); };
    closeButton.onClick = [this]
    {
        if (exporter != nullptr)
            exporter->cancel();

        if (auto* dialog = findParentComponentOfClass<juce::DialogWindow>())
            dialog->exitModalState (0);
    };

    for (auto* component : { static_cast<juce::Component*> (&titleLabel),
                             static_cast<juce::Component*> (&audioLabel),
                             static_cast<juce::Component*> (&outputLabel),
                             static_cast<juce::Component*> (&outputEditor),
                             static_cast<juce::Component*> (&browseOutputButton),
                             static_cast<juce::Component*> (&backgroundLabel),
                             static_cast<juce::Component*> (&backgroundEditor),
                             static_cast<juce::Component*> (&browseBackgroundButton),
                             static_cast<juce::Component*> (&clearBackgroundButton),
                             static_cast<juce::Component*> (&resolutionLabel),
                             static_cast<juce::Component*> (&resolutionBox),
                             static_cast<juce::Component*> (&fpsLabel),
                             static_cast<juce::Component*> (&fpsBox),
                             static_cast<juce::Component*> (&durationLabel),
                             static_cast<juce::Component*> (&durationBox),
                             static_cast<juce::Component*> (&formatLabel),
                             static_cast<juce::Component*> (&formatBox),
                             static_cast<juce::Component*> (&ffmpegLabel),
                             static_cast<juce::Component*> (&ffmpegEditor),
                             static_cast<juce::Component*> (&hintLabel),
                             static_cast<juce::Component*> (&progressBar),
                             static_cast<juce::Component*> (&statusLabel),
                             static_cast<juce::Component*> (&startButton),
                             static_cast<juce::Component*> (&closeButton) })
        addAndMakeVisible (*component);

    startTimerHz (10);
}

ExportDialog::~ExportDialog()
{
    stopTimer();

    if (exporter != nullptr)
    {
        exporter->cancel();
        exporter.reset();
    }
}

void ExportDialog::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff070b13));

    g.setColour (juce::Colour (0xff202a42));
    g.drawHorizontalLine (54, 20.0f, (float) getWidth() - 20.0f);
}

void ExportDialog::resized()
{
    auto area = getLocalBounds().reduced (20);
    titleLabel.setBounds (area.removeFromTop (26));
    area.removeFromTop (8);
    audioLabel.setBounds (area.removeFromTop (22));
    area.removeFromTop (10);

    auto outputRow = area.removeFromTop (30);
    outputLabel.setBounds (outputRow.removeFromLeft (86));
    browseOutputButton.setBounds (outputRow.removeFromRight (70));
    outputRow.removeFromRight (6);
    outputEditor.setBounds (outputRow);

    area.removeFromTop (10);

    auto backgroundRow = area.removeFromTop (30);
    backgroundLabel.setBounds (backgroundRow.removeFromLeft (86));
    clearBackgroundButton.setBounds (backgroundRow.removeFromRight (56));
    backgroundRow.removeFromRight (6);
    browseBackgroundButton.setBounds (backgroundRow.removeFromRight (66));
    backgroundRow.removeFromRight (6);
    backgroundEditor.setBounds (backgroundRow);

    area.removeFromTop (12);

    auto combosRow = area.removeFromTop (48);
    const auto third = combosRow.getWidth() / 3;

    auto placeCombo = [&] (juce::Label& label, juce::ComboBox& box)
    {
        auto column = combosRow.removeFromLeft (third).reduced (0, 2);
        label.setBounds (column.removeFromTop (18));
        box.setBounds (column.removeFromTop (28));
    };

    placeCombo (resolutionLabel, resolutionBox);
    placeCombo (fpsLabel, fpsBox);
    placeCombo (durationLabel, durationBox);

    area.removeFromTop (10);

    auto formatRow = area.removeFromTop (32);
    formatLabel.setBounds (formatRow.removeFromLeft (86));
    formatBox.setBounds (formatRow);

    area.removeFromTop (10);

    auto ffmpegRow = area.removeFromTop (30);
    ffmpegLabel.setBounds (ffmpegRow.removeFromLeft (86));
    ffmpegEditor.setBounds (ffmpegRow);

    area.removeFromTop (6);
    hintLabel.setBounds (area.removeFromTop (48));

    area.removeFromTop (6);
    progressBar.setBounds (area.removeFromTop (22));
    area.removeFromTop (8);
    statusLabel.setBounds (area.removeFromTop (42));

    auto buttonRow = getLocalBounds().reduced (20).removeFromBottom (36);
    closeButton.setBounds (buttonRow.removeFromRight (96));
    buttonRow.removeFromRight (10);
    startButton.setBounds (buttonRow.removeFromRight (128));
}

void ExportDialog::browseOutput()
{
    auto startFile = juce::File (outputEditor.getText().trim());

    if (! juce::File::isAbsolutePath (startFile.getFullPathName()))
        startFile = lastDirectory.getChildFile (startFile.getFileName());

    juce::String wildcard;

    switch (formatBox.getSelectedId())
    {
        case 2: wildcard = "*.mov"; break;
        case 3: wildcard = "*.webm"; break;
        default: wildcard = "*.mp4"; break;
    }

    fileChooser = std::make_unique<juce::FileChooser> ("选择视频输出位置",
                                                       startFile,
                                                       wildcard);

    auto safeThis = juce::Component::SafePointer<ExportDialog> (this);

    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                | juce::FileBrowserComponent::warnAboutOverwriting
                                | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis] (const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;

        auto result = chooser.getResult();

        if (result != juce::File())
        {
            if (result.getFileExtension().isEmpty())
            {
                juce::String ext;

                switch (safeThis->formatBox.getSelectedId())
                {
                    case 2: ext = ".mov"; break;
                    case 3: ext = ".webm"; break;
                    default: ext = ".mp4"; break;
                }

                result = result.withFileExtension (ext);
            }

            safeThis->outputEditor.setText (result.getFullPathName());
            safeThis->lastDirectory = result.getParentDirectory();
        }
    });
}

void ExportDialog::browseBackground()
{
    fileChooser = std::make_unique<juce::FileChooser> ("选择背景图片",
                                                       lastDirectory,
                                                       "*.png;*.jpg;*.jpeg;*.bmp;*.webp");

    auto safeThis = juce::Component::SafePointer<ExportDialog> (this);

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis] (const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;

        const auto result = chooser.getResult();

        if (result.existsAsFile())
        {
            safeThis->backgroundEditor.setText (result.getFullPathName());
            safeThis->lastDirectory = result.getParentDirectory();
        }
    });
}

void ExportDialog::startExport()
{
    if (exporter != nullptr && exporter->isExporting())
        return;

    if (! audioFile.existsAsFile())
    {
        statusLabel.setText ("请先在主界面添加并选择一首音乐。", juce::dontSendNotification);
        return;
    }

    auto output = juce::File (outputEditor.getText().trim());

    if (output.getFullPathName().isEmpty())
    {
        statusLabel.setText ("请选择视频输出路径。", juce::dontSendNotification);
        return;
    }

    auto format = ExportSettings::OutputFormat::mp4H264;
    juce::String extension = ".mp4";

    switch (formatBox.getSelectedId())
    {
        case 2: format = ExportSettings::OutputFormat::movProRes4444; extension = ".mov"; break;
        case 3: format = ExportSettings::OutputFormat::webmVp9Alpha; extension = ".webm"; break;
        case 1:
        default: format = ExportSettings::OutputFormat::mp4H264; extension = ".mp4"; break;
    }

    // 输出扩展名必须与所选格式一致：ffmpeg 按扩展名选择封装容器，
    // 例如把透明 MOV 写成 .mp4 会因 MP4 容器不支持 ProRes 的 Alpha 而丢失透明通道。
    if (! output.getFileExtension().equalsIgnoreCase (extension))
        output = output.withFileExtension (extension);

    auto background = juce::File (backgroundEditor.getText().trim());

    if (backgroundEditor.getText().trim().isNotEmpty() && ! background.existsAsFile())
    {
        statusLabel.setText ("背景图片不存在：" + background.getFullPathName(), juce::dontSendNotification);
        return;
    }

    ExportSettings settings;
    settings.audioFile = audioFile;
    settings.outputFile = output;
    settings.backgroundImage = background;
    settings.ffmpegPath = ffmpegEditor.getText().trim().isNotEmpty() ? ffmpegEditor.getText().trim() : juce::String ("ffmpeg");
    settings.theme = theme;

    // 导出对话框里的背景图输入优先于主界面主题：
    // 填写了有效图片则本次导出使用背景图模式；输入为空且主题为背景图模式时回退到渐变，避免引用缺失文件。
    settings.theme.backgroundImage = background;

    if (background.existsAsFile())
        settings.theme.backgroundMode = Theme::BackgroundMode::image;
    else if (settings.theme.backgroundMode == Theme::BackgroundMode::image
             || (settings.theme.backgroundMode == Theme::BackgroundMode::video
                 && ! settings.theme.backgroundVideo.existsAsFile()))
        settings.theme.backgroundMode = Theme::BackgroundMode::gradient;

    settings.renderer = renderer.createClone();
    settings.format = format;

    switch (resolutionBox.getSelectedId())
    {
        case 1: settings.width = 1280; settings.height = 720; break;
        case 3: settings.width = 2560; settings.height = 1440; break;
        case 4: settings.width = 1080; settings.height = 1920; break;
        case 2:
        default: settings.width = 1920; settings.height = 1080; break;
    }

    settings.fps = fpsBox.getSelectedId() == 2 ? 60 : 30;

    switch (durationBox.getSelectedId())
    {
        case 2: settings.durationSeconds = 10.0; break;
        case 3: settings.durationSeconds = 30.0; break;
        case 4: settings.durationSeconds = 60.0; break;
        case 5: settings.durationSeconds = 120.0; break;
        case 1:
        default: settings.durationSeconds = 0.0; break;
    }

    lastDirectory = output.getParentDirectory();

    exporter = std::make_unique<VideoExporter>();

    if (! exporter->begin (std::move (settings)))
    {
        statusLabel.setText ("无法启动导出线程，请稍后重试。", juce::dontSendNotification);
        return;
    }

    wasExporting = true;
    progressValue = 0.0;
    progressBar.repaint();
    setControlsEnabled (false);
    startButton.setButtonText ("导出中...");
    statusLabel.setText ("正在导出，请稍候…", juce::dontSendNotification);
}

void ExportDialog::setControlsEnabled (bool shouldBeEnabled)
{
    outputEditor.setEnabled (shouldBeEnabled);
    browseOutputButton.setEnabled (shouldBeEnabled);
    backgroundEditor.setEnabled (shouldBeEnabled);
    browseBackgroundButton.setEnabled (shouldBeEnabled);
    clearBackgroundButton.setEnabled (shouldBeEnabled);
    resolutionBox.setEnabled (shouldBeEnabled);
    fpsBox.setEnabled (shouldBeEnabled);
    durationBox.setEnabled (shouldBeEnabled);
    formatBox.setEnabled (shouldBeEnabled);
    ffmpegEditor.setEnabled (shouldBeEnabled);
    startButton.setEnabled (shouldBeEnabled);
}

void ExportDialog::timerCallback()
{
    if (exporter == nullptr)
        return;

    if (exporter->isExporting())
    {
        progressValue = (double) exporter->getProgress();
        progressBar.repaint();

        statusLabel.setText ("正在导出… " + juce::String (juce::roundToInt (progressValue * 100.0f)) + "%",
                             juce::dontSendNotification);
        return;
    }

    if (wasExporting && exporter->hasFinished())
    {
        wasExporting = false;
        setControlsEnabled (true);
        startButton.setButtonText ("重新导出");

        if (exporter->wasSuccessful())
        {
            progressValue = 1.0;
            progressBar.repaint();
            statusLabel.setText ("导出完成：\n" + exporter->getOutputFile().getFullPathName(),
                                 juce::dontSendNotification);
        }
        else
        {
            statusLabel.setText ("导出失败：\n" + exporter->getErrorMessage(),
                                 juce::dontSendNotification);
        }
    }
}

} // namespace ms
