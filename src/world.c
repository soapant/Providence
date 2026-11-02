#include "world.h"
#include <stdlib.h>

void World_Init(World *world) {
    world->count = 1;
    world->render_distance = 10;
    world->chunks = malloc(sizeof(Chunk) * world->count);
}

void World_Update(World *world, Vector3 playerPos) {

}

void World_Draw(World *world) {
    DrawGrid(CHUNK_SIZE * world->render_distance, 1.0f);
    Ray ray = GetMouseRay((Vector2){ (float)GetScreenWidth() / 2.0f, (float)GetScreenHeight() / 2.0f }, camera);
}
