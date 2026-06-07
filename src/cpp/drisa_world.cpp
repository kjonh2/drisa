/*
 * Drisa Virtual World - 3D FPS World with Raylib
 * Uses only raylib (no windows.h) to avoid macro conflicts
 */

#include "raylib.h"
#include "raymath.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

#define MAX_CHAT_LINES 10
#define GRID_SIZE 20
#define WALL_HEIGHT 4.0f
#define BLOCK_SIZE 4.0f
#define PLAYER_HEIGHT 2.0f
#define MOVE_SPEED 10.0f
#define MOUSE_SENS 0.003f
#define JUMP_SPEED 8.0f
#define GRAVITY 20.0f

static char g_chatHistory[MAX_CHAT_LINES][256];
static int g_chatHistoryCount = 0;
static float g_playerVelY = 0.0f;
static bool g_isGrounded = true;

static inline Vector3 V3(float x, float y, float z) { Vector3 v = {x, y, z}; return v; }
static inline Color C(unsigned char r, unsigned char g, unsigned char b, unsigned char a) { Color c = {r, g, b, a}; return c; }

void AddChat(const char* text) {
    if (g_chatHistoryCount >= MAX_CHAT_LINES) {
        for (int i = 0; i < MAX_CHAT_LINES - 1; i++)
            strcpy_s(g_chatHistory[i], sizeof(g_chatHistory[i]), g_chatHistory[i + 1]);
        g_chatHistoryCount = MAX_CHAT_LINES - 1;
    }
    strncpy_s(g_chatHistory[g_chatHistoryCount], sizeof(g_chatHistory[g_chatHistoryCount]), text, 255);
    g_chatHistory[g_chatHistoryCount][255] = '\0';
    g_chatHistoryCount++;
}

static bool g_worldMap[GRID_SIZE][GRID_SIZE];

void GenerateWorld() {
    for (int z = 0; z < GRID_SIZE; z++)
        for (int x = 0; x < GRID_SIZE; x++) {
            if (x == 0 || x == GRID_SIZE-1 || z == 0 || z == GRID_SIZE-1)
                g_worldMap[z][x] = true;
            else if (x % 6 == 0 && z % 6 == 0 && x > 2 && z > 2 && x < GRID_SIZE-3 && z < GRID_SIZE-3)
                g_worldMap[z][x] = true;
            else if ((x == 10 && z > 4 && z < 14) || (z == 10 && x > 4 && x < 14))
                g_worldMap[z][x] = true;
            else
                g_worldMap[z][x] = false;
        }
}

