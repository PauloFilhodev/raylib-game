#include "raylib.h"
#include "raymath.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "game_types.h"
#include "levels.h"
#include "player.h"
#include "blocks.h"
#include "assets.h"
#include "lighting.h"

#define WINDOW_WIDTH (MAP_COLS * TILE_SIZE)  // 1280
#define WINDOW_HEIGHT (MAP_ROWS * TILE_SIZE) // 720

// Maior passo de tempo aceito por frame. Evita que um travamento da janela
// (arrastar, minimizar) faça o jogador atravessar paredes ou o timer saltar.
#define MAX_DT 0.05f
#define MAX_MENU_LEVELS 12 // fases listadas no menu

typedef enum
{
    STATE_MENU,
    STATE_PLAYING,
    STATE_PAUSED,
    STATE_GAMEOVER,
    STATE_WIN,
    STATE_ERROR
} GameState;

// Procura a pasta que contem "levels/" (cwd, pasta do exe e pastas acima) e entra nela.
// Assim o jogo funciona rodando de src/, de src/output/ ou clicando no .exe.
static void FindGameFolder(void)
{
    const char *bases[] = {"", "../", "../../", NULL};

    for (int i = 0; bases[i]; i++)
    {
        if (DirectoryExists(TextFormat("%slevels", bases[i])))
        {
            if (i > 0)
                ChangeDirectory(bases[i]);
            return;
        }
    }

    const char *app = GetApplicationDirectory();
    const char *rel[] = {"", "../", "../../"};

    for (int i = 0; i < 3; i++)
    {
        const char *dir = TextFormat("%s%slevels", app, rel[i]);
        if (DirectoryExists(dir))
        {
            ChangeDirectory(TextFormat("%s%s", app, rel[i]));
            return;
        }
    }
}

static const char *LevelPath(int number)
{
    static char path[64];
    snprintf(path, sizeof path, "levels/level%d.txt", number);
    return path;
}

// Conta as fases consecutivas a partir de level1.txt
static int CountLevels(void)
{
    int n = 0;
    while (FileExists(LevelPath(n + 1)))
        n++;
    return n;
}

// ---------------------------------------------------------------------------------------------
// CARREGAMENTO DO LEVEL

static void StopPhaseAudio(bool *last10Triggered)
{
    StopSfx(gAssets.sndLast10);
    StopSfx(gAssets.sndPhaseStart);
    StopSfx(gAssets.sndGameOver);
    *last10Triggered = false;
}

static bool StartLevel(int number, Level *lvl, Player *p, float *timeLeft, bool *last10Triggered)
{
    if (!LoadLevel(LevelPath(number), lvl))
        return false;

    lvl->levelNumber = number;
    InitPlayer(p, lvl->spawnPlayer);
    *timeLeft = lvl->timeLimit;
    StopPhaseAudio(last10Triggered);
    PlaySfx(gAssets.sndPhaseStart);

    return true;
}

// ---------------------------------------------------------------------------------------------
// DESENHO

static void DrawCenteredText(const char *text, int y, int size, Color color)
{
    DrawText(text, (WINDOW_WIDTH - MeasureText(text, size)) / 2, y, size, color);
}

// Obs.: a fonte padrão da raylib não tem acentos, por isso os textos da tela são sem acento.
static void DrawHUD(const Level *lvl, const Player *p, float timeLeft)
{
    // Linha de cima (parede)
    DrawText(TextFormat("Fase %d - %s", lvl->levelNumber, lvl->levelName), 12, 10, 20, WHITE);
    DrawText(TextFormat("Slots: %d/%d", CountFilledSlots(lvl), lvl->blockSlots), 520, 10, 20, WHITE);
    DrawText(TextFormat("Tempo: %.1f", timeLeft), 1090, 10, 20, timeLeft <= 10.0f ? RED : WHITE);

    // Linha de baixo (parede)
    int y = WINDOW_HEIGHT - 30;
    int statusX = 12;

    if (p->stunTimer > 0.0f)
    {
        const char *msg = TextFormat("ATORDOADO! %.1fs", p->stunTimer);
        DrawText(msg, statusX, y, 20, YELLOW);
        statusX += MeasureText(msg, 20) + 18;
    }
    if (p->reverseTimer > 0.0f)
    {
        const char *msg = TextFormat("CONTROLES INVERTIDOS! %.1fs", p->reverseTimer);
        DrawText(msg, statusX, y, 20, MAGENTA);
        statusX += MeasureText(msg, 20) + 18;
    }
    if (p->slowTimer > 0.0f)
    {
        const char *msg = TextFormat("CHOQUE! %.1fs", p->slowTimer);
        DrawText(msg, statusX, y, 20, SKYBLUE);
    }

    DrawText("WASD: mover | ESPACO: pegar/soltar | P: pausa", 700, y, 20, LIGHTGRAY);
}

