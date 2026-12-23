#include "DanmakuPattern.h"

namespace ms
{

namespace
{

DanmakuParameter numberParam (const char* id, const char* name, const char* tooltip,
                              float minValue, float maxValue, float defaultValue,
                              float step = 0.01f, const char* suffix = "")
{
    DanmakuParameter p;
    p.id = id;
    p.name = name;
    p.tooltip = tooltip;
    p.suffix = suffix;
    p.kind = DanmakuParameter::Kind::number;
    p.minValue = minValue;
    p.maxValue = maxValue;
    p.defaultValue = defaultValue;
    p.step = step;
    return p;
}

DanmakuParameter rangeParam (const char* id, const char* name, const char* tooltip,
                             float minValue, float maxValue,
                             float defaultLow, float defaultHigh, const char* suffix = "")
{
    DanmakuParameter p;
    p.id = id;
    p.name = name;
    p.tooltip = tooltip;
    p.suffix = suffix;
    p.kind = DanmakuParameter::Kind::range;
    p.minValue = minValue;
    p.maxValue = maxValue;
    p.defaultValue = defaultLow;
    p.defaultMaxValue = defaultHigh;
    p.step = 0.01f;
    return p;
}

DanmakuParameter toggleParam (const char* id, const char* name, const char* tooltip, bool defaultValue)
{
    DanmakuParameter p;
    p.id = id;
    p.name = name;
    p.tooltip = tooltip;
    p.kind = DanmakuParameter::Kind::toggle;
    p.minValue = 0.0f;
    p.maxValue = 1.0f;
    p.defaultValue = defaultValue ? 1.0f : 0.0f;
    return p;
}

DanmakuParameter choiceParam (const char* id, const char* name, const char* tooltip,
                              std::initializer_list<const char*> choices, int defaultIndex)
{
    DanmakuParameter p;
    p.id = id;
    p.name = name;
    p.tooltip = tooltip;
    p.kind = DanmakuParameter::Kind::choice;

    for (const auto* c : choices)
        p.choices.add (c);

    p.minValue = 0.0f;
    p.maxValue = (float) juce::jmax (0, p.choices.size() - 1);
    p.defaultValue = (float) defaultIndex;
    p.step = 1.0f;
    return p;
}

std::vector<DanmakuParameterGroup> buildSchema()
{
    std::vector<DanmakuParameterGroup> groups;

    // ---------------------------------------------------------------- 发射源
    {
        DanmakuParameterGroup g;
        g.id = "emitter";
        g.title = "发射源";
        g.subtitle = "发射源的位置与运动轨迹";
        g.params.push_back (choiceParam ("emitter", "轨迹",
            "发射源在画面中的移动方式：固定不动 / 圆周 / 水平往复 / 8 字 / 每次发射随机瞬移",
            { "固定", "圆周运动", "水平往复", "8 字轨迹", "随机瞬移" }, DanmakuEmitter::staticPoint));
        g.params.push_back (numberParam ("posX", "水平位置",
            "发射源的水平位置（0 = 最左，1 = 最右）", 0.0f, 1.0f, 0.5f));
        g.params.push_back (numberParam ("posY", "垂直位置",
            "发射源的垂直位置（0 = 顶部，1 = 底部）", 0.0f, 1.0f, 0.40f));
        g.params.push_back (numberParam ("moveRadius", "轨迹幅度",
            "圆周 / 往复 / 8 字轨迹的运动半径，随机瞬移的散布范围（相对画面高度）", 0.0f, 0.5f, 0.14f));
        g.params.push_back (numberParam ("moveSpeed", "轨迹速度",
            "轨迹运动的速度（圈 / 秒）", 0.02f, 2.0f, 0.30f));
        g.params.push_back (numberParam ("movePhase", "轨迹相位",
            "轨迹运动的起始角度", 0.0f, 360.0f, 0.0f, 1.0f, "°"));
        g.params.push_back (numberParam ("posJitter", "位置随机",
            "每次发射时发射源位置的随机偏移范围（相对画面高度）", 0.0f, 0.5f, 0.0f));
        groups.push_back (std::move (g));
    }

    // ---------------------------------------------------------------- 阵型
    {
        DanmakuParameterGroup g;
        g.id = "formation";
        g.title = "阵型";
        g.subtitle = "弹幕的几何排布与发射节奏";
        g.params.push_back (choiceParam ("formation", "阵型",
            "扇形 = 张角内均匀展开；全方位环 = 360° 一圈；单向螺旋 = 扇形每轮旋转；双向螺旋 = 两条反向旋转的螺旋臂；乱射 = 张角内随机方向",
            { "扇形", "全方位环", "单向螺旋", "双向螺旋", "乱射" }, DanmakuFormation::spiral));
        g.params.push_back (numberParam ("count", "每轮弹数",
            "每次发射的弹数（双向螺旋为每条臂的数量）", 1.0f, 48.0f, 5.0f, 1.0f));
        g.params.push_back (numberParam ("spread", "扩散角",
            "扇形 / 螺旋张开的扩散角度；全方位环固定为 360°；乱射为该角度内随机", 0.0f, 360.0f, 110.0f, 1.0f, "°"));
        g.params.push_back (numberParam ("angleStep", "每轮旋转",
            "螺旋与全方位的阵型每轮发射后整体旋转的角度（负值为反向）", -90.0f, 90.0f, 14.0f, 1.0f, "°"));
        g.params.push_back (numberParam ("rings", "多重环数",
            "每轮同时发射的同心环层数，外环速度更快", 1.0f, 4.0f, 1.0f, 1.0f));
        g.params.push_back (numberParam ("ringAngle", "环间错角",
            "相邻环之间旋转错开的角度", 0.0f, 180.0f, 30.0f, 1.0f, "°"));
        g.params.push_back (rangeParam ("interval", "发射间隔",
            "两次发射之间的时间间隔（随机区间）", 0.02f, 1.2f, 0.06f, 0.10f, "s"));
        groups.push_back (std::move (g));
    }

    // ---------------------------------------------------------------- 镜像
    {
        DanmakuParameterGroup g;
        g.id = "mirror";
        g.title = "镜像";
        g.subtitle = "关于可旋转的镜像轴对称生成孪生弹幕";
        g.params.push_back (toggleParam ("mirror", "镜像弹幕",
            "开启后每颗弹会额外生成一颗关于镜像轴对称的孪生弹（弹幕数量翻倍）", false));
        g.params.push_back (numberParam ("mirrorNormal", "法线角度",
            "镜像轴法线的方向：0° 为法线向右，镜像轴竖直（左右对称）；90° 为镜像轴水平（上下对称）。镜像轴经过发射源基准位置",
            0.0f, 360.0f, 0.0f, 1.0f, "°"));
        groups.push_back (std::move (g));
    }

    // ---------------------------------------------------------------- 方向
    {
        DanmakuParameterGroup g;
        g.id = "aim";
        g.title = "方向";
        g.subtitle = "基准方向、瞄准方式与角度抖动";
        g.params.push_back (choiceParam ("dirMode", "瞄准方式",
            "基准方向的确定方式：固定角度 / 朝向目标点（自机狙）/ 远离目标点 / 随机方向",
            { "固定角度", "朝向目标点", "远离目标点", "随机方向" }, DanmakuAim::fixedAngle));
        g.params.push_back (numberParam ("dirAngle", "基准角度",
            "固定角度模式的基准方向（0° 向右，90° 向下，顺时针）", 0.0f, 360.0f, 0.0f, 1.0f, "°"));
        g.params.push_back (numberParam ("targetX", "目标点 X",
            "目标点的水平位置，可用于模拟「自机狙」", 0.0f, 1.0f, 0.5f));
        g.params.push_back (numberParam ("targetY", "目标点 Y",
            "目标点的垂直位置（默认在画面底部中央，类似东方 Project 的自机）", 0.0f, 1.0f, 0.88f));
        g.params.push_back (numberParam ("angleJitter", "角度随机",
            "每颗弹的方向随机偏差（±该角度）", 0.0f, 180.0f, 0.0f, 1.0f, "°"));
        groups.push_back (std::move (g));
    }

    // ---------------------------------------------------------------- 运动
    {
        DanmakuParameterGroup g;
        g.id = "motion";
        g.title = "运动";
        g.subtitle = "弹体的飞行速度、弯曲、扩散与爆发节奏";
        g.params.push_back (rangeParam ("speed", "飞行速度",
            "弹体飞行速度（画面高度 / 秒，随机区间）", 0.04f, 1.2f, 0.26f, 0.36f));
        g.params.push_back (choiceParam ("motion", "轨迹形态",
            "弹体的运动轨迹：标准 = 直线 / 弯曲；波浪 = 沿飞行方向左右摆动前进；环绕 = 绕发射点螺旋外扩；反弹 = 碰到画面边缘反弹；回旋 = 飞出后减速折返发射点",
            { "标准", "波浪", "环绕", "反弹", "回旋" }, DanmakuMotion::standard));
        g.params.push_back (numberParam ("waveAmp", "轨迹幅度",
            "波浪轨迹的横向摆动幅度（相对画面高度）；仅「波浪」使用", 0.0f, 0.15f, 0.035f, 0.005f));
        g.params.push_back (numberParam ("waveFreq", "轨迹频率",
            "波浪 = 每秒摆动次数；环绕 = 每秒旋转圈数；其余轨迹不使用", 0.1f, 3.0f, 0.75f, 0.05f, "Hz"));
        g.params.push_back (numberParam ("accel", "加速度",
            "沿飞行方向的加速度：正值加速、负值减速直至悬停", -1.0f, 1.0f, 0.0f));
        g.params.push_back (numberParam ("bend", "弯曲旋转",
            "弹体飞行中转向的角速度，可让环形弹幕卷成漩涡", -180.0f, 180.0f, 0.0f, 1.0f, "°/s"));
        g.params.push_back (numberParam ("expand", "扩散膨胀",
            "弹体在飞行过程中逐渐变大的倍率（0 = 不变）", 0.0f, 2.0f, 0.15f));
        g.params.push_back (rangeParam ("life", "存活时长",
            "弹体的存活时间（随机区间）", 0.2f, 10.0f, 2.6f, 3.6f, "s"));
        g.params.push_back (numberParam ("burstTime", "发射时长",
            "每次爆发持续发射的时间（0 = 持续发射不停歇）", 0.0f, 12.0f, 0.0f, 0.1f, "s"));
        g.params.push_back (numberParam ("restTime", "间歇时长",
            "两次爆发之间的停歇时间（发射时长 > 0 时生效）", 0.0f, 6.0f, 0.6f, 0.05f, "s"));
        groups.push_back (std::move (g));
    }

    // ---------------------------------------------------------------- 外观
    {
        DanmakuParameterGroup g;
        g.id = "appearance";
        g.title = "外观";
        g.subtitle = "弹型、配色、辉光、拖尾与尺寸";
        g.params.push_back (choiceParam ("bullet", "弹型",
            "光弹 / 米弹（东方经典的长椭圆弹）/ 星弹 / 苦无 / 大玉（带环的大弹）",
            { "光弹", "米弹", "星弹", "苦无", "大玉" }, DanmakuBullet::rice));
        g.params.push_back (rangeParam ("size", "弹体大小",
            "弹体半径（以 720p 画面为基准的像素，随机区间）", 1.5f, 26.0f, 4.5f, 8.5f));
        g.params.push_back (numberParam ("colourRandom", "颜色随机",
            "每颗弹在主色与次色之间随机取色的程度（0 = 全部使用主色）", 0.0f, 1.0f, 0.15f));
        g.params.push_back (toggleParam ("gradient", "角度双色渐变",
            "按发射方向在主色与次色之间渐变（与图层「双色渐变」一致）", true));
        g.params.push_back (numberParam ("hueFlow", "色相流动",
            "颜色随时间沿色环流动的速度（0 = 不流动）", 0.0f, 1.0f, 0.12f));
        g.params.push_back (numberParam ("glow", "辉光强度",
            "弹体周围光晕的强度", 0.0f, 1.0f, 0.80f));
        g.params.push_back (numberParam ("trail", "拖尾长度",
            "弹体身后残影拖尾的长度与明显程度", 0.0f, 1.0f, 0.35f));
        g.params.push_back (numberParam ("spin", "自转速度",
            "星弹与大玉的自转速度（度 / 秒）", -720.0f, 720.0f, 0.0f, 1.0f, "°/s"));
        groups.push_back (std::move (g));
    }

    // ---------------------------------------------------------------- 音乐
    {
        DanmakuParameterGroup g;
        g.id = "music";
        g.title = "音乐";
        g.subtitle = "弹幕如何响应低音、响度与高频";
        g.params.push_back (numberParam ("bassSize", "低音律动",
            "弹体随低音鼓点膨胀与增亮的程度", 0.0f, 1.0f, 0.50f));
        g.params.push_back (toggleParam ("bassTrigger", "低音连射",
            "低音突变时额外追加一次发射（东方风格的「节拍弹」）", true));
        g.params.push_back (numberParam ("musicSpin", "随乐旋转",
            "整体阵型随音乐响度持续旋转的速度（度 / 秒，负值为反向）", -180.0f, 180.0f, 16.0f, 1.0f, "°/s"));
        g.params.push_back (numberParam ("trebleSparkle", "高频闪烁",
            "弹体辉光与内芯随高频闪烁的程度", 0.0f, 1.0f, 0.40f));
        groups.push_back (std::move (g));
    }

    return groups;
}

} // namespace

//==============================================================================
const std::vector<DanmakuParameterGroup>& DanmakuPattern::getSchema()
{
    static const auto schema = buildSchema();
    return schema;
}

const DanmakuParameter* DanmakuPattern::findParameter (const juce::String& paramId)
{
    for (const auto& group : getSchema())
        for (const auto& p : group.params)
            if (p.id == paramId)
                return &p;

    return nullptr;
}

DanmakuPattern DanmakuPattern::makeDefault()
{
    DanmakuPattern pattern;
    pattern.name = "星屑螺旋";
    pattern.colour = juce::Colour (0xff5cf2e0);
    pattern.colour2 = juce::Colour (0xff9d7bff);
    pattern.ensureDefaults();
    return pattern;
}

void DanmakuPattern::ensureDefaults()
{
    for (const auto& group : getSchema())
    {
        for (const auto& p : group.params)
        {
            if (params.find (p.id) == params.end())
                params[p.id] = p.defaultValue;

            if (p.kind == DanmakuParameter::Kind::range)
            {
                const auto upperId = maxId (p.id);

                if (params.find (upperId) == params.end())
                    params[upperId] = p.defaultMaxValue;
            }
        }
    }
}

float DanmakuPattern::get (const juce::String& paramId, float fallback) const
{
    const auto it = params.find (paramId);

    if (it != params.end())
        return it->second;

    if (const auto* def = findParameter (paramId))
        return def->defaultValue;

    return fallback;
}

void DanmakuPattern::set (const juce::String& paramId, float value)
{
    params[paramId] = value;
}

std::pair<float, float> DanmakuPattern::getRange (const juce::String& paramId) const
{
    const auto* def = findParameter (paramId);
    const auto fallbackLow = def != nullptr ? def->defaultValue : 0.0f;
    const auto fallbackHigh = def != nullptr ? def->defaultMaxValue : 1.0f;
    const auto low = get (paramId, fallbackLow);
    const auto high = get (maxId (paramId), fallbackHigh);
    return { juce::jmin (low, high), juce::jmax (low, high) };
}

void DanmakuPattern::setRange (const juce::String& paramId, float low, float high)
{
    params[paramId] = low;
    params[maxId (paramId)] = high;
}

//==============================================================================
juce::var DanmakuPattern::toJson() const
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty ("version", 1);
    obj->setProperty ("name", name);
    obj->setProperty ("colour", (juce::int64) colour.getARGB());
    obj->setProperty ("colour2", (juce::int64) colour2.getARGB());

