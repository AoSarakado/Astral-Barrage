#include "game.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double simulationStep = 1.0 / 120.0;
constexpr float playerAreaLeft = 32.0f;
constexpr float playerAreaTop = 116.0f;
constexpr float playerAreaBottomInset = 80.0f;
constexpr int playerMaxHealth = 3;
constexpr int enemyMaxHealth = 28;
constexpr float playerSpeed = 420.0f;
constexpr float playerNose = 28.0f;
constexpr float playerTail = 18.0f;
constexpr float playerHalfHeight = 18.0f;
constexpr float playerHitRadius = 9.0f;
constexpr float enemyHitRadius = 36.0f;
constexpr float playerBulletRadius = 5.0f;
constexpr float enemyBulletRadius = 8.0f;
constexpr float playerBulletSpeed = 820.0f;
constexpr float enemyBulletSpeed = 450.0f;
constexpr float playerFireInterval = 0.18f;
constexpr float firstVolleyDelay = 0.90f;
constexpr float fanVolleyInterval = 1.08f;
constexpr float straightVolleyInterval = 0.85f;
constexpr float spiralVolleyInterval = 0.50f;
constexpr float straightBulletSpeed = 620.0f;
constexpr float spiralBulletSpeed = 380.0f;
constexpr float spiralStep = 37.0f * DEG2RAD;
constexpr float volleyAngles[] = { -12.0f * DEG2RAD, 0.0f, 12.0f * DEG2RAD };
constexpr float playerHitRecovery = 0.58f;
constexpr float enemyHitFlashDuration = 0.12f;
constexpr float enemyHitShakeSeconds = 0.12f;
constexpr float enemyHitShakeMagnitude = 4.0f;
constexpr float playerHitShakeSeconds = 0.28f;
constexpr float playerHitShakeMagnitude = 11.0f;

constexpr Color playerColor{ 100, 238, 255, 255 };
constexpr Color enemyColor{ 255, 143, 76, 255 };
constexpr Color enemyCoreColor{ 255, 207, 153, 255 };
constexpr Color outlineColor{ 7, 14, 23, 255 };
constexpr Color panelColor{ 10, 20, 31, 238 };
constexpr Color mutedText{ 173, 196, 210, 255 };
constexpr Color emptyHealthColor{ 41, 57, 70, 255 };
constexpr Color playerAreaColor{ 145, 195, 219, 120 };

void drawCenteredText(const char* text, int centerX, int y, int fontSize, Color color)
{
    DrawText(text, centerX - MeasureText(text, fontSize) / 2, y, fontSize, color);
}

} // namespace

Game::Game(int screenWidth, int screenHeight)
    : screenWidth_(screenWidth), screenHeight_(screenHeight),
      playerArea_{ playerAreaLeft, playerAreaTop, screenWidth * 0.66f - playerAreaLeft,
                   screenHeight - playerAreaTop - playerAreaBottomInset },
      enemyPosition_{ screenWidth * 0.88f, playerArea_.y + playerArea_.height * 0.5f },
      cannonPosition_{ enemyPosition_.x - enemyHitRadius - 18.0f, enemyPosition_.y },
      hitSound_{}, hasHitSound_(false), enemyHitSound_{}, hasEnemyHitSound_(false)
{
    resetRound();
}

void Game::resetRound()
{
    playerPosition_ = { screenWidth_ * 0.18f, enemyPosition_.y };
    bullets_.clear();
    effects_ = {};
    playerHealth_ = playerMaxHealth;
    enemyHealth_ = enemyMaxHealth;
    playerFireCooldown_ = 0.0f;
    enemyFireCooldown_ = firstVolleyDelay;
    playerInvulnerability_ = 0.0f;
    enemyHitFlash_ = 0.0f;
    spiralPhase_ = 0.0f;
    shakeSeconds_ = 0.0f;
    shakeDuration_ = 0.0f;
    shakeMagnitude_ = 0.0f;
    pendingSeconds_ = 0.0;
}

void Game::setHitSound(Sound sound)
{
    hitSound_ = sound;
    hasHitSound_ = true;
}

void Game::setEnemyHitSound(Sound sound)
{
    enemyHitSound_ = sound;
    hasEnemyHitSound_ = true;
}

