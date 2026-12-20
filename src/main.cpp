#include "include/common.h"
#include "include/snake.h"
#include "include/game.h"
#include "include/game_textures.h"
#include <algorithm>
#include "Testapp/test.h"

int main() 
{
    InitWindow(screenWidth, screenHeight, "Rouge Snake");
    ToggleBorderlessWindowed();
    SetTargetFPS(60);
    SetExitKey(KEY_NULL); // The game handles pause and quit keys.

    constexpr double fixed_time_step = 1.0 / 60.0;
    double accumulated_time = 0.0;

    {
        GameTextures textures;
        if (!textures.LoadAll()) {
            textures.UnLoadAll();
            CloseWindow();
            return 1;
        }
        RoomCatalog catalog;
        if (!catalog.LoadAll("map/map_manifest.json")) {
            textures.UnLoadAll();
            CloseWindow();
            return 1;
        }
        game game(catalog);
        if (!game.InitGameObject()) {
            textures.UnLoadAll();
            CloseWindow();
            return 1;
        }
        RenderTexture2D display = LoadRenderTexture(screenWidth * render_scale, screenHeight * render_scale);
        if (!IsRenderTextureValid(display)) {
            TraceLog(LOG_ERROR, "Could not create the game display render target");
            UnloadRenderTexture(display);
            textures.UnLoadAll();
            CloseWindow();
            return 1;
        }
        SetTextureFilter(display.texture, TEXTURE_FILTER_POINT);
        const Rectangle source = {0, 0, float(display.texture.width), -float(display.texture.height)};
        TestApp test;
        while (!WindowShouldClose())
        {
            const int window_width = GetScreenWidth();
            const int window_height = GetScreenHeight();
            const float display_scale = std::min(float(window_width) / screenWidth,
                                                 float(window_height) / screenHeight);
            const float display_width = screenWidth * display_scale;
            const float display_height = screenHeight * display_scale;
            const int offset_x = int((window_width - display_width) / 2.0f);
            const int offset_y = int((window_height - display_height) / 2.0f);
            const Rectangle destination = {float(offset_x), float(offset_y), display_width, display_height};
            SetMouseOffset(-offset_x, -offset_y);
            if (display_scale > 0.0f) {
                SetMouseScale(1.0f / display_scale, 1.0f / display_scale);
            }

            double frame_time = GetFrameTime();
            frame_time = std::min(frame_time, 0.25);
            accumulated_time += frame_time;
            
            if ((game.state.currentScreen == MAIN_MENU || game.state.currentScreen == GAMEOVER) &&
                IsKeyPressed(KEY_ESCAPE)) break;
            game.ReadInput();
            if (game.state.currentScreen == STAGE) {
                test.ModifySnakeHp(game.spawn_snake, 2, game.detached_soldiers);
                test.RecruitSoldier(game.spawn_snake);
            }
            while (accumulated_time >= fixed_time_step) {
                game.FixUpdate(static_cast<float>(fixed_time_step));
                accumulated_time -= fixed_time_step;
            }

            BeginTextureMode(display);
            ClearBackground(BLACK);
            game.Draw(textures);
            EndTextureMode();

            BeginDrawing();
            ClearBackground(BLACK);
            DrawTexturePro(display.texture, source, destination, {}, 0.0f, WHITE);
            EndDrawing();
        }
        UnloadRenderTexture(display);
        textures.UnLoadAll();
    }
    CloseWindow();
}