    auto* paramsObj = new juce::DynamicObject();

    for (const auto& group : getSchema())
    {
        for (const auto& p : group.params)
        {
            paramsObj->setProperty (p.id, get (p.id));

            if (p.kind == DanmakuParameter::Kind::range)
                paramsObj->setProperty (maxId (p.id), get (maxId (p.id), p.defaultMaxValue));
        }
    }

    obj->setProperty ("params", juce::var (paramsObj));
    return juce::var (obj);
}

bool DanmakuPattern::fromJson (const juce::var& state)
{
    if (! state.isObject())
        return false;

    name = state.getProperty ("name", "").toString();

    if (state.hasProperty ("colour"))
        colour = juce::Colour ((juce::uint32) (juce::int64) state.getProperty ("colour", 0));

    if (state.hasProperty ("colour2"))
        colour2 = juce::Colour ((juce::uint32) (juce::int64) state.getProperty ("colour2", 0));

    params.clear();
    ensureDefaults();

    const auto& paramsVar = state.getProperty ("params", juce::var());

    if (paramsVar.isObject())
    {
        for (const auto& group : getSchema())
        {
            for (const auto& p : group.params)
            {
                if (paramsVar.hasProperty (p.id))
                    params[p.id] = (float) (double) paramsVar.getProperty (p.id, p.defaultValue);

                if (p.kind == DanmakuParameter::Kind::range)
                {
                    const auto upperId = maxId (p.id);

                    if (paramsVar.hasProperty (upperId))
                        params[upperId] = (float) (double) paramsVar.getProperty (upperId, p.defaultMaxValue);
                }
            }
        }
    }

    return true;
}

