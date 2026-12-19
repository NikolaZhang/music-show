#pragma once

#include <JuceHeader.h>
#include "Theme.h"
#include "../Visual/VisualizerRenderer.h"

namespace ms
{

/** 把当前主题与图层序列化为 JSON，并从 JSON 恢复。负责自动加载最近一次的会话以及命名预设。 */
class PresetStore
{
public:
    PresetStore();

    /** 用户级预设目录（AppData/Roaming/MusicShow/presets）。 */
    static juce::File getPresetsDirectory();
    static juce::File getLastSessionFile();

    /** 主题与图层共同打包成 JSON。 */
    static juce::var toJson (const Theme& theme, const VisualizerRenderer& renderer);
    static bool fromJson (const juce::var& state, Theme& theme, VisualizerRenderer& renderer);

    /** 保存命名预设。同名会被覆盖。 */
    bool savePreset (const juce::String& name, const Theme& theme, const VisualizerRenderer& renderer);

    /** 加载命名预设到给定目标。 */
    bool loadPreset (const juce::String& name, Theme& theme, VisualizerRenderer& renderer);

    /** 删除命名预设。 */
    bool deletePreset (const juce::String& name);

    /** 列出全部预设名。 */
    juce::StringArray listPresets() const;

    /** 保存/读取 last_session.json，启动时自动恢复。 */
    bool saveLastSession (const Theme& theme, const VisualizerRenderer& renderer);
    bool loadLastSession (Theme& theme, VisualizerRenderer& renderer);

private:
    static juce::File fileForPreset (const juce::String& name);
};

} // namespace ms