// ---------------------------------------------------------------------------------------------

int main(void)
{
    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Byte Bound");
    InitAudioDevice();
    SetTargetFPS(60);

    FindGameFolder(); // garante que "levels/" e "assets/" sejam achados
    LoadAssets();     // texturas e sons (precisa da janela e audio abertos)
    InitLighting(WINDOW_WIDTH, WINDOW_HEIGHT);

    if (IsAudioDeviceReady() && IsMusicValid(gAssets.ambientMusic))
        PlayMusicStream(gAssets.ambientMusic);

    Player player = {0};
    Level level = {0};
    int currentLevel = 1;
    float timeLeft = 0.0f;
    bool last10Triggered = false;
    GameState state = STATE_MENU;
    const char *endReason = "";
    bool hasNextLevel = false;
    int levelCount = CountLevels();
    int selected = 1; // fase escolhida no menu (1..levelCount)

    // Nomes das fases para o menu (lidos uma vez, não a cada frame)
    static char levelNames[MAX_MENU_LEVELS][64];
    if (levelCount > MAX_MENU_LEVELS)
        levelCount = MAX_MENU_LEVELS;
    for (int i = 1; i <= levelCount; i++)
    {
        Level preview = {0};
        if (LoadLevel(LevelPath(i), &preview))
            snprintf(levelNames[i - 1], sizeof levelNames[0], "Fase %d - %s", i, preview.levelName);
        else
            snprintf(levelNames[i - 1], sizeof levelNames[0], "Fase %d (ERRO no arquivo)", i);
    }

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();
        if (dt > MAX_DT)
            dt = MAX_DT;

        if (IsAudioDeviceReady() && IsMusicValid(gAssets.ambientMusic))
            UpdateMusicStream(gAssets.ambientMusic);

        // ATUALIZAÇÕES DO JOGO
        switch (state)
        {
        case STATE_MENU:
            if (levelCount > 0)
            {
                if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
                {
                    selected = selected % levelCount + 1;
                    PlaySfx(gAssets.sndMenuSelect);
                }
                if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
                {
                    selected = (selected + levelCount - 2) % levelCount + 1;
                    PlaySfx(gAssets.sndMenuSelect);
                }

                if (IsKeyPressed(KEY_ENTER))
                {
                    currentLevel = selected;
                    state = StartLevel(currentLevel, &level, &player, &timeLeft, &last10Triggered) ? STATE_PLAYING : STATE_ERROR;
                }
            }
            break;

        case STATE_PLAYING:
            if (IsKeyPressed(KEY_P))
            {
                PauseSfx(gAssets.sndLast10);
                state = STATE_PAUSED;
                break;
            }

            timeLeft -= dt;

            UpdateBusCycle(&level, dt);
            UpdatePlayer(&player, &level, dt);
            UpdateEnemies(&level, dt);
            UpdateSlots(&level, dt);
            timeLeft += PickUpOrReleaseBlock(&player, &level);
            UpdateDoors(&level);

            {
                float busShock = CheckBusShock(&player, &level);
                timeLeft -= busShock;
                float enemyPenalty = 0.0f;
                bool killed = CheckEnemyCollisions(&player, &level, &enemyPenalty);
                timeLeft -= enemyPenalty;

                // Vitória tem prioridade: encaixar o último bloco no mesmo frame
                // do toque do vírus ou do fim do tempo não deve contar como derrota.
                if (CountFilledSlots(&level) == level.blockSlots)
                {
                    StopPhaseAudio(&last10Triggered);
                    hasNextLevel = FileExists(LevelPath(currentLevel + 1));
                    state = STATE_WIN;
                }
                else if (killed)
                {
                    StopPhaseAudio(&last10Triggered);
                    PlaySfx(gAssets.sndGameOver);
                    endReason = "VIRUS DETECTADO! Voce foi infectado.";
                    state = STATE_GAMEOVER;
                }
                else if (timeLeft <= 0.0f)
                {
                    timeLeft = 0.0f;
                    StopPhaseAudio(&last10Triggered);
                    PlaySfx(gAssets.sndGameOver);
                    endReason = "SYSTEM FREEZE! O tempo acabou.";
                    state = STATE_GAMEOVER;
                }
                else
                {
                    if (busShock > 0.0f || enemyPenalty > 0.0f)
                        PlaySfx(gAssets.sndDamage);

                    if (timeLeft <= 10.0f && !last10Triggered)
                    {
                        PlaySfx(gAssets.sndLast10);
                        last10Triggered = true;
                    }
                    else if (timeLeft > 10.0f && last10Triggered)
                    {
                        StopSfx(gAssets.sndLast10);
                        last10Triggered = false;
                    }
                }
            }
            break;

        case STATE_PAUSED:
            if (IsKeyPressed(KEY_P))
            {
                ResumeSfx(gAssets.sndLast10);
                state = STATE_PLAYING;
            }
            else if (IsKeyPressed(KEY_R))
                state = StartLevel(currentLevel, &level, &player, &timeLeft, &last10Triggered) ? STATE_PLAYING : STATE_ERROR;
            else if (IsKeyPressed(KEY_M))
            {
                StopPhaseAudio(&last10Triggered);
                state = STATE_MENU;
            }
            break;

        case STATE_GAMEOVER:
            if (IsKeyPressed(KEY_R))
                state = StartLevel(currentLevel, &level, &player, &timeLeft, &last10Triggered) ? STATE_PLAYING : STATE_ERROR;
            else if (IsKeyPressed(KEY_M))
            {
                StopPhaseAudio(&last10Triggered);
                state = STATE_MENU;
            }
            break;

        case STATE_WIN:
            if (hasNextLevel && IsKeyPressed(KEY_ENTER))
            {
                currentLevel++;
                state = StartLevel(currentLevel, &level, &player, &timeLeft, &last10Triggered) ? STATE_PLAYING : STATE_ERROR;
            }
            else if (IsKeyPressed(KEY_M))
            {
                StopPhaseAudio(&last10Triggered);
                selected = currentLevel;
                state = STATE_MENU;
            }
            break;

        case STATE_ERROR:
            if (IsKeyPressed(KEY_M))
            {
                StopPhaseAudio(&last10Triggered);
                state = STATE_MENU;
            }
            break;
        }

        // RENDERIZAÇÃO DO JOGO
        BeginDrawing();
        ClearBackground(BLACK);

        if (state == STATE_MENU)
        {
            DrawCenteredText("BYTE BOUND", 80, 60, GREEN);
            DrawCenteredText("Escolha a fase", 170, 24, LIGHTGRAY);

            if (levelCount == 0)
            {
                DrawCenteredText("Nenhuma fase encontrada (levels/level1.txt).", 300, 24, RED);
            }

            for (int i = 1; i <= levelCount; i++)
            {
                const char *name = levelNames[i - 1];
                Color c = (i == selected) ? YELLOW : WHITE;
                DrawCenteredText(i == selected ? TextFormat("> %s <", name) : name, 230 + (i - 1) * 40, 28, c);
            }

            DrawCenteredText("W/S ou setas: escolher | ENTER: jogar | ESC: sair", WINDOW_HEIGHT - 60, 20, LIGHTGRAY);
        }
        else if (state == STATE_ERROR)
        {
            DrawCenteredText("ERRO AO CARREGAR A FASE", 270, 40, RED);
            DrawCenteredText(TextFormat("Arquivo: %s", LevelPath(currentLevel)), 340, 24, WHITE);
            DrawCenteredText("Veja o terminal para saber a linha do erro.", 380, 20, LIGHTGRAY);
            DrawCenteredText("Rode o jogo a partir da pasta que contem 'levels/'.", 410, 20, LIGHTGRAY);
            DrawCenteredText("M: voltar ao menu", 450, 20, LIGHTGRAY);
        }
        else
        {
            DrawLevel(&level);
            DrawMemSlots(&level);
            DrawEnemies(&level);
            DrawPlayer(&player);
            DrawMemBlocks(&level); // depois do player: o bloco carregado fica visível
            DrawLighting(&level, &player, timeLeft);
            DrawHUD(&level, &player, timeLeft);

            if (state == STATE_PAUSED)
            {
                DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, Fade(BLACK, 0.7f));
                DrawCenteredText("PAUSADO", 260, 60, WHITE);
                DrawCenteredText("P: continuar | R: reiniciar a fase | M: menu", 350, 20, LIGHTGRAY);
            }
            else if (state == STATE_GAMEOVER)
            {
                DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, Fade(BLACK, 0.7f));
                DrawCenteredText("GAME OVER", 260, 60, RED);
                DrawCenteredText(endReason, 340, 24, WHITE);
                DrawCenteredText("R: tentar de novo | M: menu", 390, 20, LIGHTGRAY);
            }
            else if (state == STATE_WIN)
            {
                DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, Fade(BLACK, 0.7f));
                DrawCenteredText("FASE CONCLUIDA!", 260, 60, GREEN);
                DrawCenteredText(TextFormat("Tempo restante: %.1fs", timeLeft), 340, 24, WHITE);
                if (hasNextLevel)
                    DrawCenteredText("ENTER: proxima fase | M: menu", 390, 20, LIGHTGRAY);
                else
                    DrawCenteredText("Voce terminou todas as fases! M: menu | ESC: sair", 390, 20, LIGHTGRAY);
            }
        }

        EndDrawing();
    }

    UnloadLighting();
    UnloadAssets();
    if (IsAudioDeviceReady())
        CloseAudioDevice();
    CloseWindow();

    return 0;
}