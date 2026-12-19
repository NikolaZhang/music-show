#include "DanmakuGame.h"
#include "CharacterSprite.h"
#include <algorithm>
#include <cmath>

namespace ms
{

namespace
{

constexpr float pi = juce::MathConstants<float>::pi;
constexpr float twoPi = juce::MathConstants<float>::twoPi;

juce::Font hudFont (float px, float size, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Microsoft YaHei UI", size * px,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

/** 绘制一颗阴阳玉（glowStrength 为 0 时只画本体，用于 HUD 小图标）。 */
void drawTaiji (juce::Graphics& g, float cx, float cy, float r, float rotation, float alpha, float glowStrength)
{
    if (alpha <= 0.002f || r <= 0.2f)
        return;

    const juce::Colour red (0xffef4a68);
    const juce::Colour white (0xfffdf8ff);

    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::rotation (rotation, cx, cy));

    // 直接把整体透明度乘进各颜色，避免 beginTransparencyLayer 分配离屏图层
    const float a = juce::jlimit (0.0f, 1.0f, alpha);

    // 外发光
    if (glowStrength > 0.001f)
    {
        const float glowR = r * 2.4f;
        juce::ColourGradient glow (juce::Colour (0xfff06a86).withAlpha (0.40f * glowStrength * a), cx, cy,
                                   juce::Colour (0xfff06a86).withAlpha (0.0f), cx + glowR, cy, true);
        g.setGradientFill (glow);
        g.fillEllipse (cx - glowR, cy - glowR, glowR * 2.0f, glowR * 2.0f);
    }

    // 白色底圆
    g.setColour (white.withAlpha (a));
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);

    // 红色右半
    juce::Path rightHalf;
    rightHalf.addPieSegment (cx - r, cy - r, r * 2.0f, r * 2.0f, 0.0f, pi, 0.0f);
    g.setColour (red.withAlpha (a));
    g.fillPath (rightHalf);

    // 上红下白两个小圆
    g.setColour (red.withAlpha (a));
    g.fillEllipse (cx - r * 0.5f, cy - r, r, r);
    g.setColour (white.withAlpha (a));
    g.fillEllipse (cx - r * 0.5f, cy, r, r);

    // 鱼眼
    g.setColour (white.withAlpha (a));
    g.fillEllipse (cx - r / 6.0f, cy - r * 0.5f - r / 6.0f, r / 3.0f, r / 3.0f);
    g.setColour (red.withAlpha (a));
    g.fillEllipse (cx - r / 6.0f, cy + r * 0.5f - r / 6.0f, r / 3.0f, r / 3.0f);

    // 轮廓
    g.setColour (juce::Colour (0xaaffb0c0).withMultipliedAlpha (a));
    g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, juce::jmax (0.8f, r * 0.13f));

