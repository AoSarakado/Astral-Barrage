#pragma once

#include "combat_vfx.h"
#include "raylib.h"

#include <vector>

class Game {
public:
    Game(int screenWidth, int screenHeight);

    void update();
    void draw(Texture2D atlas) const;

private:
    enum class Shooter { Player, Enemy };
    enum class EnemyPattern { Fan, Straight, Spiral };

    struct Bullet {
        Vector2 position;
        Vector2 velocity;
        Shooter shooter;
        float age = 0.0f;
    };

    void resetRound();
    void simulate(float seconds, Vector2 moveDirection, bool firing);
    bool roundOver() const;

    EnemyPattern currentPattern() const;
    float currentPatternInterval() const;
    const char* currentPatternName() const;
    void fireEnemyVolley();
    void addShake(float seconds, float magnitude);
    void decayShake(float dt);

public:
    Vector2 shakeOffset() const;
    void setHitSound(Sound sound);
    void setEnemyHitSound(Sound sound);

private:
    int screenWidth_;
    int screenHeight_;
    Rectangle playerArea_;
    Vector2 enemyPosition_;
    Vector2 cannonPosition_;
    Vector2 playerPosition_;
    std::vector<Bullet> bullets_;
    CombatVfx effects_;
    int playerHealth_;
    int enemyHealth_;
    float playerFireCooldown_;
    float enemyFireCooldown_;
    float playerInvulnerability_;
    float enemyHitFlash_;
    float spiralPhase_;
    float shakeSeconds_;
    float shakeDuration_;
    float shakeMagnitude_;
    Sound hitSound_;
    bool hasHitSound_;
    Sound enemyHitSound_;
    bool hasEnemyHitSound_;
    double pendingSeconds_;
};
