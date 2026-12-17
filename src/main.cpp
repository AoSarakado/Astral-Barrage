#include "game.h"
#include "raylib.h"

#include <cstdio>
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

namespace {

constexpr int screenWidth = 1280;
constexpr int screenHeight = 720;

struct VideoFrames {
    std::mutex mutex;
    std::vector<unsigned char> decoding;
    std::vector<unsigned char> pending;
    std::vector<unsigned char> uploading;
    bool pendingReady = false;
};

void receiveFrame(plm_t*, plm_frame_t* frame, void* user)
{
    auto& frames = *static_cast<VideoFrames*>(user);
    plm_frame_to_rgb(frame, frames.decoding.data(), frame->width * 3);
    {
        std::lock_guard<std::mutex> lock(frames.mutex);
        frames.decoding.swap(frames.pending);
        frames.pendingReady = true;
    }
}

bool uploadPendingFrame(VideoFrames& frames, Texture2D texture)
{
    {
        std::lock_guard<std::mutex> lock(frames.mutex);
        if (!frames.pendingReady) return false;
        frames.uploading.swap(frames.pending);
        frames.pendingReady = false;
    }
    UpdateTexture(texture, frames.uploading.data());
    return true;
}

// 无需外部音频资源：合成一段 0.1 秒、音高下滑的受击音
Wave buildHitWave()
{
    constexpr int sampleRate = 44100;
    constexpr int frameCount = 4410;
    Wave wave{};
    wave.frameCount = frameCount;
    wave.sampleRate = sampleRate;
    wave.sampleSize = 16;
    wave.channels = 1;
    short* frames = static_cast<short*>(MemAlloc(sizeof(short) * frameCount));
    for (int i = 0; i < frameCount; ++i) {
        const float t = static_cast<float>(i) / sampleRate;
        const float fade = 1.0f - static_cast<float>(i) / frameCount;
        const float phase = 2.0f * 3.14159265f * (520.0f - 1800.0f * t) * t;
        frames[i] = static_cast<short>(std::sin(phase) * fade * fade * 14000.0f);
    }
    wave.data = frames;
    return wave;
}

// 打中敌机的轻响：0.05 秒、音高更高、更短更轻，避免和受击音混淆
Wave buildTickWave()
{
    constexpr int sampleRate = 44100;
    constexpr int frameCount = 2205;
    Wave wave{};
    wave.frameCount = frameCount;
    wave.sampleRate = sampleRate;
    wave.sampleSize = 16;
    wave.channels = 1;
    short* frames = static_cast<short*>(MemAlloc(sizeof(short) * frameCount));
    for (int i = 0; i < frameCount; ++i) {
        const float t = static_cast<float>(i) / sampleRate;
        const float fade = 1.0f - static_cast<float>(i) / frameCount;
        const float phase = 2.0f * 3.14159265f * (1650.0f - 5200.0f * t) * t;
        frames[i] = static_cast<short>(std::sin(phase) * fade * fade * fade * 7000.0f);
    }
    wave.data = frames;
    return wave;
}

} // namespace

