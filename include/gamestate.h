#pragma once

enum GameScreen {MAIN_MENU, STAGE, GAMEOVER, PAUSE_MENU, PAUSED};
struct gamestate {
    GameScreen currentScreen = MAIN_MENU;
};