//==============================================================================
juce::String DanmakuPattern::describe() const
{
    const auto choiceLabel = [this] (const char* paramId) -> juce::String
    {
        const auto* def = findParameter (paramId);

        if (def == nullptr || def->choices.isEmpty())
            return {};

        const auto index = juce::jlimit (0, def->choices.size() - 1, getChoice (paramId));
        return def->choices[index];
    };

    const auto interval = getRange ("interval");
    const auto speed = getRange ("speed");
    const auto life = getRange ("life");

    juce::String text;
    text << "阵型：" << choiceLabel ("formation") << " · 弹型：" << choiceLabel ("bullet")
         << " · 每轮 " << (int) std::round (get ("count")) << " 发 × "
         << (int) std::round (get ("rings")) << " 环\n";
    text << "扩散角 " << juce::String (get ("spread"), 0) << "° · 每轮旋转 "
         << juce::String (get ("angleStep"), 0) << "° · 间隔 "
         << juce::String (interval.first, 2) << "~" << juce::String (interval.second, 2) << " s\n";
    if (getChoice ("motion") > DanmakuMotion::standard)
        text << "轨迹：" << choiceLabel ("motion") << " · ";

    text << "速度 " << juce::String (speed.first, 2) << "~" << juce::String (speed.second, 2)
         << " · 存活 " << juce::String (life.first, 1) << "~" << juce::String (life.second, 1)
         << " s · 弯曲 " << juce::String (get ("bend"), 0) << "°/s · 膨胀 "
         << juce::String (get ("expand"), 2) << "\n";
    text << "发射源：" << choiceLabel ("emitter") << "（"
         << juce::String ((int) std::round (get ("posX") * 100.0f)) << "%, "
         << juce::String ((int) std::round (get ("posY") * 100.0f)) << "%）· 瞄准："
         << choiceLabel ("dirMode") << " · 音乐：低音律动 "
         << juce::String ((int) std::round (get ("bassSize") * 100.0f)) << "%"
         << (getBool ("bassTrigger") ? " · 低音连射" : "")
         << (getBool ("mirror") ? " · 镜像（法线 " + juce::String ((int) std::round (get ("mirrorNormal"))) + "°）" : "");

    if (get ("burstTime") > 0.05f)
        text << " · 爆发 " << juce::String (get ("burstTime"), 1) << "s / 歇 "
             << juce::String (get ("restTime"), 1) << "s";

    return text;
}

bool operator== (const DanmakuPattern& a, const DanmakuPattern& b)
{
    return a.id == b.id && a.name == b.name
        && a.colour == b.colour && a.colour2 == b.colour2
        && a.params == b.params;
}

} // namespace ms
