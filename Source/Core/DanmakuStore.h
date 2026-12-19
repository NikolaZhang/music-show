#pragma once

#include <JuceHeader.h>
#include "../Visual/DanmakuPattern.h"
#include <vector>

namespace ms
{

/**
    用户自定义弹幕规则的存储与注册中心。

    每个弹幕保存为 AppData/MusicShow/danmaku/<id>.json；
    加载 / 保存 / 删除时会同步在 LayerRegistry 中注册或注销对应的图层工厂（typeId = danmaku_<id>），
    因此保存后的弹幕会出现在「添加效果」画廊中，并可被预设与会话序列化。
*/
class DanmakuStore
{
public:
    static DanmakuStore& getInstance();

    /** 默认存储目录（AppData/MusicShow/danmaku）。 */
    static juce::File getDefaultDirectory();

    /** 由显示名称生成稳定的 ASCII 标识（相同名称得到相同 id，用于覆盖保存）。 */
    static juce::String sanitizeId (const juce::String& displayName);

    const std::vector<DanmakuPattern>& getPatterns() const noexcept { return patterns; }
    const DanmakuPattern* find (const juce::String& patternId) const;

    /** 保存（同名覆盖）并注册到 LayerRegistry。名称为空或写入失败时返回 false。 */
    bool savePattern (DanmakuPattern pattern);

    /** 删除规则文件并注销图层。 */
    bool deletePattern (const juce::String& patternId);

    /** 重新扫描存储目录（会先注销当前全部自定义弹幕图层）。 */
    void reload();

    /** 测试 / 自检用：覆盖存储目录并立即重新加载；传空 File 恢复默认目录。 */
    static void setStorageDirectoryOverride (const juce::File& directory);

private:
    DanmakuStore();

    juce::File getDirectory() const;
    void registerInRegistry (const DanmakuPattern& pattern);
    void sortPatterns();

    std::vector<DanmakuPattern> patterns;
    static juce::File storageOverride;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DanmakuStore)
};

} // namespace ms
