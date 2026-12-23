#pragma once

#include "../VisualizerLayer.h"
#include <cstdint>

namespace ms
{

class SpectrumBarsLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "spectrum_bars"; }
    juce::String getDisplayName() const override { return "频谱柱状图"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff4dd0e1); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    std::vector<float> peaks;
};

class WaveformLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "waveform"; }
    juce::String getDisplayName() const override { return "波形图"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff7c4dff); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;
};

class RadialSpectrumLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "radial_spectrum"; }
    juce::String getDisplayName() const override { return "圆形频谱"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xffffb74d); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    float rotation = 0.0f;
};

class ParticleLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "particles"; }
    juce::String getDisplayName() const override { return "粒子星云"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff69f0ae); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    struct Particle
    {
        float x = 0.5f, y = 0.5f;
        float vx = 0.0f, vy = 0.0f;
        float jitterSpeed = 0.5f;  // 0~1，个体速度在区间内的位置
        float jitterSize = 0.5f;   // 0~1，个体大小在区间内的位置
        float jitterColour = 0.5f; // 0~1，个体颜色在双色区间内的位置
        float phase = 0.0f;
    };

    std::vector<Particle> particles;
    void resetParticles (int count);
};

class SpectrumCurveLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "spectrum_curve"; }
    juce::String getDisplayName() const override { return "频谱曲线"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xffff80ab); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;
};

class FireworksLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "fireworks"; }
    juce::String getDisplayName() const override { return "烟花"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xffffd166); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    static constexpr int trailCapacity = 7;
    static constexpr int poolCapacity = 900;

    struct Particle
    {
        float x = 0.0f, y = 0.0f;
        float vx = 0.0f, vy = 0.0f;
        float life = 0.0f;
        float maxLife = 1.0f;
        float flash = 0.0f;
        float sizeFactor = 1.0f;
        float colourJitter = 0.5f;
        juce::Point<float> trail[trailCapacity];
        int trailHead = 0;
        int trailCount = 0;
        bool active = false;
    };

    std::vector<Particle> pool;
    juce::Random random { 20240517 };
    float smoothedBass = 0.0f;
    float cooldown = 0.0f;

    void ensurePool();
    void launch (const VisualContext& context, int particleCount);
};

/** 对称频谱：左右镜像的柱状频谱，视觉上更平衡，适合居中构图。 */
class MirrorSpectrumLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "mirror_spectrum"; }
    juce::String getDisplayName() const override { return "对称频谱"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff82b1ff); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    std::vector<float> peaks;
};

/** 频谱瀑布：把 spectrum 沿时间滚动堆叠为 spectrogram。 */
class SpectrogramWaterfallLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "spectrogram_waterfall"; }
    juce::String getDisplayName() const override { return "频谱瀑布"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff5c6bc0); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    static constexpr int historyRows = 96;
    static constexpr int historyCols = 96;
    std::vector<float> history; // historyRows * historyCols
    int historyPos = 0;
    float lastInserted = 0.0f;
};

/** 3D 频谱墙：给柱状图加上水平旋转与深度透视。 */
class SpectrumWall3DLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "spectrum_wall_3d"; }
    juce::String getDisplayName() const override { return "3D 频谱墙"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff26c6da); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    std::vector<float> peaks;
    float rotation = 0.0f;
};

/** 低音脉冲波纹：bass 越过阈值时从中心扩散一圈同心水波。 */
class BassPulseRippleLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "bass_pulse_ripple"; }
    juce::String getDisplayName() const override { return "低音脉冲波纹"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xffab47bc); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    struct Ripple
    {
        float born = 0.0f;
        float strength = 0.0f;
    };

    std::vector<Ripple> ripples;
    float smoothedBass = 0.0f;
    float lastTrigger = -10.0f;
};

/** 几何网格形变：全屏网格，顶点被邻近频谱驱动上下起伏。 */
class MeshGridLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "mesh_grid"; }
    juce::String getDisplayName() const override { return "几何网格"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff66bb6a); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;
};

