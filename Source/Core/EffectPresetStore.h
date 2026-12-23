#pragma once

#include <JuceHeader.h>
#include "../Visual/VisualizerLayer.h"

namespace ms
{

/**
    按效果类型保存的图层参数配置（与整套外观预设相互独立）。

    每个效果类型对应一个文件：AppData/MusicShow/effect_presets/<typeId>.json，
    文件内按名称保存多份配置，每份配置包含颜色 / 渐变 / 不透明度 / 混合模式与全部参数
    （区间参数以 参数id#max 存上限）。添加同类型效果时可选择已保存的配置直接套用。
*/
class EffectPresetStore
{
public:
    /** 默认存储目录（AppData/MusicShow/effect_presets）。 */
    static juce::File getDirectory();

    /** 列出某个效果类型已保存的配置名（按名称排序）。 */
    static juce::StringArray listConfigs (const juce::String& typeId);

    /** 把图层的颜色 / 渐变 / 不透明度 / 混合模式与全部参数保存为命名配置；同名覆盖。 */
    static bool saveConfig (const juce::String& typeId, const juce::String& name, const VisualizerLayer& layer);

    /** 把指定配置套用到图层（不改变图层自定义名称与显隐状态）。 */
    static bool applyConfig (const juce::String& typeId, const juce::String& name, VisualizerLayer& layer);

    /** 删除指定配置；该类型没有剩余配置时同时删除配置文件。 */
    static bool deleteConfig (const juce::String& typeId, const juce::String& name);

    /** 图层可调外观（颜色 / 渐变 / 不透明度 / 混合模式 / 全部参数）的 JSON 编解码，外观预设共用同一字段格式。 */
    static juce::var settingsToJson (const VisualizerLayer& layer);
    static void applySettingsFromJson (const juce::var& settings, VisualizerLayer& layer);

    /** 测试 / 自检用：覆盖存储目录；传空 File 恢复默认目录。 */
    static void setStorageDirectoryOverride (const juce::File& directory);
};

} // namespace ms