    // 左上高光弧
    if (glowStrength > 0.001f && r > 3.0f)
    {
        juce::Path arc;
        arc.addCentredArc (cx, cy, r * 0.70f, r * 0.70f, 0.0f, -2.1f, -1.2f, true);
        g.setColour (juce::Colours::white.withAlpha (0.55f * a));
        g.strokePath (arc, juce::PathStrokeType (juce::jmax (0.9f, r * 0.15f),
                                                 juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

} // namespace

//==============================================================================
DanmakuDodgeInput DanmakuKeyboardInput::poll()
{
    const auto down = [] (int code) { return juce::KeyPress::isKeyCurrentlyDown (code); };

    const bool left  = down (juce::KeyPress::leftKey)  || down ('A');
    const bool right = down (juce::KeyPress::rightKey) || down ('D');
    const bool up    = down (juce::KeyPress::upKey)    || down ('W');
    const bool dn    = down (juce::KeyPress::downKey)  || down ('S');

    DanmakuDodgeInput input;
    input.moveX = (right ? 1.0f : 0.0f) - (left ? 1.0f : 0.0f);
    input.moveY = (dn ? 1.0f : 0.0f) - (up ? 1.0f : 0.0f);
    input.focus = juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown();

    const bool bombDown = down (juce::KeyPress::spaceKey) || down ('X');
    input.bombPressed = bombDown && ! bombWasDown;
    bombWasDown = bombDown;

    const bool restartDown = down ('R') || down (juce::KeyPress::returnKey);
    input.restartPressed = restartDown && ! restartWasDown;
    restartWasDown = restartDown;

    return input;
}

//==============================================================================
void DanmakuGame::setSettings (const DanmakuDodgeSettings& newSettings)
{
    const float speed = juce::jlimit (0.15f, 1.6f, newSettings.moveSpeed);
    const float hitbox = juce::jlimit (0.4f, 2.5f, newSettings.hitboxScale);
    const int maxL = juce::jlimit (1, 9, newSettings.maxLives);
    const int maxB = juce::jlimit (0, 9, newSettings.maxBombs);

    const bool live = ! needsReset && ! gameOver;

    if (live)
    {
        // 运行中调整残机 / 灵符上限时，按增量同步当前值
        if (maxL > settings.maxLives)
            lives += maxL - settings.maxLives;

        if (maxB > settings.maxBombs)
            bombs += maxB - settings.maxBombs;

        lives = juce::jlimit (1, maxL, lives);
        bombs = juce::jlimit (0, maxB, bombs);
    }

    settings.moveSpeed = speed;
    settings.hitboxScale = hitbox;
    settings.maxLives = maxL;
    settings.maxBombs = maxB;
}

void DanmakuGame::resetState (float aspect)
{
    playerPos = { aspect * 0.5f, 0.86f };
    lives = settings.maxLives;
    bombs = settings.maxBombs;
    graze = 0;
    hits = 0;
    clearedByBomb = 0;
    survivalTime = 0.0f;
    invulnerable = 1.0f;
    gameOver = false;
    gameOverTime = 0.0f;
    focusAmount = 0.0f;
    lean = 0.0f;
    hitFlash = 0.0f;
    grazeFlash = 0.0f;
    bombFlash = 0.0f;
    bombRadius = 0.0f;
    bombCentre = playerPos;
    sparks.clear();
    needsReset = false;
}

void DanmakuGame::reset (float aspect)
{
    clock = 0.0f;
    resetState (aspect);
}

void DanmakuGame::invalidate()
{
    needsReset = true;
    gameOver = false;
    hitFlash = 0.0f;
    grazeFlash = 0.0f;
    bombFlash = 0.0f;
    sparks.clear();
}

void DanmakuGame::spawnBurst (juce::Point<float> centre, int count, juce::Colour colour, float speed, float size)
{
    for (int i = 0; i < count; ++i)
    {
        const float angle = rng.nextFloat() * twoPi;
        const float v = speed * (0.35f + 0.9f * rng.nextFloat());

        Spark spark;
        spark.pos = centre;
        spark.vel = { std::cos (angle) * v, std::sin (angle) * v };
        spark.age = 0.0f;
        spark.life = 0.32f + rng.nextFloat() * 0.42f;
        spark.size = size * (0.55f + 0.75f * rng.nextFloat());
        spark.colour = colour;
        sparks.push_back (spark);
    }

    constexpr size_t maxSparks = 190;

    if (sparks.size() > maxSparks)
        sparks.erase (sparks.begin(), sparks.begin() + (std::ptrdiff_t) (sparks.size() - maxSparks));
}

void DanmakuGame::applyHit (DanmakuEngine& engine, float aspect)
{
    ++hits;
    --lives;
    hitFlash = 1.0f;
    grazeFlash = 0.0f;

    spawnBurst (playerPos, 30, juce::Colour (0xffff6a7a), 0.78f, 8.0f);
    spawnBurst (playerPos, 14, juce::Colours::white, 0.48f, 5.5f);

    // 清除自机周围一小圈弹幕，避免复活瞬间被连续命中
    engine.clearBullets (playerPos, 0.22f);

    if (lives <= 0)
    {
        lives = 0;
        gameOver = true;
        gameOverTime = 0.0f;
        invulnerable = 0.0f;
    }
    else
    {
        playerPos = { aspect * 0.5f, 0.86f };
        invulnerable = 2.4f;
    }
}

//==============================================================================
void DanmakuGame::update (float deltaSeconds, DanmakuEngine& engine, float aspect,
                          const DanmakuDodgeInput& input, const DanmakuPalette& palette,
                          bool cinematic)
{
    const float dt = juce::jlimit (0.0005f, 0.05f, deltaSeconds);
    const float safeAspect = juce::jmax (0.3f, aspect);

    clock += dt;

    // 各类闪光 / 冲击波衰减
    hitFlash = juce::jmax (0.0f, hitFlash - dt * 1.7f);
    grazeFlash = juce::jmax (0.0f, grazeFlash - dt * 3.6f);
    bombFlash = juce::jmax (0.0f, bombFlash - dt * 1.9f);
    bombRadius += dt * 1.45f;

    // 火花粒子
    for (auto& spark : sparks)
    {
        spark.age += dt;
        spark.pos.x += spark.vel.x * dt;
        spark.pos.y += spark.vel.y * dt;
        const float damping = juce::jmax (0.0f, 1.0f - 2.4f * dt);
        spark.vel.x *= damping;
        spark.vel.y *= damping;
    }

    sparks.erase (std::remove_if (sparks.begin(), sparks.end(),
                                  [] (const Spark& spark) { return spark.age >= spark.life; }),
                  sparks.end());

    if (cinematic)
    {
        // 离线 / 导出渲染：自机停在下方待机，不响应按键、不受伤害、不显示 HUD
        needsReset = true;
        gameOver = false;
        playerPos = { safeAspect * 0.5f, 0.86f + 0.006f * std::sin (clock * 1.25f) };
        focusAmount += (0.0f - focusAmount) * juce::jmin (1.0f, dt * 8.0f);
        lean += (0.0f - lean) * juce::jmin (1.0f, dt * 8.0f);
        return;
    }

    if (needsReset)
    {
        clock = 0.0f;
        resetState (safeAspect);
    }

    if (input.restartPressed)
    {
        engine.reset();
        clock = 0.0f;
        resetState (safeAspect);
        return;
    }

    if (gameOver)
    {
        gameOverTime += dt;
        focusAmount += (0.0f - focusAmount) * juce::jmin (1.0f, dt * 10.0f);
        lean += (0.0f - lean) * juce::jmin (1.0f, dt * 10.0f);
        return;
    }

    survivalTime += dt;
    invulnerable = juce::jmax (0.0f, invulnerable - dt);

    // ---- 移动 ----
    float mx = juce::jlimit (-1.0f, 1.0f, input.moveX);
    float my = juce::jlimit (-1.0f, 1.0f, input.moveY);
    const float len = std::sqrt (mx * mx + my * my);

    if (len > 1.0f)
    {
        mx /= len;
        my /= len;
    }

    const bool focus = input.focus;
    const float speed = settings.moveSpeed * (focus ? 0.40f : 1.0f);
    playerPos.x += mx * speed * dt;
    playerPos.y += my * speed * dt;

    const float marginX = 0.024f;
    playerPos.x = juce::jlimit (marginX, safeAspect - marginX, playerPos.x);
    playerPos.y = juce::jlimit (0.06f, 0.955f, playerPos.y);

    focusAmount += ((focus ? 1.0f : 0.0f) - focusAmount) * juce::jmin (1.0f, dt * 12.0f);
    lean += (mx * 0.075f - lean) * juce::jmin (1.0f, dt * 9.0f);

    // ---- 灵击（空格 / X）----
    if (input.bombPressed && bombs > 0)
    {
        --bombs;
        clearedByBomb += engine.clearBullets();
        bombFlash = 1.0f;
        bombRadius = 0.05f;
        bombCentre = playerPos;
        invulnerable = juce::jmax (invulnerable, 1.6f);
        spawnBurst (playerPos, 26, palette.primary.brighter (0.35f), 0.62f, 7.5f);
        spawnBurst (playerPos, 14, juce::Colours::white, 0.42f, 5.5f);
    }

    // ---- 被弹 / 擦弹判定 ----
    const auto collision = engine.collidePlayer (playerPos, getHitboxRadius(), grazeRadius, invulnerable <= 0.0f);

    if (collision.grazeGained > 0)
    {
        graze += collision.grazeGained;
        grazeFlash = juce::jmin (1.0f, grazeFlash + 0.24f + 0.12f * (float) collision.grazeGained);
        spawnBurst (playerPos, 4, juce::Colours::white.interpolatedWith (palette.primary, 0.3f), 0.26f, 4.5f);
    }

    if (collision.hit)
        applyHit (engine, safeAspect);
}

//==============================================================================
void DanmakuGame::renderHud (juce::Graphics& g, float w, float h, float px, float hintAlpha) const
{
    const float iconSize = 6.4f * px;
    const float iconStep = 16.5f * px;
    const float pillPad = 14.0f * px;
    const int totalIcons = settings.maxLives + settings.maxBombs;
    const float statsW = 192.0f * px;
    const float pillH = 34.0f * px;
    const float pillW = juce::jmin (w - 20.0f * px,
                                    pillPad * 2.0f + (float) totalIcons * iconStep + 8.0f * px + statsW);
    const juce::Rectangle<float> pill ((w - pillW) * 0.5f, 12.0f * px, pillW, pillH);

    g.setColour (juce::Colour (0xc40b1322));
    g.fillRoundedRectangle (pill, pillH * 0.5f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (pill.reduced (0.5f), pillH * 0.5f, 1.0f * px);

    const float midY = pill.getCentreY();
    float cursorX = pill.getX() + pillPad;

    // 残机（心形）
    for (int i = 0; i < settings.maxLives; ++i)
    {
        const float cxi = cursorX + iconSize;
        juce::Path heart;
        heart.startNewSubPath (cxi, midY + iconSize * 0.72f);
        heart.cubicTo (cxi - iconSize * 1.16f, midY - iconSize * 0.08f,
                       cxi - iconSize * 0.66f, midY - iconSize * 0.98f, cxi, midY - iconSize * 0.38f);
        heart.cubicTo (cxi + iconSize * 0.66f, midY - iconSize * 0.98f,
                       cxi + iconSize * 1.16f, midY - iconSize * 0.08f, cxi, midY + iconSize * 0.72f);
        heart.closeSubPath();

        if (i < lives)
        {
            g.setColour (juce::Colour (0xffff5c7a));
            g.fillPath (heart);
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.fillEllipse (cxi - iconSize * 0.62f, midY - iconSize * 0.52f, iconSize * 0.34f, iconSize * 0.26f);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.fillPath (heart);
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.strokePath (heart, juce::PathStrokeType (juce::jmax (1.0f, 1.1f * px)));
        }

        cursorX += iconStep;
    }

    // 灵符（小阴阳玉）
    for (int i = 0; i < settings.maxBombs; ++i)
    {
        const float cxi = cursorX + iconSize;
        const float r = 5.4f * px;

        if (i < bombs)
        {
            drawTaiji (g, cxi, midY, r, 0.0f, 1.0f, 0.0f);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.fillEllipse (cxi - r, midY - r, r * 2.0f, r * 2.0f);
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.drawEllipse (cxi - r, midY - r, r * 2.0f, r * 2.0f, juce::jmax (1.0f, 1.1f * px));
        }

        cursorX += iconStep;
    }

    // 右侧统计文字
    const int totalSeconds = (int) survivalTime;
    juce::String timeText;
    timeText << juce::String (totalSeconds / 60).paddedLeft ('0', 2) << ":"
             << juce::String (totalSeconds % 60).paddedLeft ('0', 2);

    juce::String stats;
    stats << "擦弹 " << graze << "  ·  被弹 " << hits << "  ·  " << timeText;

    const juce::Rectangle<float> statsArea (pill.getRight() - pillPad - statsW, pill.getY(), statsW, pillH);
    g.setColour (juce::Colour (0xffdbe5f7));
    g.setFont (hudFont (px, 12.5f));
    g.drawFittedText (stats, statsArea.toNearestInt(), juce::Justification::centredRight, 1, 0.72f);

    // 操作提示
    if (hintAlpha > 0.002f)
    {
        const juce::String hint ("方向键 / WASD 移动  ·  Shift 低速  ·  空格 / X 灵击  ·  R 重开");
        const float hintH = 28.0f * px;
        const float hintW = juce::jmin (w - 24.0f * px, 456.0f * px);
        const juce::Rectangle<float> hintBox ((w - hintW) * 0.5f, h - hintH - 14.0f * px, hintW, hintH);

        g.setColour (juce::Colour (0xaa0b1322).withMultipliedAlpha (hintAlpha));
        g.fillRoundedRectangle (hintBox, hintH * 0.5f);
        g.setColour (juce::Colours::white.withAlpha (0.10f * hintAlpha));
        g.drawRoundedRectangle (hintBox.reduced (0.5f), hintH * 0.5f, 1.0f * px);

        g.setColour (juce::Colour (0xffcfdcf2).withMultipliedAlpha (hintAlpha));
        g.setFont (hudFont (px, 12.0f));
        g.drawFittedText (hint, hintBox.toNearestInt(), juce::Justification::centred, 1, 0.70f);
    }
}

void DanmakuGame::renderGameOver (juce::Graphics& g, float w, float h, float px) const
{
    const float fade = juce::jlimit (0.0f, 1.0f, (gameOverTime - 0.2f) / 0.5f);

    if (fade <= 0.002f)
        return;

    g.setColour (juce::Colours::black.withAlpha (0.44f * fade));
    g.fillRect (0.0f, 0.0f, w, h);

    const float cardW = juce::jmin (w - 36.0f * px, 440.0f * px);
    const float cardH = 192.0f * px;
    const juce::Rectangle<float> card ((w - cardW) * 0.5f, (h - cardH) * 0.5f, cardW, cardH);

    g.setColour (juce::Colour (0xe80b1322).withMultipliedAlpha (fade));
    g.fillRoundedRectangle (card, 16.0f * px);
    g.setColour (juce::Colour (0xffff5c7a).withAlpha (0.55f * fade));
    g.drawRoundedRectangle (card.reduced (0.5f), 16.0f * px, 1.5f * px);

    // 标题
    g.setColour (juce::Colour (0xffff6b81).withMultipliedAlpha (fade));
    g.setFont (hudFont (px, 30.0f, true));
    g.drawText ("满身疮痍",
                card.withTrimmedTop (16.0f * px).withHeight (44.0f * px),
                juce::Justification::centred, false);

    g.setColour (juce::Colour (0xff93a6c4).withMultipliedAlpha (fade));
    g.setFont (hudFont (px, 11.5f, true));
    g.drawText ("G A M E   O V E R",
                card.withTrimmedTop (60.0f * px).withHeight (16.0f * px),
                juce::Justification::centred, false);

    // 分隔线
    g.setColour (juce::Colours::white.withAlpha (0.12f * fade));
    g.fillRect (card.getX() + 28.0f * px, card.getY() + 84.0f * px,
                card.getWidth() - 56.0f * px, 1.0f * px);

    const int totalSeconds = (int) survivalTime;
    juce::String timeText;
    timeText << juce::String (totalSeconds / 60).paddedLeft ('0', 2) << ":"
             << juce::String (totalSeconds % 60).paddedLeft ('0', 2);

    juce::String line;
    line << "擦弹 " << graze << "    被弹 " << hits << "    存活 " << timeText;

    g.setColour (juce::Colour (0xffe6edf9).withMultipliedAlpha (fade));
    g.setFont (hudFont (px, 14.5f));
    g.drawFittedText (line, card.withTrimmedTop (94.0f * px).withHeight (24.0f * px).toNearestInt(),
                      juce::Justification::centred, 1, 0.72f);

    juce::String sub;
    sub << "灵击清除 " << clearedByBomb << " 颗弹幕";
    g.setColour (juce::Colour (0xff9fb0cc).withMultipliedAlpha (fade));
    g.setFont (hudFont (px, 12.0f));
    g.drawText (sub, card.withTrimmedTop (120.0f * px).withHeight (18.0f * px),
                juce::Justification::centred, false);

    // 重开提示（呼吸闪烁）
    const float pulse = 0.72f + 0.28f * std::sin (clock * 5.0f);
    g.setColour (juce::Colour (0xffffd6de).withMultipliedAlpha (fade * pulse));
    g.setFont (hudFont (px, 14.0f, true));
    g.drawText ("按 R 或 Enter 重新开始",
                card.withTrimmedTop (152.0f * px).withHeight (26.0f * px),
                juce::Justification::centred, false);
}

//==============================================================================
void DanmakuGame::render (juce::Graphics& g, int width, int height,
                          const DanmakuPalette& palette, bool cinematic) const
{
    if (width <= 0 || height <= 0)
        return;

    const float w = (float) width;
    const float h = (float) height;
    const float px = juce::jlimit (0.6f, 2.6f, h / 720.0f);

    // ------------------------------------------------------------ 1. 灵击冲击波
    if (! cinematic && bombFlash > 0.002f)
    {
        const float bx = bombCentre.x * h;
        const float by = bombCentre.y * h;
        const float radius = bombRadius * h;

        // 屏幕泛光
        g.setColour (palette.primary.brighter (0.35f).withAlpha (0.12f * bombFlash));
        g.fillRect (0.0f, 0.0f, w, h);

        // 中心光晕
        const float halo = juce::jmin (radius, h * 1.05f);

        if (halo > 2.0f)
        {
            juce::ColourGradient glow (palette.primary.brighter (0.4f).withAlpha (0.26f * bombFlash), bx, by,
                                       palette.primary.withAlpha (0.0f), bx + halo, by, true);
            g.setGradientFill (glow);
            g.fillEllipse (bx - halo, by - halo, halo * 2.0f, halo * 2.0f);
        }

        // 扩散圆环
        for (int ring = 0; ring < 3; ++ring)
        {
            const float rr = juce::jmax (1.0f, radius * (1.0f - 0.16f * (float) ring));
            const float ringAlpha = juce::jlimit (0.0f, 1.0f, bombFlash * (ring == 0 ? 0.9f : 0.42f));
            const auto ringColour = juce::Colours::white.interpolatedWith (palette.primary, (float) ring * 0.5f);

            g.setColour (ringColour.withAlpha (ringAlpha));
            g.drawEllipse (bx - rr, by - rr, rr * 2.0f, rr * 2.0f, (ring == 0 ? 3.2f : 1.8f) * px);
        }
    }

    // ------------------------------------------------------------ 2. 自机
    const float spriteH = 0.0775f * h;
    const float spriteW = spriteH * CharacterSprite::logicalWidth / CharacterSprite::logicalHeight;
    const float cx = playerPos.x * h;
    const float cy = playerPos.y * h;

    if (! gameOver)
    {
        const float bob = std::sin (clock * 5.2f) * 0.0028f * h;

        // 脚底阴影
        const float feetY = cy + spriteH * (1.0f - CharacterSprite::anchorY) + bob * 0.4f;
        g.setColour (juce::Colours::black.withAlpha (0.36f));
        g.fillEllipse (cx - spriteW * 0.36f, feetY - spriteW * 0.075f, spriteW * 0.72f, spriteW * 0.15f);

        // 自机灵光
        {
            const float auraR = spriteW * (1.20f + 0.10f * focusAmount);
            const float pulse = 0.72f + 0.28f * std::sin (clock * 3.4f);
            const auto auraColour = palette.primary.withAlpha ((0.16f + 0.12f * focusAmount) * pulse);
            juce::ColourGradient aura (auraColour, cx, cy,
                                       palette.primary.withAlpha (0.0f), cx + auraR, cy, true);
            g.setGradientFill (aura);
            g.fillEllipse (cx - auraR, cy - auraR, auraR * 2.0f, auraR * 2.0f);
        }

        // 环绕的阴阳玉
        {
            const float orbitR = spriteW * 0.80f * (1.0f - 0.24f * focusAmount);
            const float orbitY = cy - spriteH * 0.03f;
            const float orbR = 0.0059f * h;
            const float spin = clock * (2.1f + 1.1f * focusAmount);

            for (int i = 0; i < 2; ++i)
            {
                const float angle = spin * (i == 0 ? 1.0f : 1.18f) + pi * (float) i;
                const float ox = cx + std::cos (angle) * orbitR;
                const float oy = orbitY + std::sin (angle) * orbitR * 0.55f;
                drawTaiji (g, ox, oy, orbR, -angle * 1.6f, 0.96f, 1.0f);
            }
        }

        // 立绘
        {
            float spriteAlpha = 1.0f;

            if (invulnerable > 0.0f && std::fmod (clock, 0.18f) < 0.06f)
                spriteAlpha = 0.42f;

            const juce::Rectangle<float> dest (cx - spriteW * CharacterSprite::anchorX,
                                               cy - spriteH * CharacterSprite::anchorY + bob,
                                               spriteW, spriteH);
            const float sink = 0.012f * spriteH * focusAmount;

            juce::Graphics::ScopedSaveState state (g);
            const float pivotX = cx;
            const float pivotY = dest.getBottom() - spriteH * 0.06f;
            g.addTransform (juce::AffineTransform::rotation (lean, pivotX, pivotY));
            CharacterSprite::draw (g, dest.translated (0.0f, sink), spriteAlpha);
        }

        // 判定点标记
        {
            const float hitR = getHitboxRadius() * h;
            const float markerAlpha = 0.62f + 0.38f * focusAmount;

            // 外圈旋转弧（低速时更亮）
            const float arcR = hitR * 2.35f + 1.0f * px;
            const float spin = clock * 1.9f;

            for (int i = 0; i < 3; ++i)
            {
                const float a0 = spin + twoPi * (float) i / 3.0f;
                juce::Path arc;
                arc.addCentredArc (cx, cy, arcR, arcR, 0.0f, a0, a0 + 0.82f, true);
                g.setColour (juce::Colours::white.withAlpha (0.46f * markerAlpha));
                g.strokePath (arc, juce::PathStrokeType (1.7f * px, juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
            }

            // 红色判定环
            const float ringR = hitR * (1.30f + 0.35f * focusAmount);
            g.setColour (juce::Colour (0xffff4d6a).withAlpha (0.80f * markerAlpha));
            g.drawEllipse (cx - ringR, cy - ringR, ringR * 2.0f, ringR * 2.0f, 1.6f * px);

            // 白色判定点
            g.setColour (juce::Colour (0xfffff4f7));
            g.fillEllipse (cx - hitR, cy - hitR, hitR * 2.0f, hitR * 2.0f);
            g.setColour (juce::Colour (0xffff4d6a).withAlpha (0.92f));
            g.drawEllipse (cx - hitR, cy - hitR, hitR * 2.0f, hitR * 2.0f, 1.1f * px);
        }

        // 无敌护盾
        if (invulnerable > 0.0f)
        {
            const float shieldR = spriteW * 0.64f;
            const float shieldAlpha = 0.22f + 0.14f * std::sin (clock * 13.0f);
            g.setColour (juce::Colours::white.withAlpha (juce::jmax (0.0f, shieldAlpha)));
            g.drawEllipse (cx - shieldR, cy - shieldR * 1.04f, shieldR * 2.0f, shieldR * 2.08f, 1.5f * px);

            // 剩余无敌时间弧
            const float remain = juce::jlimit (0.0f, 1.0f, invulnerable / 2.4f);
            juce::Path timerArc;
            timerArc.addCentredArc (cx, cy, shieldR + 3.0f * px, (shieldR + 3.0f * px) * 1.04f, 0.0f,
                                    -pi, -pi + twoPi * remain, true);
            g.setColour (palette.primary.brighter (0.3f).withAlpha (0.65f));
            g.strokePath (timerArc, juce::PathStrokeType (2.0f * px, juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));
        }

        // 擦弹波纹
        if (grazeFlash > 0.01f)
        {
            const float gr = grazeRadius * h * (1.0f + (1.0f - grazeFlash) * 0.40f);
            g.setColour (juce::Colours::white.interpolatedWith (palette.primary, 0.35f).withAlpha (0.55f * grazeFlash));
            g.drawEllipse (cx - gr, cy - gr, gr * 2.0f, gr * 2.0f, 2.0f * px);
        }
    }

    // ------------------------------------------------------------ 3. 火花粒子
    for (const auto& spark : sparks)
    {
        const float t = juce::jlimit (0.0f, 1.0f, spark.age / juce::jmax (0.01f, spark.life));
        const float fade = (1.0f - t) * (1.0f - t);
        const float sx = spark.pos.x * h;
        const float sy = spark.pos.y * h;
        const float r = juce::jmax (0.7f, spark.size * px * (0.45f + 0.55f * (1.0f - t)));

        g.setColour (spark.colour.withAlpha (0.30f * fade));
        g.fillEllipse (sx - r * 2.1f, sy - r * 2.1f, r * 4.2f, r * 4.2f);

        g.setColour (spark.colour.withMultipliedAlpha (0.95f * fade));
        g.fillEllipse (sx - r, sy - r, r * 2.0f, r * 2.0f);
    }

    if (cinematic)
        return;

    // ------------------------------------------------------------ 4. 被弹红晕
    if (hitFlash > 0.002f)
    {
        const auto red = juce::Colour (0xffff2c4a);
        juce::ColourGradient vignette (red.withAlpha (0.0f), w * 0.5f, h * 0.5f,
                                       red.withAlpha (0.46f * hitFlash), 0.0f, 0.0f, true);
        g.setGradientFill (vignette);
        g.fillRect (0.0f, 0.0f, w, h);
    }

    // ------------------------------------------------------------ 5. HUD / 提示 / 结算
    float hintAlpha = 0.0f;

    if (! gameOver && clock < 8.0f)
        hintAlpha = juce::jlimit (0.0f, 1.0f, (8.0f - clock) / 1.2f);

    renderHud (g, w, h, px, hintAlpha);

    if (gameOver)
        renderGameOver (g, w, h, px);
}

} // namespace ms