/** 粒子云频谱：粒子汇聚成频谱外形，鼓点时散开。 */
class ParticleCloudSpectrumLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "particle_cloud_spectrum"; }
    juce::String getDisplayName() const override { return "粒子云频谱"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xffff7043); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    struct CloudParticle
    {
        float x = 0.0f, y = 0.0f;   // 当前位置（0~1 归一化）
        float vx = 0.0f, vy = 0.0f;
        float homeX = 0.0f, homeY = 0.0f;
        float jitterSize = 0.5f;    // 0~1，大小随机位置
        float jitterSpeed = 0.5f;   // 0~1，速度随机位置
        float jitterColour = 0.5f;  // 0~1，颜色随机位置
        float jitterSpread = 0.5f;  // 0~1，纵向散布位置
    };

    std::vector<CloudParticle> particles;
    juce::Random random { 1337 };
    int lastCount = 0;
    float explosion = 0.0f;
    float smoothedBass = 0.0f;

    void ensureParticles (int count);
};

/** 示波器利萨茹：波形采样两两配对成 XY 轨迹，带荧光余晖感。 */
class LissajousScopeLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "lissajous_scope"; }
    juce::String getDisplayName() const override { return "示波器利萨茹"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff69f0ae); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    float rotation = 0.0f;
    float smoothedGain = 1.0f;
};

/** 频谱山脉：历史频谱轮廓层叠成山脉，随音乐向观众滚动。 */
class SpectrumMountainsLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "spectrum_mountains"; }
    juce::String getDisplayName() const override { return "频谱山脉"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xffb0bec5); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    static constexpr int historyCols = 128;
    static constexpr int historyRows = 40;

    std::vector<float> history; // historyRows * historyCols 环形缓冲
    int historyPos = 0;
    float insertTimer = 0.0f;
};

/** 万花筒：频谱驱动的花瓣按 N 向镜像旋转，形成曼陀罗；支持随机位置的多实例布局。 */
class KaleidoscopeLayer final : public VisualizerLayer
{
public:
    struct MultiInstance
    {
        juce::Point<float> centre;
        float radius = 0.0f; // 保守外接圆半径（含描边辉光与抗锯齿余量）
        float scale = 1.0f;
        float phase = 0.0f;
    };

    juce::String getTypeId() const override { return "kaleidoscope"; }
    juce::String getDisplayName() const override { return "万花筒"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xffce93d8); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;
    void copySettingsFrom (const VisualizerLayer& other) override;

    /** 最近一次多实例渲染使用的布局（供自检 / 调试）。 */
    const std::vector<MultiInstance>& getMultiInstances() const noexcept { return layoutCache.instances; }

private:
    struct LayoutSignature
    {
        int width = 0;
        int height = 0;
        int count = 0;
        float baseRadius = 0.0f;
        float petalLength = 0.0f;
        float thickness = 0.0f;
        float bassPulse = 0.0f;

        bool operator== (const LayoutSignature&) const = default;
    };

    struct LayoutCache
    {
        LayoutSignature signature;
        std::vector<MultiInstance> instances;
        bool valid = false;
    };

    void ensureMultiLayout (int width, int height, int count, float baseRadius, float petalLength,
                            float thickness, float bassPulse);

    float rotation = 0.0f;
    std::uint64_t layoutSeed = 0;
    bool multiActive = false;
    LayoutCache layoutCache;
};

/** 音频丝带：横贯屏幕的飘带，宽度随频谱包络起伏。 */
class AudioRibbonLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "audio_ribbon"; }
    juce::String getDisplayName() const override { return "音频丝带"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff4fc3f7); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;
};

/** 声波星球：3D 线框球，表面被频谱顶起、随低音膨胀。 */
class SoundSphereLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "sound_sphere"; }
    juce::String getDisplayName() const override { return "声波星球"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff7986cb); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

private:
    float rotation = 0.0f;
};

} // namespace ms