void Game::addShake(float seconds, float magnitude)
{
    // Stronger shake wins; shorter shakes do not cancel a longer one
    if (magnitude >= shakeMagnitude_ || shakeSeconds_ <= 0.0f) {
        shakeSeconds_ = seconds;
        shakeDuration_ = seconds;
        shakeMagnitude_ = magnitude;
        return;
    }
    shakeSeconds_ = std::max(shakeSeconds_, seconds);
}

Vector2 Game::shakeOffset() const
{
    if (shakeSeconds_ <= 0.0f || shakeDuration_ <= 0.0f) return { 0.0f, 0.0f };
    const float fade = std::clamp(shakeSeconds_ / shakeDuration_, 0.0f, 1.0f);
    const float amplitude = shakeMagnitude_ * fade;
    const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
    return { std::cos(angle) * amplitude, std::sin(angle) * amplitude };
}

Game::EnemyPattern Game::currentPattern() const
{
    // full to two-thirds: fan; below two-thirds: straight; below one-third: spiral
    if (enemyHealth_ * 3 > enemyMaxHealth * 2) return EnemyPattern::Fan;
    if (enemyHealth_ * 3 > enemyMaxHealth) return EnemyPattern::Straight;
    return EnemyPattern::Spiral;
}

float Game::currentPatternInterval() const
{
    switch (currentPattern()) {
    case EnemyPattern::Fan:
        return fanVolleyInterval;
    case EnemyPattern::Straight:
        return straightVolleyInterval;
    case EnemyPattern::Spiral:
        return spiralVolleyInterval;
    }
    return fanVolleyInterval;
}

const char* Game::currentPatternName() const
{
    switch (currentPattern()) {
    case EnemyPattern::Fan:
        return "FAN";
    case EnemyPattern::Straight:
        return "STRAIGHT";
    case EnemyPattern::Spiral:
        return "SPIRAL";
    }
    return "FAN";
}

void Game::fireEnemyVolley()
{
    const Vector2 aim = Vector2Normalize(Vector2Subtract(playerPosition_, cannonPosition_));
    switch (currentPattern()) {
    case EnemyPattern::Fan:
        for (const float angle : volleyAngles) {
            const Vector2 velocity = Vector2Scale(Vector2Rotate(aim, angle), enemyBulletSpeed);
            bullets_.push_back({ cannonPosition_, velocity, Shooter::Enemy });
        }
        break;
    case EnemyPattern::Straight:
        bullets_.push_back({ cannonPosition_, Vector2Scale(aim, straightBulletSpeed), Shooter::Enemy });
        break;
    case EnemyPattern::Spiral: {
        // rotate 37 degrees per volley around the aim direction, firing a pair in opposite directions
        const Vector2 base = Vector2Rotate(aim, spiralPhase_);
        bullets_.push_back({ cannonPosition_, Vector2Scale(base, spiralBulletSpeed), Shooter::Enemy });
        bullets_.push_back({ cannonPosition_, Vector2Scale(Vector2Rotate(base, PI), spiralBulletSpeed),
                             Shooter::Enemy });
        spiralPhase_ += spiralStep;
        if (spiralPhase_ > 2.0f * PI) spiralPhase_ -= 2.0f * PI;
        break;
    }
    }
}

bool Game::roundOver() const
{
    return playerHealth_ == 0 || enemyHealth_ == 0;
}

void Game::decayShake(float dt)
{
    shakeSeconds_ = std::max(0.0f, shakeSeconds_ - dt);
}

void Game::update()
{
    // Decay the shake before the round-over check, so a killing hit still settles instead of
    // shaking forever on the result screen.
    decayShake(static_cast<float>(GetFrameTime()));

    if (roundOver()) {
        if (IsKeyPressed(KEY_R)) {
            resetRound();
        } else {
            effects_.update(GetFrameTime());
        }
        return;
    }

    const bool left = IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT);
    const bool right = IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT);
    const bool up = IsKeyDown(KEY_W) || IsKeyDown(KEY_UP);
    const bool down = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
    const Vector2 moveDirection = Vector2Normalize({
        static_cast<float>(right) - static_cast<float>(left),
        static_cast<float>(down) - static_cast<float>(up)
    });
    const bool firing = IsKeyDown(KEY_SPACE);

    pendingSeconds_ += GetFrameTime();
    while (pendingSeconds_ >= simulationStep && !roundOver()) {
        simulate(static_cast<float>(simulationStep), moveDirection, firing);
        pendingSeconds_ -= simulationStep;
    }
}

