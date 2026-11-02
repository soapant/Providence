#include "raylib.h"

int main(void) {
    InitWindow(800,600,"IndieGame");
    while (!WindowShouldClose()) {
       BeginDrawing();
       ClearBackground((Color){.r=100,.g=100,.b=100});
       EndDrawing();
    }
}
