#pragma once

#include <JuceHeader.h>
#include "DanmakuEngine.h"
#include <vector>

namespace ms
{

/** 一次更新使用的自机输入（由键盘轮询或自测脚本提供）。 */
struct DanmakuDodgeInput
{
    float moveX = 0.0f;          // -1 左 .. +1 右
    float moveY = 0.0f;          // -1 上 .. +1 下
    bool focus = false;          // 低速移动（Shift）
    bool bombPressed = false;    // 本帧触发灵击（空格 / X）
    bool restartPressed = false; // 本帧触发重开（R / Enter）
};

/** 轮询系统键盘：方向键 / WASD 移动，Shift 低速，空格 / X 灵击，R / Enter 重开。 */
class DanmakuKeyboardInput
{
public:
    DanmakuDodgeInput poll();

private:
    bool bombWasDown = false;
    bool restartWasDown = false;
};

/** 躲避玩法参数（对应 DanmakuLayer 的层参数）。 */
struct DanmakuDodgeSettings
{
    float moveSpeed = 0.62f;  // 自机速度（舞台单位 / 秒）
    float hitboxScale = 1.0f; // 判定点大小倍率
    int maxLives = 3;         // 残机数
    int maxBombs = 2;         // 灵符数
};

/**
    东方 Project 风格的自机躲避玩法：移动、判定、擦弹、灵击、残机与结算界面。

    所有坐标为「舞台单位」（1 单位 = 画面高度，x ∈ [0, 宽高比]，y ∈ [0, 1]），
    与 DanmakuEngine 保持一致。cinematic 为 true 时（离线 / 导出渲染）自机只待机，
    不响应输入、不受伤害，也不绘制 HUD 与结算界面。
*/
class DanmakuGame
{
public:
    static constexpr float baseHitRadius = 0.0036f; // 自机判定点半径（舞台单位）
    static constexpr float grazeRadius = 0.050f;    // 擦弹判定半径（舞台单位）

    void setSettings (const DanmakuDodgeSettings& newSettings);
    const DanmakuDodgeSettings& getSettings() const noexcept { return settings; }

    /** 重置为初始状态（满残机、满灵符、自机回到下方中央、1 秒出生无敌）。 */
    void reset (float aspect);

    /** 使下一帧自动重置（用于切换玩法 / 播放进度跳转后重新开始）。 */
    void invalidate();

    /** 推进一帧玩法逻辑。 */
    void update (float deltaSeconds, DanmakuEngine& engine, float aspect,
                 const DanmakuDodgeInput& input, const DanmakuPalette& palette,
                 bool cinematic);

    /** 在弹幕之上绘制自机、特效、HUD 与结算界面。 */
    void render (juce::Graphics& g, int width, int height,
                 const DanmakuPalette& palette, bool cinematic) const;

    juce::Point<float> getPlayerPosition() const noexcept { return playerPos; }
    bool isGameOver() const noexcept { return gameOver; }
    bool isInvulnerable() const noexcept { return invulnerable > 0.0f && ! gameOver; }
    float getInvulnerableTime() const noexcept { return invulnerable; }
    bool isFocused() const noexcept { return focusAmount > 0.5f; }
    float getFocusAmount() const noexcept { return focusAmount; }
    float getHitboxRadius() const noexcept { return baseHitRadius * settings.hitboxScale; }
    int getLives() const noexcept { return lives; }
    int getBombs() const noexcept { return bombs; }
    int getGraze() const noexcept { return graze; }
    int getHits() const noexcept { return hits; }
    int getClearedByBomb() const noexcept { return clearedByBomb; }
    float getSurvivalTime() const noexcept { return survivalTime; }
    float getClock() const noexcept { return clock; }
    float getHitFlash() const noexcept { return hitFlash; }

private:
    struct Spark
    {
        juce::Point<float> pos; // 舞台单位
        juce::Point<float> vel; // 舞台单位 / 秒
        float age = 0.0f;
        float life = 0.5f;
        float size = 6.0f;      // 720p 基准半径（像素）
        juce::Colour colour;
    };

    void resetState (float aspect);
    void applyHit (DanmakuEngine& engine, float aspect);
    void spawnBurst (juce::Point<float> centre, int count, juce::Colour colour, float speed, float size);
    void renderHud (juce::Graphics& g, float w, float h, float px, float hintAlpha) const;
    void renderGameOver (juce::Graphics& g, float w, float h, float px) const;

    DanmakuDodgeSettings settings;
    juce::Point<float> playerPos { 0.888f, 0.86f };
    float clock = 0.0f;
    float survivalTime = 0.0f;
    float invulnerable = 0.0f;
    float gameOverTime = 0.0f;
    int lives = 3;
    int bombs = 2;
    int graze = 0;
    int hits = 0;
    int clearedByBomb = 0;
    bool gameOver = false;
    bool needsReset = true;
    float focusAmount = 0.0f;
    float lean = 0.0f;
    float hitFlash = 0.0f;
    float grazeFlash = 0.0f;
    float bombFlash = 0.0f;
    float bombRadius = 0.0f;
    juce::Point<float> bombCentre {};
    std::vector<Spark> sparks;
    juce::Random rng { 0x71a3c9 };
};

} // namespace ms