int main()
{
    InitWindow(screenWidth, screenHeight, "Astral Barrage");

    const auto assets = std::filesystem::path(GetApplicationDirectory()) / "assets";
    const auto videoPath = assets / "background" / "kerr_newman.mpg";
    const std::string videoFile = videoPath.string();
    if (!FileExists(videoFile.c_str())) {
        std::cerr << "Background video not found: " << videoFile << '\n';
        CloseWindow();
        return EXIT_FAILURE;
    }

    plm_t* player = plm_create_with_filename(videoFile.c_str());
    if (player == nullptr || plm_get_num_video_streams(player) != 1 ||
        plm_get_width(player) != screenWidth || plm_get_height(player) != screenHeight ||
        plm_get_framerate(player) <= 0.0) {
        std::cerr << "Invalid background video: " << videoFile << '\n';
        if (player != nullptr) plm_destroy(player);
        CloseWindow();
        return EXIT_FAILURE;
    }

    plm_set_audio_enabled(player, 0);
    plm_set_loop(player, 1);

    VideoFrames frames;
    const size_t bytesPerFrame = static_cast<size_t>(screenWidth) * screenHeight * 3;
    frames.decoding.resize(bytesPerFrame);
    frames.pending.resize(bytesPerFrame);
    frames.uploading.resize(bytesPerFrame);

    Image blank = GenImageColor(screenWidth, screenHeight, BLACK);
    ImageFormat(&blank, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
    Texture2D background = LoadTextureFromImage(blank);
    UnloadImage(blank);
    if (background.id == 0) {
        std::cerr << "Failed to create background video texture\n";
        plm_destroy(player);
        CloseWindow();
        return EXIT_FAILURE;
    }

    const double frameSeconds = 1.0 / plm_get_framerate(player);
    plm_set_video_decode_callback(player, receiveFrame, &frames);
    plm_decode(player, frameSeconds);
    if (!uploadPendingFrame(frames, background)) {
        std::cerr << "Failed to decode background video: " << videoFile << '\n';
        UnloadTexture(background);
        plm_destroy(player);
        CloseWindow();
        return EXIT_FAILURE;
    }

    const auto atlasPath = (assets / "vfx" / "combat.png").string();
    Texture2D atlas = CombatVfx::loadAtlas(atlasPath.c_str());
    if (!IsTextureValid(atlas)) {
        UnloadTexture(background);
        plm_destroy(player);
        CloseWindow();
        return EXIT_FAILURE;
    }

    std::atomic<bool> running{ true };
    std::thread decoder([&] {
        using clock = std::chrono::steady_clock;
        const auto interval = std::chrono::duration<double>(frameSeconds);
        const auto start = clock::now();
        long long frameIndex = 0;
        while (running.load()) {
            // 每帧的目标时刻由墙钟直接推出，长期播放不会累积漂移
            ++frameIndex;
            const auto target =
                start + std::chrono::duration_cast<clock::duration>(interval * frameIndex);
            std::this_thread::sleep_until(target);
            if (!running.load()) break;

            // 系统卡顿或窗口被拖动后，不连续补帧，直接重新对齐节奏
            const double lateSeconds = std::chrono::duration<double>(clock::now() - target).count();
            if (lateSeconds > 4.0 * frameSeconds) {
                frameIndex += static_cast<long long>(lateSeconds / frameSeconds);
            }
            plm_decode(player, frameSeconds);
        }
    });

    Game game(screenWidth, screenHeight);

    // 受击音效：音频设备不可用时静默跳过，不影响游戏
    InitAudioDevice();
    Sound hitSound{};
    Sound tickSound{};
    bool hasHitSound = false;
    bool hasTickSound = false;
    if (IsAudioDeviceReady()) {
        Wave hitWave = buildHitWave();
        hitSound = LoadSoundFromWave(hitWave);
        UnloadWave(hitWave);
        hasHitSound = hitSound.frameCount > 0;
        if (hasHitSound) game.setHitSound(hitSound);

        Wave tickWave = buildTickWave();
        tickSound = LoadSoundFromWave(tickWave);
        UnloadWave(tickWave);
        hasTickSound = tickSound.frameCount > 0;
        if (hasTickSound) game.setEnemyHitSound(tickSound);
    }

    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        game.update();
        uploadPendingFrame(frames, background);

        // 命中反馈：整屏（背景与游戏层）一起抖动，0.1~0.3 秒内衰减
        Camera2D camera{};
        camera.offset = game.shakeOffset();
        camera.zoom = 1.0f;

        BeginDrawing();
        BeginMode2D(camera);
        DrawTexture(background, 0, 0, WHITE);
        game.draw(atlas);
        EndMode2D();
        EndDrawing();
    }

    running = false;
    decoder.join();
    UnloadTexture(atlas);
    UnloadTexture(background);
    plm_destroy(player);
    if (hasHitSound) UnloadSound(hitSound);
    if (hasTickSound) UnloadSound(tickSound);
    CloseAudioDevice();
    CloseWindow();
    return EXIT_SUCCESS;
}
