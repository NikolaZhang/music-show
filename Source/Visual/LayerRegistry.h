#pragma once

#include <JuceHeader.h>
#include "VisualizerLayer.h"
#include <functional>
#include <map>
#include <memory>

namespace ms
{

/** 可视化层工厂注册表，便于扩展新的效果类型。 */
class LayerRegistry
{
public:
    using Factory = std::function<std::unique_ptr<VisualizerLayer>()>;

    static LayerRegistry& getInstance();

    std::unique_ptr<VisualizerLayer> create (const juce::String& typeId) const;

    juce::StringArray getTypeIds() const;
    juce::StringArray getBuiltinTypeIds() const;
    juce::StringArray getCustomTypeIds() const;
    juce::String getDisplayName (const juce::String& typeId) const;

    /** 注册 / 注销自定义图层（例如用户保存的弹幕规则），typeId 相同的旧条目会被覆盖。 */
    void registerCustomLayer (const juce::String& typeId, const juce::String& displayName, Factory factory);
    void unregisterCustomLayer (const juce::String& typeId);
    bool isCustomTypeId (const juce::String& typeId) const;

private:
    LayerRegistry();

    struct Entry
    {
        juce::String displayName;
        std::function<std::unique_ptr<VisualizerLayer>()> factory;
        bool custom = false;
    };

    std::map<juce::String, Entry> entries;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayerRegistry)
};

} // namespace ms
