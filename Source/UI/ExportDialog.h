#pragma once

#include <JuceHeader.h>
#include "../Export/VideoExporter.h"

namespace ms
{

class ExportDialog final : public juce::Component,
                           private juce::Timer
{
public:
    ExportDialog (const juce::File& audioFile,
                  VisualizerRenderer& renderer,
                  const Theme& theme,
                  const juce::File& lastDirectory);
    ~ExportDialog() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void browseOutput();
    void browseBackground();
    void startExport();
    void setControlsEnabled (bool shouldBeEnabled);

    juce::File audioFile;
    VisualizerRenderer& renderer;
    Theme theme;
    juce::File lastDirectory;

    juce::Label titleLabel;
    juce::Label audioLabel;
    juce::Label outputLabel;
    juce::TextEditor outputEditor;
    juce::TextButton browseOutputButton { "浏览..." };
    juce::Label backgroundLabel;
    juce::TextEditor backgroundEditor;
    juce::TextButton browseBackgroundButton { "选择..." };
    juce::TextButton clearBackgroundButton { "清除" };
    juce::Label resolutionLabel;
    juce::ComboBox resolutionBox;
    juce::Label fpsLabel;
    juce::ComboBox fpsBox;
    juce::Label durationLabel;
    juce::ComboBox durationBox;
    juce::Label formatLabel;
    juce::ComboBox formatBox;
    juce::Label ffmpegLabel;
    juce::TextEditor ffmpegEditor;
    juce::Label hintLabel;
    double progressValue = 0.0;
    juce::ProgressBar progressBar { progressValue };
    juce::Label statusLabel;
    juce::TextButton startButton { "开始导出" };
    juce::TextButton closeButton { "关闭" };

    std::unique_ptr<VideoExporter> exporter;
    std::unique_ptr<juce::FileChooser> fileChooser;
    bool wasExporting = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExportDialog)
};

} // namespace ms