void Game::simulate(float seconds, Vector2 moveDirection, bool firing)
{
    effects_.update(seconds);
    const Vector2 nextPosition = Vector2Add(playerPosition_, Vector2Scale(moveDirection, playerSpeed * seconds));
    const Vector2 minPosition{ playerArea_.x + playerTail, playerArea_.y + playerHalfHeight };
    const Vector2 maxPosition{ playerArea_.x + playerArea_.width - playerNose,
                               playerArea_.y + playerArea_.height - playerHalfHeight };
    playerPosition_ = Vector2Clamp(nextPosition, minPosition, maxPosition);
    playerInvulnerability_ = std::max(0.0f, playerInvulnerability_ - seconds);
    enemyHitFlash_ = std::max(0.0f, enemyHitFlash_ - seconds);

    playerFireCooldown_ = std::max(0.0f, playerFireCooldown_ - seconds);
    if (firing && playerFireCooldown_ == 0.0f) {
        effects_.fire();
        bullets_.push_back({ { playerPosition_.x + playerNose, playerPosition_.y },
                             { playerBulletSpeed, 0.0f }, Shooter::Player });
        playerFireCooldown_ = playerFireInterval;
    }

    enemyFireCooldown_ -= seconds;
    if (enemyFireCooldown_ <= 0.0f) {
        fireEnemyVolley();
        enemyFireCooldown_ += currentPatternInterval();
    }

    const Rectangle screen{ 0.0f, 0.0f, static_cast<float>(screenWidth_),
                            static_cast<float>(screenHeight_) };
    for (auto bullet = bullets_.begin(); bullet != bullets_.end();) {
        bullet->age += seconds;
        bullet->position = Vector2Add(bullet->position, Vector2Scale(bullet->velocity, seconds));
        const bool hostile = bullet->shooter == Shooter::Enemy;
        const float radius = hostile ? enemyBulletRadius : playerBulletRadius;
        const Vector2 target = hostile ? playerPosition_ : enemyPosition_;
        const float targetRadius = hostile ? playerHitRadius : enemyHitRadius;
        const bool hit = CheckCollisionCircles(bullet->position, radius, target, targetRadius);

        if (hit) {
            if (!hostile) {
                --enemyHealth_;
                enemyHitFlash_ = enemyHitFlashDuration;
                const bool lethal = enemyHealth_ == 0;
                effects_.hit(CombatVfx::Target::Enemy, lethal ? enemyPosition_ : bullet->position, lethal);
                addShake(enemyHitShakeSeconds, enemyHitShakeMagnitude);
                if (hasEnemyHitSound_) PlaySound(enemyHitSound_);
            } else if (playerInvulnerability_ == 0.0f) {
                --playerHealth_;
                playerInvulnerability_ = playerHitRecovery;
                effects_.hit(CombatVfx::Target::Player, playerPosition_, playerHealth_ == 0);
                addShake(playerHitShakeSeconds, playerHitShakeMagnitude);
                if (hasHitSound_) PlaySound(hitSound_);
            }
        }

        if (hit || !CheckCollisionCircleRec(bullet->position, radius, screen)) {
            bullet = bullets_.erase(bullet);
        } else {
            ++bullet;
        }
        if (roundOver()) return;
    }
}