bool CheckCollision3D(Vector3 pos, float radius) {
    int cx = (int)(pos.x / BLOCK_SIZE);
    int cz = (int)(pos.z / BLOCK_SIZE);
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            int bx = cx + dx, bz = cz + dz;
            if (bx >= 0 && bx < GRID_SIZE && bz >= 0 && bz < GRID_SIZE && g_worldMap[bz][bx]) {
                float wallX = bx * BLOCK_SIZE;
                float wallZ = bz * BLOCK_SIZE;
                if (pos.x + radius > wallX && pos.x - radius < wallX + BLOCK_SIZE &&
                    pos.z + radius > wallZ && pos.z - radius < wallZ + BLOCK_SIZE &&
                    pos.y < WALL_HEIGHT)
                    return true;
            }
        }
    return false;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    InitWindow(1280, 720, "Drisa - Mundo Virtual");
    ToggleFullscreen();
    SetTargetFPS(60);
    DisableCursor();
    
    Camera3D camera = {0};
    camera.position = V3(10.0f, PLAYER_HEIGHT, 10.0f);
    camera.target = V3(10.0f, PLAYER_HEIGHT, 11.0f);
    camera.up = V3(0.0f, 1.0f, 0.0f);
    camera.fovy = 75.0f;
    camera.projection = CAMERA_PERSPECTIVE;
    
    GenerateWorld();
    
    Color wallColor = C(100, 100, 110, 255);
    Color wallColorDark = C(80, 80, 90, 255);
    Color groundColor = C(50, 150, 50, 255);
    
    AddChat("=== Drisa Mundo Virtual ===");
    AddChat("WASD: Mover | Espaco: Saltar");
    AddChat("Rato: Olhar | ESC: Sair");
    
    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        
        Vector2 mouseDelta = GetMouseDelta();
        float yaw = atan2f(camera.target.x - camera.position.x, camera.target.z - camera.position.z);
        float pitch = asinf((camera.target.y - camera.position.y) / fmaxf(Vector3Distance(camera.position, camera.target), 0.1f));
        yaw -= mouseDelta.x * MOUSE_SENS;
        pitch -= mouseDelta.y * MOUSE_SENS;
        pitch = fmaxf(-1.5f, fminf(1.5f, pitch));
        float dist = fmaxf(Vector3Distance(camera.position, camera.target), 0.1f);
        camera.target.x = camera.position.x + dist * sinf(yaw) * cosf(pitch);
        camera.target.y = camera.position.y + dist * sinf(pitch);
        camera.target.z = camera.position.z + dist * cosf(yaw) * cosf(pitch);
        
        Vector3 forward = Vector3Subtract(camera.target, camera.position);
        forward.y = 0;
        forward = Vector3Normalize(forward);
        Vector3 right = Vector3CrossProduct(forward, camera.up);
        
        Vector3 moveDir = V3(0, 0, 0);
        if (IsKeyDown(KEY_W)) moveDir = Vector3Add(moveDir, forward);
        if (IsKeyDown(KEY_S)) moveDir = Vector3Subtract(moveDir, forward);
        if (IsKeyDown(KEY_A)) moveDir = Vector3Subtract(moveDir, right);
        if (IsKeyDown(KEY_D)) moveDir = Vector3Add(moveDir, right);
        
        if (Vector3Length(moveDir) > 0) {
            moveDir = Vector3Normalize(moveDir);
            Vector3 newPos = Vector3Add(camera.position, Vector3Scale(moveDir, MOVE_SPEED * dt));
            if (!CheckCollision3D(V3(newPos.x, camera.position.y, camera.position.z), 0.4f))
                camera.position.x = newPos.x;
            if (!CheckCollision3D(V3(camera.position.x, camera.position.y, newPos.z), 0.4f))
                camera.position.z = newPos.z;
        }
        
        if (IsKeyDown(KEY_SPACE) && g_isGrounded) { g_playerVelY = JUMP_SPEED; g_isGrounded = false; }
        g_playerVelY -= GRAVITY * dt;
        camera.position.y += g_playerVelY * dt;
        if (camera.position.y < PLAYER_HEIGHT) { camera.position.y = PLAYER_HEIGHT; g_playerVelY = 0; g_isGrounded = true; }
        camera.target.y = camera.position.y + (camera.target.y - camera.position.y);
        
        if (IsKeyPressed(KEY_ESCAPE)) break;
        
        BeginDrawing();
        ClearBackground(C(135, 206, 235, 255));
        
        BeginMode3D(camera);
        DrawCube(V3(GRID_SIZE*BLOCK_SIZE/2.0f, -1.0f, GRID_SIZE*BLOCK_SIZE/2.0f), GRID_SIZE*BLOCK_SIZE, 2, GRID_SIZE*BLOCK_SIZE, groundColor);
        
        for (int z = 0; z < GRID_SIZE; z++)
            for (int x = 0; x < GRID_SIZE; x++)
                if (g_worldMap[z][x]) {
                    Vector3 pos = V3(x * BLOCK_SIZE + BLOCK_SIZE/2, WALL_HEIGHT/2, z * BLOCK_SIZE + BLOCK_SIZE/2);
                    DrawCube(pos, BLOCK_SIZE*0.95f, WALL_HEIGHT, BLOCK_SIZE*0.95f, wallColor);
                    DrawCubeWires(pos, BLOCK_SIZE, WALL_HEIGHT, BLOCK_SIZE, wallColorDark);
                }
        
        for (int i = 0; i < 5; i++)
            DrawSphere(V3(5 + i * 8, 0.5f, 5 + (i % 3) * 10), 0.5f, C(200, 50, 50, 255));
        for (int i = 0; i < 3; i++)
            DrawCube(V3(15 + i * 12, 0.75f, 15), 1.5f, 1.5f, 1.5f, C(50, 50, 200, 255));
        
        float t = GetTime();
        DrawSphere(V3(25, 2.0f + sinf(t*2)*0.3f, 25), 1.0f, C(147, 51, 234, 255));
        DrawSphere(V3(25, 3.5f + sinf(t*2)*0.3f, 25), 0.3f, C(255, 255, 255, 255));
        
        EndMode3D();
        
        int cx = GetScreenWidth() / 2, cy = GetScreenHeight() / 2;
        DrawRectangle(cx - 1, cy - 10, 2, 20, WHITE);
        DrawRectangle(cx - 10, cy - 1, 20, 2, WHITE);
        
        int chatY = GetScreenHeight() - 30 - g_chatHistoryCount * 22;
        for (int i = 0; i < g_chatHistoryCount; i++) {
            Color c = WHITE;
            if (strstr(g_chatHistory[i], "[Tu]")) c = LIME;
            if (strstr(g_chatHistory[i], "[Drisa]")) c = PURPLE;
            DrawText(g_chatHistory[i], 15, chatY + i * 22, 18, c);
        }
        
        DrawText("WASD: Mover | Espaco: Saltar | Rato: Olhar | ESC: Sair", 15, 15, 16, C(255,255,255,150));
        EndDrawing();
    }
    
    CloseWindow();
    return 0;
}
