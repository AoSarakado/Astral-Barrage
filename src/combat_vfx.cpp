#include "combat_vfx.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

// Each clip occupies two rows. RGB emits light, alpha controls background attenuation.
enum class Clip { Bolt, Impact, Slash, Charge, Windup, Ember, Trail, Seal, Count };
constexpr int tile = 192;
constexpr int columns = 8;
constexpr int frames = 16;
constexpr int atlasWidth = tile * columns;
constexpr int atlasHeight = tile * (frames / columns) * static_cast<int>(Clip::Count);
constexpr float trailDuration = frames / 30.0f;
constexpr float fireDuration = 0.30f;
constexpr float windupDuration = 0.46f;
constexpr float impactDuration = 0.32f;
constexpr float breakDuration = 0.62f;

void sprite(Texture2D atlas, Clip clip, float phase, Vector2 center, float size,
            float angle, float opacity)
{
    const int frame = static_cast<int>(clip) * frames +
                      std::min(frames - 1, static_cast<int>(std::clamp(phase, 0.0f, 1.0f) * frames));
    const Rectangle source{ static_cast<float>(frame % columns * tile),
                            static_cast<float>(frame / columns * tile), tile, tile };
    const Rectangle destination{ center.x, center.y, size, size };
    // The emitter follows the projectile at (160, 96), leaving space for its trail.
    const float pivot = (clip == Clip::Bolt || clip == Clip::Trail) ? 160.0f / tile : 0.5f;
    const auto weight = static_cast<unsigned char>(std::clamp(opacity, 0.0f, 1.0f) * 255);
    DrawTexturePro(atlas, source, destination, { size * pivot, size * 0.5f }, angle,
                   { weight, weight, weight, weight });
}

} // namespace

Texture2D CombatVfx::loadAtlas(const char* path)
{
    Texture2D atlas = LoadTexture(path);
    if (!IsTextureValid(atlas) || atlas.width != atlasWidth || atlas.height != atlasHeight ||
        atlas.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) {
        std::fprintf(stderr, "Invalid combat atlas (expected %dx%d RGBA): %s\n",
                     atlasWidth, atlasHeight, path);
        if (atlas.id != 0) UnloadTexture(atlas);
        return {};
    }
    SetTextureFilter(atlas, TEXTURE_FILTER_BILINEAR);
    return atlas;
}

void CombatVfx::update(float seconds)
{
    if (fireRemaining_ > 0.0f) {
        fireTime_ += seconds;
        fireRemaining_ = std::max(0.0f, fireRemaining_ - seconds);
    }
    for (auto& hit : impacts_) hit.age += seconds;
    impacts_.erase(std::remove_if(impacts_.begin(), impacts_.end(), [](const Impact& hit) {
        return hit.age >= (hit.lethal ? breakDuration : impactDuration);
    }), impacts_.end());
}

void CombatVfx::fire()
{
    if (fireRemaining_ == 0.0f) fireTime_ = 0.0f;
    fireRemaining_ = fireDuration;
}

void CombatVfx::hit(Target target, Vector2 position, bool lethal)
{
    impacts_.push_back({ position, target, lethal, nextRotation_ });
    // Spread overlapping sparks around the contact without consuming gameplay randomness.
    nextRotation_ = std::fmod(nextRotation_ + 137.5f, 360.0f);
}

void CombatVfx::drawWindup(Texture2D atlas, Vector2 core, Vector2 cannon, float volleyIn)
{
    if (volleyIn >= windupDuration) return;
    const float charge = 1.0f - volleyIn / windupDuration;
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    sprite(atlas, Clip::Seal, charge, core, 122 + 92 * charge, -95 * charge, charge);
    sprite(atlas, Clip::Windup, charge, cannon, 90 + 106 * charge, 80 * charge, charge);
    EndBlendMode();
}

void CombatVfx::drawBolt(Texture2D atlas, Vector2 position, float age)
{
    sprite(atlas, Clip::Bolt, age / trailDuration, position, 208.0f, 0.0f, 1.0f);
}

void CombatVfx::drawEnemyTrail(Texture2D atlas, Vector2 position, Vector2 velocity, float age)
{
    const float angle = std::atan2(velocity.y, velocity.x) * RAD2DEG;
    sprite(atlas, Clip::Trail, age / trailDuration, position, 132.0f, angle, 0.90f);
}

void CombatVfx::drawBursts(Texture2D atlas, Vector2 nose) const
{
    if (fireRemaining_ > 0.0f) {
        const float age = fireDuration - fireRemaining_;
        const float pulse = std::max(0.0f, 1.0f - age / 0.10f);
        const float rise = std::min(1.0f, fireTime_ / 0.13f);
        const float fade = std::min(1.0f, fireRemaining_ / 0.12f);
        sprite(atlas, Clip::Charge, fireTime_ / 0.8f, nose, 66 + 58 * rise + 16 * pulse,
               145 * fireTime_, 0.82f * fade);
        if (pulse > 0.0f) sprite(atlas, Clip::Impact, age / impactDuration, nose, 115, 0, pulse);
    }
    for (const Impact& hit : impacts_) {
        const float t = hit.age / (hit.lethal ? breakDuration : impactDuration);
        const float fade = 1.0f - t * t;
        const float scale = hit.lethal ? 2.1f : 1.0f;
        const bool enemy = hit.target == Target::Enemy;
        if (enemy) {
            sprite(atlas, Clip::Slash, t, hit.position, 225 * scale,
                   hit.rotation + 32.0f, fade);
        }
        sprite(atlas, enemy ? Clip::Impact : Clip::Ember, t, hit.position,
               (110 + 165 * t) * scale, hit.rotation + 45 * t, fade);
    }
}