void Game::draw(Texture2D atlas) const
{
    DrawRectangleLinesEx(playerArea_, 2.0f, outlineColor);
    DrawRectangleLinesEx(playerArea_, 1.0f, playerAreaColor);

    const float playerX = playerPosition_.x;
    const float playerY = playerPosition_.y;
    DrawTriangle({ playerX + playerNose, playerY },
                 { playerX - playerTail, playerY - playerHalfHeight },
                 { playerX - playerTail, playerY + playerHalfHeight }, outlineColor);
    DrawTriangle({ playerX + 22.0f, playerY }, { playerX - 14.0f, playerY - 12.0f },
                 { playerX - 14.0f, playerY + 12.0f }, playerColor);

    if (!roundOver()) CombatVfx::drawWindup(atlas, enemyPosition_, cannonPosition_, enemyFireCooldown_);
    DrawLineEx(cannonPosition_, enemyPosition_, 13.0f, outlineColor);
    DrawLineEx(cannonPosition_, enemyPosition_, 3.0f, enemyColor);
    DrawCircleV(cannonPosition_, 15.0f, outlineColor);
    DrawCircleV(cannonPosition_, 10.0f, enemyFireCooldown_ < 0.20f ? enemyCoreColor : enemyColor);
    DrawCircleV(enemyPosition_, enemyHitRadius + 3.0f, outlineColor);
    DrawCircleV(enemyPosition_, enemyHitRadius, enemyHitFlash_ > 0.0f ? RAYWHITE : enemyColor);
    DrawCircleV(enemyPosition_, enemyHitRadius - 6.0f, outlineColor);
    DrawCircleV(enemyPosition_, 13.0f, enemyHealth_ > 0 ? enemyCoreColor : emptyHealthColor);

    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    effects_.drawBursts(atlas, { playerX + playerNose, playerY });
    for (const Bullet& bullet : bullets_) {
        if (bullet.shooter == Shooter::Player) {
            CombatVfx::drawBolt(atlas, bullet.position, bullet.age);
        } else {
            CombatVfx::drawEnemyTrail(atlas, bullet.position, bullet.velocity, bullet.age);
        }
    }
    EndBlendMode();

    // Keep the hit circle and every hostile round readable over bright effects.
    DrawCircleV(playerPosition_, playerHitRadius + 2.0f, outlineColor);
    DrawCircleV(playerPosition_, playerHitRadius,
                playerInvulnerability_ > 0.0f ? enemyCoreColor : RAYWHITE);
    for (const Bullet& bullet : bullets_) {
        if (bullet.shooter == Shooter::Enemy) {
            DrawCircleV(bullet.position, enemyBulletRadius + 2.0f, outlineColor);
            DrawCircleV(bullet.position, enemyBulletRadius, enemyColor);
            DrawCircleV(bullet.position, 3.0f, enemyCoreColor);
        }
    }

    DrawRectangle(32, 28, screenWidth_ - 64, 72, panelColor);
    DrawText("Astral Barrage", 50, 49, 30, RAYWHITE);

    const int playerHudX = screenWidth_ - 488;
    DrawText("PILOT", playerHudX, 45, 16, mutedText);
    for (int segment = 0; segment < playerMaxHealth; ++segment) {
        DrawRectangle(playerHudX + segment * 38, 68, 32, 12,
                      segment < playerHealth_ ? playerColor : emptyHealthColor);
    }

    const int enemyHudX = screenWidth_ - 278;
    constexpr int enemyBarWidth = 226;
    DrawText("ENEMY CORE", enemyHudX, 45, 16, mutedText);
    DrawRectangle(enemyHudX, 68, enemyBarWidth, 12, emptyHealthColor);
    DrawRectangle(enemyHudX, 68, enemyBarWidth * enemyHealth_ / enemyMaxHealth, 12, enemyColor);
    DrawText(currentPatternName(), enemyHudX, 86, 14, mutedText);

    const char* controls = "WASD / ARROWS   Move     SPACE   Fire";
    const int footerY = screenHeight_ - 64;
    DrawRectangle(32, footerY, MeasureText(controls, 18) + 32, 36, panelColor);
    DrawText(controls, 48, footerY + 9, 18, RAYWHITE);

    if (roundOver()) {
        const bool won = enemyHealth_ == 0;
        const int centerX = screenWidth_ / 2;
        const int cardY = screenHeight_ / 2 - 67;
        DrawRectangle(0, 0, screenWidth_, screenHeight_, Color{ 5, 10, 16, 148 });
        DrawRectangle(centerX - 174, cardY, 348, 134, panelColor);
        DrawRectangle(centerX - 174, cardY, 348, 3, won ? playerColor : enemyColor);
        drawCenteredText(won ? "Victory" : "Defeat", centerX, cardY + 23, 42, RAYWHITE);
        drawCenteredText("R   Restart", centerX, cardY + 89, 20, mutedText);
    }
}
