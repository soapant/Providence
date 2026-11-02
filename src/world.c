#include "world.h"
#include <stdlib.h>

void World_Init(World *world) {
    world->count = 1;
    world->chunks = malloc(sizeof(Chunk) * world->count);
}

void World_Update(World *world, Vector3 playerPos) {

}

void World_Draw(World *world) {
    DrawGrid(CHUNK_SIZE, 1.0f);
}
