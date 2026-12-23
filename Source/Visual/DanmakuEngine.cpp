#include "DanmakuEngine.h"
#include <cmath>

namespace ms
{

namespace
{

constexpr float pi = juce::MathConstants<float>::pi;
constexpr float twoPi = juce::MathConstants<float>::twoPi;

inline float wrapTwoPi (float angle)
{
    return std::fmod (std::fmod (angle, twoPi) + twoPi, twoPi);
}

/** 镜像轴：经过发射源基准位置 (ax, ay)，法线方向 (nx, ny) 为 mirrorNormal 角度。 */
struct MirrorAxis
{
    bool enabled = false;
    float ax = 0.0f, ay = 0.0f;
    float nx = 1.0f, ny = 0.0f;
};

MirrorAxis makeMirrorAxis (const DanmakuPattern& pattern, float aspect)
{
    MirrorAxis m;
    m.enabled = pattern.getBool ("mirror");
    m.ax = pattern.get ("posX") * aspect;
    m.ay = pattern.get ("posY");
    const float normal = juce::degreesToRadians (pattern.get ("mirrorNormal"));
    m.nx = std::cos (normal);
    m.ny = std::sin (normal);
    return m;
}

juce::Point<float> mirrorPoint (const MirrorAxis& m, float x, float y)
{
    const float d = (x - m.ax) * m.nx + (y - m.ay) * m.ny;
    return { x - 2.0f * d * m.nx, y - 2.0f * d * m.ny };
}

float mirrorAngle (const MirrorAxis& m, float angle)
{
    const float dx = std::cos (angle);
    const float dy = std::sin (angle);
    const float d = dx * m.nx + dy * m.ny;
    return std::atan2 (dy - 2.0f * d * m.ny, dx - 2.0f * d * m.nx);
}

} // namespace

//==============================================================================
DanmakuEngine::DanmakuEngine()
{
    pool.resize ((size_t) poolCapacity);
}

void DanmakuEngine::setPattern (const DanmakuPattern& newPattern)
{
    pattern = newPattern;
    pattern.ensureDefaults();
}

void DanmakuEngine::reset()
{
    for (auto& b : pool)
        b.active = false;

    random.setSeed (0x5eed1e);
    writeCursor = 0;
    activeCount = 0;
    clock = 0.0f;
    emitTimer = 0.0f;
    emissionIndex = 0;
    wasFiring = true;
    dirDrift = 0.0f;
    bassCooldown = 0.0f;
    bassFlash = 0.0f;
    smoothedBass = 0.0f;
    smoothedLevel = 0.0f;
    smoothedTreble = 0.0f;
}

//==============================================================================
DanmakuEngine::Bullet* DanmakuEngine::acquireBullet()
{
    Bullet* oldest = nullptr;
    float oldestRemain = 2.0f;

    for (int attempt = 0; attempt < poolCapacity; ++attempt)
    {
        const int index = (writeCursor + attempt) % poolCapacity;
        auto& candidate = pool[(size_t) index];

        if (! candidate.active)
        {
            writeCursor = (index + 1) % poolCapacity;
            return &candidate;
        }

        const float remain = (candidate.life - candidate.age) / juce::jmax (0.01f, candidate.life);

        if (remain < oldestRemain)
        {
            oldestRemain = remain;
            oldest = &candidate;
        }
    }

    // 池已满：回收剩余寿命最短的弹体
    if (oldest != nullptr)
        writeCursor = (int) (oldest - pool.data() + 1) % poolCapacity;

    return oldest;
}

//==============================================================================
void DanmakuEngine::computeEmitter (float aspect)
{
    const auto px = pattern.get ("posX") * aspect;
    const auto py = pattern.get ("posY");
    const auto radius = juce::jmax (0.0f, pattern.get ("moveRadius"));
    const auto phase = juce::degreesToRadians (pattern.get ("movePhase"))
                     + clock * pattern.get ("moveSpeed") * twoPi;

    float x = px;
    float y = py;

    switch (pattern.getChoice ("emitter"))
    {
        case DanmakuEmitter::circle:
            x += radius * std::cos (phase);
            y += radius * std::sin (phase);
            break;

        case DanmakuEmitter::sweep:
            x += radius * std::sin (phase);
            break;

        case DanmakuEmitter::figure8:
            x += radius * std::sin (phase);
            y += radius * 0.5f * std::sin (phase * 2.0f);
            break;

        case DanmakuEmitter::randomJump:
        case DanmakuEmitter::staticPoint:
        default:
            break;
    }

    emitterX = x;
    emitterY = y;
}

void DanmakuEngine::fireShot (float aspect, float /*frameBass*/)
{
    const int formation = pattern.getChoice ("formation");
    const int count = juce::jlimit (1, 48, (int) std::round (pattern.get ("count")));
    const float spreadRad = juce::degreesToRadians (juce::jlimit (0.0f, 360.0f, pattern.get ("spread")));
    const float stepRad = juce::degreesToRadians (pattern.get ("angleStep"));
    const float ringAngleRad = juce::degreesToRadians (pattern.get ("ringAngle"));
    const int rings = juce::jlimit (1, 4, (int) std::round (pattern.get ("rings")));
    const float jitterRad = juce::degreesToRadians (juce::jlimit (0.0f, 180.0f, pattern.get ("angleJitter")));
    const auto speedRange = pattern.getRange ("speed");
    const auto lifeRange = pattern.getRange ("life");
    const auto sizeRange = pattern.getRange ("size");
    const float accel = pattern.get ("accel") * 0.42f;
    const float bendRad = juce::degreesToRadians (pattern.get ("bend"));
    const float expand = juce::jmax (0.0f, pattern.get ("expand"));

    // ---- 本次发射的发射点 ----
    const int emitterMode = pattern.getChoice ("emitter");
    const float jitter = juce::jmax (0.0f, pattern.get ("posJitter"));
    float shotX = emitterX;
    float shotY = emitterY;

    if (emitterMode == DanmakuEmitter::randomJump)
    {
        const float radius = juce::jmax (0.0f, pattern.get ("moveRadius"));
        shotX = pattern.get ("posX") * aspect + (random.nextFloat() * 2.0f - 1.0f) * radius;
        shotY = pattern.get ("posY") + (random.nextFloat() * 2.0f - 1.0f) * radius * 0.9f;
        emitterX = shotX;
        emitterY = shotY;
    }
    else if (jitter > 0.0001f)
    {
        shotX += (random.nextFloat() * 2.0f - 1.0f) * jitter;
        shotY += (random.nextFloat() * 2.0f - 1.0f) * jitter;
    }

    // ---- 基准方向 ----
    float baseDir = juce::degreesToRadians (pattern.get ("dirAngle"));
    const int aimMode = pattern.getChoice ("dirMode");

    if (aimMode == DanmakuAim::towardTarget || aimMode == DanmakuAim::awayFromTarget)
    {
        const float targetX = pattern.get ("targetX") * aspect;
        const float targetY = pattern.get ("targetY");
        baseDir = std::atan2 (targetY - shotY, targetX - shotX);

        if (aimMode == DanmakuAim::awayFromTarget)
            baseDir += pi;
    }
    else if (aimMode == DanmakuAim::randomDirection)
    {
        baseDir = random.nextFloat() * twoPi;
    }

    baseDir += dirDrift;

    const auto mirror = makeMirrorAxis (pattern, aspect);

    const auto spawn = [&] (float rawAngle, float speedMul)
    {
        const float angle = rawAngle + (random.nextFloat() * 2.0f - 1.0f) * jitterRad;

        // 随机量只掷一次，由本体与镜像孪生弹共享，保证开启镜像不会扰动原有随机序列
        const float baseSpeed = speedRange.first + (speedRange.second - speedRange.first) * random.nextFloat();
        const float speed = juce::jlimit (0.0f, 3.0f, baseSpeed * speedMul);
        const float life = juce::jmax (0.15f, lifeRange.first + (lifeRange.second - lifeRange.first) * random.nextFloat());
        const float size = juce::jlimit (1.0f, 32.0f, sizeRange.first + (sizeRange.second - sizeRange.first) * random.nextFloat());
        const float randomT = random.nextFloat();
        const float phase = random.nextFloat() * twoPi;

        const auto create = [&] (float x, float y, float heading, float bendSign, float spinMul)
        {
            Bullet* bullet = acquireBullet();

            if (bullet == nullptr)
                return;

            const bool wasActive = bullet->active;

            bullet->x = x;
            bullet->y = y;
            bullet->heading = heading;
            bullet->speed = speed;
            bullet->vx = std::cos (heading) * speed;
            bullet->vy = std::sin (heading) * speed;
            bullet->age = 0.0f;
            bullet->life = life;
            bullet->size = size;
            bullet->angleT = juce::jlimit (0.0f, 0.9999f, wrapTwoPi (heading) / twoPi);
            bullet->randomT = randomT;
            bullet->phase = phase;
            bullet->accel = accel;
            bullet->bend = bendRad * bendSign;
            bullet->expand = expand;
            bullet->spinMul = spinMul;
            bullet->flash = 1.0f;
            bullet->originX = x;
            bullet->originY = y;
            bullet->baseDirX = std::cos (heading);
            bullet->baseDirY = std::sin (heading);
            bullet->orbitRadius = 0.0f;
            bullet->orbitAngle = heading;
            bullet->waveOffset = 0.0f;
            bullet->trailTimer = 0.0f;
            bullet->trailHead = 0;
            bullet->trailCount = 1;
            bullet->trail[0] = { bullet->x, bullet->y };
            bullet->active = true;
            bullet->grazed = false;

            if (! wasActive)
                ++activeCount;
        };

        create (shotX, shotY, angle, 1.0f, 1.0f);

        if (mirror.enabled)
        {
            const auto twin = mirrorPoint (mirror, shotX, shotY);
            create (twin.x, twin.y, mirrorAngle (mirror, angle), -1.0f, -1.0f);
        }
    };

    const float armOffset = stepRad * (float) emissionIndex;

    for (int ring = 0; ring < rings; ++ring)
    {
        const float ringOffset = ringAngleRad * (float) ring;
        const float speedMul = 1.0f + 0.26f * (float) ring;

        switch (formation)
        {
            case DanmakuFormation::fan:
                for (int i = 0; i < count; ++i)
                {
                    const float t = count > 1 ? (float) i / (float) (count - 1) - 0.5f : 0.0f;
                    spawn (baseDir + ringOffset + spreadRad * t, speedMul);
                }
                break;

            case DanmakuFormation::ring:
                for (int i = 0; i < count; ++i)
                    spawn (baseDir + armOffset + ringOffset + twoPi * (float) i / (float) count, speedMul);
                break;

            case DanmakuFormation::spiral:
                for (int i = 0; i < count; ++i)
                {
                    const float t = count > 1 ? (float) i / (float) (count - 1) - 0.5f : 0.0f;
                    spawn (baseDir + armOffset + ringOffset + spreadRad * t, speedMul);
                }
                break;

            case DanmakuFormation::doubleSpiral:
                for (int arm = 0; arm < 2; ++arm)
                {
                    const float center = arm == 0 ? (baseDir + armOffset)
                                                  : (baseDir + pi - armOffset);
                    for (int i = 0; i < count; ++i)
                    {
                        const float t = count > 1 ? (float) i / (float) (count - 1) - 0.5f : 0.0f;
                        spawn (center + ringOffset + spreadRad * t, speedMul);
                    }
                }
                break;

            case DanmakuFormation::scatter:
            default:
                for (int i = 0; i < count; ++i)
                    spawn (baseDir + ringOffset + (random.nextFloat() - 0.5f) * spreadRad, speedMul);
                break;
        }
    }
}

//==============================================================================
void DanmakuEngine::update (float deltaSeconds, const AnalysisFrame& frame, int width, int height)
{
    if (width <= 0 || height <= 0 || pool.empty())
        return;

    const float dt = juce::jlimit (0.0005f, 0.05f, deltaSeconds);
    const float aspect = (float) width / (float) height;

    clock += dt;
    bassFlash = juce::jmax (0.0f, bassFlash - dt * 4.5f);

    const float bass = juce::jlimit (0.0f, 1.0f, frame.bass);
    const float level = juce::jlimit (0.0f, 1.0f, frame.level);
    const float treble = juce::jlimit (0.0f, 1.0f, frame.treble);
    const float bassBefore = smoothedBass;

    smoothedBass += (bass - smoothedBass) * juce::jmin (1.0f, dt * 7.0f);
    smoothedLevel += (level - smoothedLevel) * juce::jmin (1.0f, dt * 5.0f);
    smoothedTreble += (treble - smoothedTreble) * juce::jmin (1.0f, dt * 9.0f);

    // 整体阵型随音乐响度缓慢旋转
    dirDrift += juce::degreesToRadians (pattern.get ("musicSpin")) * (0.25f + 0.75f * smoothedLevel) * dt;

    computeEmitter (aspect);

    // ---- 爆发 / 间歇循环 ----
    const float burstTime = juce::jmax (0.0f, pattern.get ("burstTime"));
    const float restTime = juce::jmax (0.0f, pattern.get ("restTime"));
    bool firing = true;

    if (burstTime > 0.01f)
    {
        const float cycle = burstTime + restTime;
        const float cyclePos = cycle > 0.0f ? std::fmod (clock, cycle) : 0.0f;
        firing = cyclePos < burstTime;
    }

    if (firing && ! wasFiring)
    {
        emitTimer = 0.0f;
        emissionIndex = 0;
    }

    wasFiring = firing;

    if (firing)
    {
        emitTimer -= dt;
        int guard = 0;

        while (emitTimer <= 0.0f && guard++ < 8)
        {
            fireShot (aspect, bass);
            ++emissionIndex;

            const auto interval = pattern.getRange ("interval");
            emitTimer += juce::jmax (0.02f, interval.first + (interval.second - interval.first) * random.nextFloat());
        }
    }
    else
    {
        emitTimer = 0.0f;
    }

    // ---- 低音突变触发额外一次发射（节拍弹） ----
    bassCooldown -= dt;

    if (pattern.getBool ("bassTrigger") && bassCooldown <= 0.0f
        && bass > 0.12f && (bass - bassBefore) > 0.045f)
    {
        fireShot (aspect, bass);
        ++emissionIndex;
        bassCooldown = 0.24f;
        bassFlash = 1.0f;
    }

    // ---- 弹体运动 ----
    const float margin = 0.18f;
    const float maxX = aspect + margin;
    const int motionMode = pattern.getChoice ("motion");
    const float waveAmp = juce::jlimit (0.0f, 0.2f, pattern.get ("waveAmp"));
    const float waveFreq = juce::jlimit (0.05f, 4.0f, pattern.get ("waveFreq"));
    constexpr float trailSampleInterval = 0.03f;

    for (auto& bullet : pool)
    {
        if (! bullet.active)
            continue;

        bullet.age += dt;

        if (bullet.age >= bullet.life)
        {
            bullet.active = false;
            --activeCount;
            continue;
        }

        if (motionMode == DanmakuMotion::boomerang)
        {
            // 回旋：沿初始方向做一次「飞出 → 减速 → 折返」的简谐往返，始终经过发射点
            const float t = juce::jlimit (0.0f, 1.0f, bullet.age / bullet.life);
            const float distance = (bullet.speed * bullet.life / pi) * std::sin (pi * t);
            const float velocity = bullet.speed * std::cos (pi * t);

            bullet.x = bullet.originX + bullet.baseDirX * distance;
            bullet.y = bullet.originY + bullet.baseDirY * distance;
            bullet.vx = bullet.baseDirX * velocity;
            bullet.vy = bullet.baseDirY * velocity;
            bullet.heading = velocity >= 0.0f ? std::atan2 (bullet.baseDirY, bullet.baseDirX)
                                              : std::atan2 (-bullet.baseDirY, -bullet.baseDirX);
        }
        else
        {
            const bool changedMotion = bullet.accel != 0.0f || bullet.bend != 0.0f;

            if (changedMotion)
            {
                if (bullet.accel != 0.0f)
                    bullet.speed = juce::jmax (0.0f, bullet.speed + bullet.accel * dt);

                if (bullet.bend != 0.0f && motionMode != DanmakuMotion::orbit)
                    bullet.heading += bullet.bend * dt;

                bullet.vx = std::cos (bullet.heading) * bullet.speed;
                bullet.vy = std::sin (bullet.heading) * bullet.speed;
            }

            switch (motionMode)
            {
                case DanmakuMotion::wave:
                {
                    // 波浪：在基准速度上叠加垂直于飞行方向的简谐摆动（用增量位移避免轨迹漂移）
                    bullet.x += bullet.vx * dt;
                    bullet.y += bullet.vy * dt;

                    const float offset = bullet.spinMul * waveAmp
                                       * std::sin (twoPi * waveFreq * bullet.age + bullet.phase);
                    const float delta = offset - bullet.waveOffset;

                    if (std::abs (delta) > 1.0e-7f && bullet.speed > 1.0e-4f)
                    {
                        const float inv = 1.0f / bullet.speed;
                        bullet.x += -bullet.vy * inv * delta;
                        bullet.y +=  bullet.vx * inv * delta;
                    }

                    bullet.waveOffset = offset;
                    break;
                }

                case DanmakuMotion::orbit:
                {
                    // 环绕：绕发射点做半径不断外扩的螺旋（轨迹频率 = 每秒旋转圈数，镜像孪生弹反向旋转）
                    const float omega = twoPi * waveFreq * bullet.spinMul;
                    bullet.orbitRadius += bullet.speed * dt;
                    bullet.orbitAngle += omega * dt;

                    const float ca = std::cos (bullet.orbitAngle);
                    const float sa = std::sin (bullet.orbitAngle);
                    const float r = bullet.orbitRadius;
                    const float tangential = r * omega;

                    bullet.x = bullet.originX + ca * r;
                    bullet.y = bullet.originY + sa * r;
                    bullet.vx = bullet.speed * ca - tangential * sa;
                    bullet.vy = bullet.speed * sa + tangential * ca;
                    bullet.heading = std::atan2 (bullet.vy, bullet.vx);
                    break;
                }

                case DanmakuMotion::bounce:
                {
                    // 反弹：碰到画面四条边时反射方向，直到寿命结束
                    bullet.x += bullet.vx * dt;
                    bullet.y += bullet.vy * dt;
                    bool bounced = false;

                    if (bullet.x < 0.0f) { bullet.x = -bullet.x; bullet.vx = -bullet.vx; bounced = true; }
                    else if (bullet.x > aspect) { bullet.x = 2.0f * aspect - bullet.x; bullet.vx = -bullet.vx; bounced = true; }

                    if (bullet.y < 0.0f) { bullet.y = -bullet.y; bullet.vy = -bullet.vy; bounced = true; }
                    else if (bullet.y > 1.0f) { bullet.y = 2.0f - bullet.y; bullet.vy = -bullet.vy; bounced = true; }

                    if (bounced)
                        bullet.heading = std::atan2 (bullet.vy, bullet.vx);
                    break;
                }

                case DanmakuMotion::standard:
                default:
                    bullet.x += bullet.vx * dt;
                    bullet.y += bullet.vy * dt;
                    break;
            }
        }

        // 回旋轨迹会飞向画面外再折返，不能按越界提前回收
        if (motionMode != DanmakuMotion::boomerang
            && (bullet.x < -margin || bullet.x > maxX || bullet.y < -margin || bullet.y > 1.0f + margin))
        {
            bullet.active = false;
            --activeCount;
            continue;
        }

        bullet.flash = juce::jmax (0.0f, bullet.flash - dt * 5.0f);

        // 拖尾按固定时间间隔采样，不同帧率下拖尾的时间跨度保持一致
        bullet.trailTimer += dt;

        if (bullet.trailTimer >= trailSampleInterval)
        {
            bullet.trailTimer = std::fmod (bullet.trailTimer, trailSampleInterval);
            bullet.trailHead = (bullet.trailHead + 1) % trailCapacity;
            bullet.trail[(size_t) bullet.trailHead] = { bullet.x, bullet.y };

            if (bullet.trailCount < trailCapacity)
                ++bullet.trailCount;
        }
    }
}

//==============================================================================
float DanmakuEngine::bulletStageRadius (const Bullet& bullet) const noexcept
{
    const float bassSize = juce::jlimit (0.0f, 1.0f, pattern.get ("bassSize"));
    const float bassPulse = 1.0f + smoothedBass * bassSize * 0.75f + bassFlash * bassSize * 0.25f;
    const float ageRatio = juce::jlimit (0.0f, 1.0f, bullet.age / juce::jmax (0.01f, bullet.life));

    // render 中的半径：size * pxScale * bassPulse * (1 + expand * ageRatio) + flash * 2 * pxScale
    // 舞台单位 = 像素半径 / height，pxScale / height = 1 / 720
    const float stage = (bullet.size * bassPulse * (1.0f + bullet.expand * ageRatio) + bullet.flash * 2.0f) / 720.0f;
    return juce::jmax (0.7f / 720.0f, stage);
}

DanmakuEngine::PlayerCollision DanmakuEngine::collidePlayer (juce::Point<float> center, float hitRadius,
                                                              float grazeRadius, bool hitTestEnabled)
{
    PlayerCollision result;
    const float hitR = juce::jmax (0.0f, hitRadius);
    const float grazeR = juce::jmax (0.0f, grazeRadius);

    for (auto& bullet : pool)
    {
        if (! bullet.active)
            continue;

        const float br = bulletStageRadius (bullet);
        const float dx = bullet.x - center.x;
        const float dy = bullet.y - center.y;
        const float distSq = dx * dx + dy * dy;

        if (hitTestEnabled)
        {
            // 命中判定以自机中心的小判定点为准，弹体一侧略微收紧，避免视觉与判定脱节
            const float reach = hitR + br * 0.82f;

            if (distSq <= reach * reach)
            {
                result.hit = true;
                continue; // 被弹的这颗不计擦弹
            }
        }

        if (! bullet.grazed)
        {
            const float reach = grazeR + br * 0.5f;

            if (distSq <= reach * reach)
            {
                bullet.grazed = true;
                ++result.grazeGained;
            }
        }
    }

    return result;
}

int DanmakuEngine::clearBullets (juce::Point<float> center, float radius)
{
    const bool clearAll = radius < 0.0f;
    const float radiusSq = radius * radius;
    int cleared = 0;

    for (auto& bullet : pool)
    {
        if (! bullet.active)
            continue;

        bool remove = clearAll;

        if (! remove)
        {
            const float dx = bullet.x - center.x;
            const float dy = bullet.y - center.y;
            remove = dx * dx + dy * dy <= radiusSq;
        }

        if (remove)
        {
            bullet.active = false;
            --activeCount;
            ++cleared;
        }
    }

    return cleared;
}

//==============================================================================
void DanmakuEngine::render (juce::Graphics& g, int width, int height, const DanmakuPalette& palette) const
{
    if (width <= 0 || height <= 0)
        return;

    const float h = (float) height;
    const float pxScale = h / 720.0f;
    const auto sizeRange = pattern.getRange ("size");
    const float sizeAvg = 0.5f * (sizeRange.first + sizeRange.second);

    const int bulletKind = pattern.getChoice ("bullet");
    const float colourRandom = juce::jlimit (0.0f, 1.0f, pattern.get ("colourRandom"));
    const float hueFlow = juce::jlimit (0.0f, 1.0f, pattern.get ("hueFlow"));
    const float glow = juce::jlimit (0.0f, 1.0f, pattern.get ("glow"));
    const float trailAmount = juce::jlimit (0.0f, 1.0f, pattern.get ("trail"));
    const float spinRad = juce::degreesToRadians (pattern.get ("spin"));
    const float bassSize = juce::jlimit (0.0f, 1.0f, pattern.get ("bassSize"));
    const float trebleSparkle = juce::jlimit (0.0f, 1.0f, pattern.get ("trebleSparkle"));

    const float bassPulse = 1.0f + smoothedBass * bassSize * 0.75f + bassFlash * bassSize * 0.25f;
    const float sparkle = smoothedTreble * trebleSparkle;
    const float hueShift = hueFlow * clock * 0.16f;

    // ---- 发射源核心光核 ----
    const auto drawEmitterCore = [&] (float stageX, float stageY)
    {
        const float ex = stageX * h;
        const float ey = stageY * h;
        const float pulse = 0.55f + smoothedBass * 0.6f + bassFlash * 0.9f;
        const float haloR = (14.0f + 14.0f * pulse) * pxScale;
        const auto c0 = palette.primary.brighter (0.2f);

        g.setGradientFill (juce::ColourGradient (c0.withAlpha (juce::jlimit (0.0f, 0.8f, 0.30f + 0.30f * pulse)),
                                                 ex, ey,
                                                 c0.withAlpha (0.0f), ex + haloR, ey, true));
        g.fillEllipse (ex - haloR, ey - haloR, haloR * 2.0f, haloR * 2.0f);

        const float coreR = (2.2f + 2.6f * pulse) * pxScale;
        g.setColour (juce::Colours::white.withAlpha (0.88f));
        g.fillEllipse (ex - coreR, ey - coreR, coreR * 2.0f, coreR * 2.0f);
    };

    drawEmitterCore (emitterX, emitterY);

    if (pattern.getBool ("mirror"))
    {
        const auto mirror = makeMirrorAxis (pattern, (float) width / (float) height);
        const auto twin = mirrorPoint (mirror, emitterX, emitterY);
        const float dx = twin.x - emitterX;
        const float dy = twin.y - emitterY;

        if (dx * dx + dy * dy > 1.0e-8f)
            drawEmitterCore (twin.x, twin.y);
    }

    // ---- 按颜色分桶，批量提交路径 ----
    constexpr int bucketCount = 16;
    constexpr int trailBands = 3;

    struct Bucket
    {
        juce::Path glowOuter;
        juce::Path glowMid;
        juce::Path glowInner;
        juce::Path body;
        juce::Path core;
        std::array<juce::Path, (size_t) trailBands> trail;
        bool used = false;
    };

    std::array<Bucket, bucketCount> buckets;

    if (bulletKind == DanmakuBullet::bubble)
    {
        for (auto& bucket : buckets)
            bucket.body.setUsingNonZeroWinding (false); // 奇偶规则绘制环形（大玉）
    }

    const int trailPoints = trailAmount <= 0.04f
                              ? 0
                              : juce::jlimit (2, trailCapacity, 2 + (int) std::round (trailAmount * (float) (trailCapacity - 2)));

    static const auto ellipseDirs = []
    {
        constexpr int segments = 14;
        std::array<juce::Point<float>, segments> points {};

        for (int i = 0; i < segments; ++i)
        {
            const float a = twoPi * (float) i / (float) segments;
            points[(size_t) i] = { std::cos (a), std::sin (a) };
        }

        return points;
    }();

    for (const auto& bullet : pool)
    {
        if (! bullet.active)
            continue;

        const float px = bullet.x * h;
        const float py = bullet.y * h;
        const float ageRatio = juce::jlimit (0.0f, 1.0f, bullet.age / bullet.life);

        float radius = bullet.size * pxScale * bassPulse * (1.0f + bullet.expand * ageRatio)
                         + bullet.flash * 2.0f * pxScale;
        radius = juce::jmax (0.7f, radius);

        float mix = palette.gradient ? bullet.angleT : 0.0f;
        mix += (1.0f - mix) * colourRandom * bullet.randomT;

        const int bucketIndex = juce::jlimit (0, bucketCount - 1, (int) (mix * (float) bucketCount));
        Bucket& bucket = buckets[(size_t) bucketIndex];
        bucket.used = true;

        // 辉光：三层同心圆批量叠加，模拟由内向外衰减的柔光
        const float glowOuterR = radius * 2.95f;
        const float glowMidR = radius * 2.20f;
        const float glowInnerR = radius * 1.55f;
        bucket.glowOuter.addEllipse (px - glowOuterR, py - glowOuterR, glowOuterR * 2.0f, glowOuterR * 2.0f);
        bucket.glowMid.addEllipse (px - glowMidR, py - glowMidR, glowMidR * 2.0f, glowMidR * 2.0f);
        bucket.glowInner.addEllipse (px - glowInnerR, py - glowInnerR, glowInnerR * 2.0f, glowInnerR * 2.0f);

        const float ch = std::cos (bullet.heading);
        const float sh = std::sin (bullet.heading);

        switch (bulletKind)
        {
            case DanmakuBullet::rice:
            {
                const auto addRotatedEllipse = [&] (juce::Path& target, float along, float across)
                {
                    for (size_t i = 0; i < ellipseDirs.size(); ++i)
                    {
                        const float lx = ellipseDirs[i].x * along;
                        const float ly = ellipseDirs[i].y * across;
                        const float wx = px + lx * ch - ly * sh;
                        const float wy = py + lx * sh + ly * ch;

                        if (i == 0)
                            target.startNewSubPath (wx, wy);
                        else
                            target.lineTo (wx, wy);
                    }

                    target.closeSubPath();
                };

                addRotatedEllipse (bucket.body, radius * 1.62f, radius * 0.66f);
                addRotatedEllipse (bucket.core, radius * 0.98f, radius * 0.28f);
                break;
            }

            case DanmakuBullet::star:
            {
                const float rotation = bullet.age * spinRad * bullet.spinMul + bullet.phase;
                bucket.body.addStar ({ px, py }, 5, radius * 0.50f, radius * 1.42f, rotation);
                bucket.core.addStar ({ px, py }, 5, radius * 0.24f, radius * 0.72f, rotation);
                break;
            }

            case DanmakuBullet::kunai:
            {
                const auto addDart = [&] (juce::Path& target, float tip, float back, float halfWidth)
                {
                    const float lx[4] = { tip, 0.0f, -back, 0.0f };
                    const float ly[4] = { 0.0f, halfWidth, 0.0f, -halfWidth };

                    for (int i = 0; i < 4; ++i)
                    {
                        const float wx = px + lx[i] * ch - ly[i] * sh;
                        const float wy = py + lx[i] * sh + ly[i] * ch;

                        if (i == 0)
                            target.startNewSubPath (wx, wy);
                        else
                            target.lineTo (wx, wy);
                    }

                    target.closeSubPath();
                };

                addDart (bucket.body, radius * 2.15f, radius * 1.05f, radius * 0.62f);
                addDart (bucket.core, radius * 1.40f, radius * 0.62f, radius * 0.26f);
                break;
            }

            case DanmakuBullet::bubble:
            {
                // 外环：奇偶规则下外圆 - 内圆 形成空心环
                bucket.body.addEllipse (px - radius, py - radius, radius * 2.0f, radius * 2.0f);
                bucket.body.addEllipse (px - radius * 0.64f, py - radius * 0.64f, radius * 1.28f, radius * 1.28f);

                // 内芯：中心圆点 + 两颗绕转小点（体现自转）
                const float rotation = bullet.age * spinRad * bullet.spinMul + bullet.phase;
                const float centerR = radius * 0.30f;
                bucket.core.addEllipse (px - centerR, py - centerR, centerR * 2.0f, centerR * 2.0f);

                for (int i = 0; i < 2; ++i)
                {
                    const float a = rotation + pi * (float) i;
                    const float cx = px + std::cos (a) * radius * 0.37f;
                    const float cy = py + std::sin (a) * radius * 0.37f;
                    const float dotR = radius * 0.16f;
                    bucket.core.addEllipse (cx - dotR, cy - dotR, dotR * 2.0f, dotR * 2.0f);
                }
                break;
            }

            case DanmakuBullet::orb:
            default:
            {
                bucket.body.addEllipse (px - radius, py - radius, radius * 2.0f, radius * 2.0f);
                const float coreR = radius * (0.50f + sparkle * 0.12f);
                bucket.core.addEllipse (px - coreR, py - coreR, coreR * 2.0f, coreR * 2.0f);
                break;
            }
        }

        // 拖尾：按采样点连成连续曲线，靠近弹体的区段粗且亮，越远越细越淡（光带锥形渐隐）
        if (trailPoints > 0 && bullet.trailCount > 1)
        {
            const int used = juce::jmin (trailPoints, bullet.trailCount);
            const int segments = used - 1;
            int currentBand = -1;

            for (int step = 0; step < segments; ++step)
            {
                const int newerIdx = (bullet.trailHead - step + trailCapacity) % trailCapacity;
                const int olderIdx = (bullet.trailHead - step - 1 + trailCapacity) % trailCapacity;
                const float nx = bullet.trail[(size_t) newerIdx].x * h;
                const float ny = bullet.trail[(size_t) newerIdx].y * h;
                const float ox = bullet.trail[(size_t) olderIdx].x * h;
                const float oy = bullet.trail[(size_t) olderIdx].y * h;

                const int band = juce::jmin (trailBands - 1, (step * trailBands) / segments);
                juce::Path& target = bucket.trail[(size_t) band];

                if (band != currentBand)
                {
                    target.startNewSubPath (nx, ny);
                    currentBand = band;
                }

                target.lineTo (ox, oy);
            }
        }
    }

    // ---- 逐桶绘制 ----
    constexpr float trailBandAlpha[trailBands] = { 0.66f, 0.40f, 0.18f };
    constexpr float trailBandWidth[trailBands] = { 1.00f, 0.62f, 0.32f };
    constexpr float trailBandBright[trailBands] = { 0.16f, 0.06f, 0.0f };
    const float trailThickness = juce::jmax (1.2f * pxScale,
                                             sizeAvg * pxScale * (0.30f + 0.40f * trailAmount) * bassPulse);
    const float glowAlpha = juce::jlimit (0.0f, 1.0f, (0.07f + 0.12f * glow) * (1.0f + sparkle * 1.15f));

    for (int i = 0; i < bucketCount; ++i)
    {
        const auto& bucket = buckets[(size_t) i];

        if (! bucket.used)
            continue;

        const float mix = ((float) i + 0.5f) / (float) bucketCount;
        auto base = palette.primary.interpolatedWith (palette.secondary, mix);

        if (hueShift != 0.0f)
            base = base.withHue (std::fmod (base.getHue() + hueShift + 2.0f, 1.0f));

        if (trailPoints > 0)
        {
            // 由远到近逐段描边：远段细而淡、近段粗而亮，形成锥形渐隐的光带
            for (int band = trailBands - 1; band >= 0; --band)
            {
                const auto& bandPath = bucket.trail[(size_t) band];

                if (bandPath.isEmpty())
                    continue;

                const auto colour = trailBandBright[band] > 0.0f ? base.brighter (trailBandBright[band]) : base;
                g.setColour (colour.withAlpha (juce::jlimit (0.0f, 1.0f, trailBandAlpha[band] * trailAmount)));
                g.strokePath (bandPath, juce::PathStrokeType (trailThickness * trailBandWidth[band],
                                                              juce::PathStrokeType::curved,
                                                              juce::PathStrokeType::rounded));
            }
        }

        if (glow > 0.01f)
        {
            const auto glowColour = base.brighter (0.25f);

            if (! bucket.glowOuter.isEmpty())
            {
                g.setColour (glowColour.withAlpha (glowAlpha * 0.34f));
                g.fillPath (bucket.glowOuter);
            }

            if (! bucket.glowMid.isEmpty())
            {
                g.setColour (glowColour.withAlpha (glowAlpha * 0.38f));
                g.fillPath (bucket.glowMid);
            }

            if (! bucket.glowInner.isEmpty())
            {
                g.setColour (glowColour.withAlpha (glowAlpha * 0.42f));
                g.fillPath (bucket.glowInner);
            }
        }

        g.setColour (base.withAlpha (0.94f));
        g.fillPath (bucket.body);

        g.setColour (base.interpolatedWith (juce::Colours::white, 0.80f + 0.10f * sparkle).withAlpha (0.95f));
        g.fillPath (bucket.core);
    }
}

} // namespace ms
