#pragma once

#include "raylib.h"

#include <vector>

class CombatVfx {
public:
    enum class Target { Player, Enemy };

    static Texture2D loadAtlas(const char* path);
    static void drawWindup(Texture2D atlas, Vector2 core, Vector2 cannon, float volleyIn);
    static void drawBolt(Texture2D atlas, Vector2 position, float age);
    static void drawEnemyTrail(Texture2D atlas, Vector2 position, Vector2 velocity, float age);

    void update(float seconds);
    void fire();
    void hit(Target target, Vector2 position, bool lethal);
    void drawBursts(Texture2D atlas, Vector2 nose) const;

private:
    struct Impact {
        Vector2 position;
        Target target;
        bool lethal;
        float rotation;
        float age = 0.0f;
    };

    std::vector<Impact> impacts_;
    float fireTime_ = 0.0f;
    float fireRemaining_ = 0.0f;
    float nextRotation_ = 0.0f;
};
