#pragma once

#include <JuceHeader.h>
#include "DanmakuPattern.h"
#include "Core/AnalysisFrame.h"
#include <array>
#include <vector>

namespace ms
{

/** 弹幕渲染配色（来自图层主色 / 次色 / 双色渐变开关，编辑器预览直接使用规则自身配色）。 */
struct DanmakuPalette
{
    juce::Colour primary { 0xff5cf2e0 };
    juce::Colour secondary { 0xff9d7bff };
    bool gradient = true;
};

/**
    东方 Project 风格弹幕引擎：按 DanmakuPattern 规则模拟并绘制弹幕。

    坐标采用「舞台单位」：1 单位 = 画面高度，x ∈ [0, 宽高比]，y ∈ [0, 1]，
    角度以弧度计（0 向右，顺时针）。因此同一规则在不同分辨率下保持一致的构图。
*/
class DanmakuEngine
{
public:
    static constexpr int poolCapacity = 1600;
    static constexpr int trailCapacity = 12;

    DanmakuEngine();

    void setPattern (const DanmakuPattern& newPattern);
    const DanmakuPattern& getPattern() const noexcept { return pattern; }

    /** 自机与弹体的碰撞检测结果（舞台单位）。 */
    struct PlayerCollision
    {
        bool hit = false;     // 是否被弹（仅 hitTestEnabled 为 true 时检测）
        int grazeGained = 0;  // 本次新增的擦弹数（每颗弹只计一次）
    };

    /** 清空弹体、时钟与随机种子（重播时得到一致的演化）。 */
    void reset();

    /** 推进模拟：deltaSeconds 秒，音频数据来自 frame。 */
    void update (float deltaSeconds, const AnalysisFrame& frame, int width, int height);

    /** 绘制当前全部弹体（坐标按 width / height 映射）。 */
    void render (juce::Graphics& g, int width, int height, const DanmakuPalette& palette) const;

    /**
        检测自机（中心 center、判定半径 hitRadius、擦弹半径 grazeRadius，均为舞台单位）与全部弹体的碰撞。
        每颗弹只计一次擦弹；hitTestEnabled 为 false 时（无敌时间）只计擦弹不判被弹。
    */
    PlayerCollision collidePlayer (juce::Point<float> center, float hitRadius, float grazeRadius,
                                   bool hitTestEnabled);

    /** 清除以 center 为圆心、radius 为半径（舞台单位）内的弹体并返回数量；radius < 0 表示清除全部。 */
    int clearBullets (juce::Point<float> center = {}, float radius = -1.0f);

    int getActiveCount() const noexcept { return activeCount; }
    float getClock() const noexcept { return clock; }

    /** 调试 / 测试：最近一次 update 使用的发射源位置（舞台单位）。 */
    juce::Point<float> getEmitterStagePosition() const noexcept { return { emitterX, emitterY }; }

private:
    struct Bullet
    {
        float x = 0.0f, y = 0.0f;         // 舞台坐标
        float vx = 0.0f, vy = 0.0f;       // 舞台单位 / 秒
        float heading = 0.0f;             // 当前朝向（弧度）
        float speed = 0.0f;
        float age = 0.0f;
        float life = 1.0f;
        float size = 4.0f;                // 720p 基准半径（像素）
        float angleT = 0.0f;              // 发射方向归一化 0..1（角度渐变用）
        float randomT = 0.0f;             // 每颗弹固定随机数
        float phase = 0.0f;               // 自转 / 摆动初相
        float accel = 0.0f;
        float bend = 0.0f;
        float expand = 0.0f;
        float flash = 0.0f;               // 刚发射时的爆闪 1 → 0
        float spinMul = 1.0f;             // 镜像孪生弹为 -1，反转自转方向
        // 轨迹形态用状态（标准 / 波浪 / 环绕 / 反弹 / 回旋）
        float originX = 0.0f, originY = 0.0f;    // 发射点（环绕中心 / 回旋起点）
        float baseDirX = 1.0f, baseDirY = 0.0f;  // 初始发射方向单位向量（回旋往返轴）
        float orbitRadius = 0.0f;                // 环绕轨迹当前半径
        float orbitAngle = 0.0f;                 // 环绕轨迹当前极角
        float waveOffset = 0.0f;                 // 波浪轨迹当前横向偏移（计算增量位移）
        float trailTimer = 0.0f;                 // 拖尾采样计时（按时间间隔采样，与帧率无关）
        bool active = false;
        bool grazed = false;              // 是否已被自机擦弹计分
        std::array<juce::Point<float>, trailCapacity> trail {};
        int trailHead = 0;
        int trailCount = 0;
    };

    void computeEmitter (float aspect);
    void fireShot (float aspect, float frameBass);
    Bullet* acquireBullet();
    /** 弹体在舞台单位下的视觉半径（与 render 的半径计算保持一致，供碰撞检测使用）。 */
    float bulletStageRadius (const Bullet& bullet) const noexcept;

    DanmakuPattern pattern;
    std::vector<Bullet> pool;
    juce::Random random { 0x5eed1e };
    int writeCursor = 0;
    int activeCount = 0;

    float clock = 0.0f;
    float emitTimer = 0.0f;
    int emissionIndex = 0;
    bool wasFiring = true;
    float dirDrift = 0.0f;
    float bassCooldown = 0.0f;
    float bassFlash = 0.0f;
    float smoothedBass = 0.0f;
    float smoothedLevel = 0.0f;
    float smoothedTreble = 0.0f;
    float emitterX = 0.5f;
    float emitterY = 0.4f;
};

} // namespace ms
