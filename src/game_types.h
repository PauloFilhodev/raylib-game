#ifndef GAME_TYPES_H
#define GAME_TYPES_H

#include <raylib.h>
#include <stdbool.h>

#define MAP_ROWS 18
#define MAP_COLS 32
#define TILE_SIZE 40

#define MAX_MEM_BLOCKS 10
#define MAX_SLOT_BLOCKS 10
#define MAX_ENEMIES 10 // ids de 0 a 9 no arquivo do mapa
#define MAX_DOORS 16   // portas de 'K' a 'Z'

// BLOCO DE MEMÓRIA
typedef struct MemoryBlock
{
    bool isCarried;
    bool isPlaced;
    int slotIndex; // índice do slot onde está encaixado (-1 = nenhum)

    Vector2 pixelPosition;

    float radius;
    Color blockColor;

    int blockValue;
} MemoryBlock;

// SLOT DE MEMÓRIA
typedef struct MemorySlot
{
    bool isFilled;
    bool bonusGiven;  // true se o bonus de tempo deste slot ja foi entregue
    float errorTimer; // > 0: piscando em vermelho (bloco de valor errado solto aqui)

    Vector2 pixelPosition;

    Color slotColor;

    int slotValue;
} MemorySlot;

// TIPOS DE TILE
typedef enum
{
    TILE_FLOOR = 0,
    TILE_WALL = 1,
    TILE_BUS = 2, // trilha de barramento (pulsa entre neutro, aviso e ativo)
    TILE_DOOR = 3 // porta ligada a um slot de memoria (K-Z)
} TileType;

// PORTAS (abrem ao preencher o slot correspondente e ficam abertas na tentativa)
typedef struct Door
{
    bool defined;   // true se existe linha @door para esta letra
    bool usedInMap; // true se a letra aparece no mapa
    bool isOpen;    // true quando aberta (nao fecha ao pegar o bloco de volta)
    int slotValue;  // valor do slot (1..10 para A..J)
    Color color;    // cor do slot vinculado
} Door;

// FASES DO PULSO DE BARRAMENTO
typedef enum
{
    BUS_IDLE = 0,
    BUS_WARNING = 1,
    BUS_ACTIVE = 2
} BusPhase;

typedef struct BusCycle
{
    float period;  // duracao total do ciclo (segundos)
    float active;  // duracao da fase ativa no fim do ciclo (segundos)
    float warning; // duracao do aviso logo antes da fase ativa (segundos)
    float timer;   // tempo atual no ciclo [0, period)
} BusCycle;

// INIMIGOS
typedef enum
{
    ENEMY_KILL,   // 'K': perde a fase
    ENEMY_STUN,   // 'S': atordoa o jogador
    ENEMY_REVERSE // 'R': inverte os controles
} EnemyType;

typedef struct Enemy
{
    EnemyType type;
    Vector2 a, b; // extremos da patrulha (pixels, centro do tile)
    Vector2 pos;  // posição atual
    float speed;  // pixels/segundo
    float half;   // metade do lado do quadrado (hitbox)
    bool toB;     // true = indo para B
} Enemy;

// LEVEL
typedef struct Level
{
    int levelNumber;
    char levelName[64];
    float timeLimit;
    float slotBonusTime; // segundos extras ganhos ao preencher um slot pela primeira vez
    bool darkEnabled;

    int tileMap[MAP_ROWS][MAP_COLS];
    int doorId[MAP_ROWS][MAP_COLS]; // indice 0..15 ('K'..'Z') quando tileMap == TILE_DOOR

    Vector2 spawnPlayer;

    int blockCount, blockSlots;
    MemoryBlock memoryBlock[MAX_MEM_BLOCKS];
    MemorySlot memorySlot[MAX_SLOT_BLOCKS];

    Door doors[MAX_DOORS];

    int enemyCount;
    Enemy enemy[MAX_ENEMIES];

    BusCycle bus;
} Level;

// PLAYER
typedef struct Player
{
    Vector2 playerPosition;
    float speed;
    float radius;

    bool isHoldingBlock;
    MemoryBlock *carryingBlock;

    float stunTimer;    // > 0: atordoado (não se move nem pega/solta)
    float reverseTimer; // > 0: controles invertidos
    float immuneTimer;  // > 0: não sofre stun/reverse de novo (evita repetir a cada frame)

    float slowTimer;       // > 0: velocidade reduzida por choque no barramento
    float speedMultiplier; // multiplicador atual de velocidade
    float shockImmune;     // > 0: evita aplicar choque em todo frame
} Player;

#endif