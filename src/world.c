#include "world.h"
#include <stdlib.h>
#include <math.h>

void World_Init(World *world) {
    world->count = 9; // 3x3 grid
    world->render_distance = 10;
    world->chunks = malloc(sizeof(Chunk) * world->count);
    
    for (int cx = 0; cx < 3; cx++) {
        for (int cz = 0; cz < 3; cz++) {
            int i = cx + cz * 3;
            world->chunks[i].chunkX = cx;
            world->chunks[i].chunkZ = cz;
            
            for (int x = 0; x < CHUNK_SIZE; x++) {
                for (int y = 0; y < CHUNK_SIZE; y++) {
                    for (int z = 0; z < CHUNK_SIZE; z++) {
                        if (y == 0) {
                            world->chunks[i].blocks[x][y][z] = 1;
                        } else {
                            world->chunks[i].blocks[x][y][z] = 0;
                        }
                    }
                }
            }
        }
    }
}

void World_Update(World *world, Vector3 playerPos) {
    (void)world;
    (void)playerPos;
}

void World_Draw(World *world) {
    for (int i = 0; i < world->count; i++) {
        int offsetX = world->chunks[i].chunkX * CHUNK_SIZE;
        int offsetZ = world->chunks[i].chunkZ * CHUNK_SIZE;
        for (int x = 0; x < CHUNK_SIZE; x++) {
            for (int y = 0; y < CHUNK_SIZE; y++) {
                for (int z = 0; z < CHUNK_SIZE; z++) {
                    if (world->chunks[i].blocks[x][y][z] == 1) {
                        Vector3 pos = {(float)(offsetX + x) + 0.5f, (float)y + 0.5f, (float)(offsetZ + z) + 0.5f};
                        DrawCube(pos, 1.0f, 1.0f, 1.0f, GRAY);
                        DrawCubeWires(pos, 1.0f, 1.0f, 1.0f, DARKGRAY);
                    }
                }
            }
        }
    }
}

int World_Raycast(World *world, Vector3 origin, Vector3 dir, Vector3 *outHit) {
    int x = (int)floorf(origin.x);
    int y = (int)floorf(origin.y);
    int z = (int)floorf(origin.z);

    float stepX = (dir.x > 0) ? 1 : -1;
    float stepY = (dir.y > 0) ? 1 : -1;
    float stepZ = (dir.z > 0) ? 1 : -1;

    float tDeltaX = (dir.x == 0) ? INFINITY : fabsf(1.0f / dir.x);
    float tDeltaY = (dir.y == 0) ? INFINITY : fabsf(1.0f / dir.y);
    float tDeltaZ = (dir.z == 0) ? INFINITY : fabsf(1.0f / dir.z);

    float tMaxX = (dir.x > 0) ? ((x + 1.0f - origin.x) * tDeltaX) : ((origin.x - x) * tDeltaX);
    float tMaxY = (dir.y > 0) ? ((y + 1.0f - origin.y) * tDeltaY) : ((origin.y - y) * tDeltaY);
    float tMaxZ = (dir.z > 0) ? ((z + 1.0f - origin.z) * tDeltaZ) : ((origin.z - z) * tDeltaZ);

    for (int i = 0; i < 100; i++) { // Max steps
        if (x >= 0 && x < 3 * CHUNK_SIZE && y >= 0 && y < CHUNK_SIZE && z >= 0 && z < 3 * CHUNK_SIZE) {
            int chunkX = x / CHUNK_SIZE;
            int chunkZ = z / CHUNK_SIZE;
            int chunkI = chunkX + chunkZ * 3;
            int blockX = x % CHUNK_SIZE;
            int blockZ = z % CHUNK_SIZE;
            
            if (world->chunks[chunkI].blocks[blockX][y][blockZ] == 1) {
                *outHit = (Vector3){(float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f};
                return 1;
            }
        }

        if (tMaxX < tMaxY) {
            if (tMaxX < tMaxZ) {
                x += (int)stepX;
                tMaxX += tDeltaX;
            } else {
                z += (int)stepZ;
                tMaxZ += tDeltaZ;
            }
        } else {
            if (tMaxY < tMaxZ) {
                y += (int)stepY;
                tMaxY += tDeltaY;
            } else {
                z += (int)stepZ;
                tMaxZ += tDeltaZ;
            }
        }
    }
    return 0;
}
