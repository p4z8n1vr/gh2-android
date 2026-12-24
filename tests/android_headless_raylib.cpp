// ps2_runtime links an optional raylib frontend even when a HostFrontend
// is installed. No Android window, audio device or gamepad exists in
// qemu-user. Fail if the boot test tries to use the fallback backend.
#include <raylib.h>
#include <cstdlib>

bool IsWindowReady() { return false; }
bool IsAudioDeviceReady() { return false; }
bool IsGamepadAvailable(int) { return false; }

void InitWindow(int, int, const char *) { std::abort(); }
void CloseWindow() { std::abort(); }
bool WindowShouldClose() { std::abort(); }
int GetScreenWidth() { std::abort(); }
int GetScreenHeight() { std::abort(); }
void ClearBackground(Color) { std::abort(); }
void BeginDrawing() { std::abort(); }
void EndDrawing() { std::abort(); }
void SetTargetFPS(int) { std::abort(); }
void SetConfigFlags(unsigned) { std::abort(); }
bool IsKeyDown(int) { std::abort(); }
bool IsGamepadButtonDown(int, int) { std::abort(); }
float GetGamepadAxisMovement(int, int) { std::abort(); }
Image LoadImageFromTexture(Texture2D) { std::abort(); }
void UnloadImage(Image) { std::abort(); }
bool ExportImage(Image, const char *) { std::abort(); }
Image GenImageColor(int, int, Color) { std::abort(); }
void ImageCrop(Image *, Rectangle) { std::abort(); }
Texture2D LoadTextureFromImage(Image) { std::abort(); }
void UnloadTexture(Texture2D) { std::abort(); }
void UpdateTexture(Texture2D, const void *) { std::abort(); }
void DrawTexturePro(Texture2D, Rectangle, Rectangle, Vector2, float, Color) { std::abort(); }
void InitAudioDevice() { std::abort(); }
void CloseAudioDevice() { std::abort(); }
Wave LoadWaveFromMemory(const char *, const unsigned char *, int) { std::abort(); }
Sound LoadSoundFromWave(Wave) { std::abort(); }
void UnloadWave(Wave) { std::abort(); }
void UnloadSound(Sound) { std::abort(); }
void PlaySound(Sound) { std::abort(); }
void StopSound(Sound) { std::abort(); }
bool IsSoundPlaying(Sound) { std::abort(); }
void SetSoundVolume(Sound, float) { std::abort(); }
void SetSoundPitch(Sound, float) { std::abort(); }
