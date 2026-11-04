#include "world.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

static int World_GetBlock(World *world, int x, int y, int z) {
    if (x < 0 || x >= 3 * CHUNK_SIZE) return 0;
    if (y < 0 || y >= CHUNK_SIZE) return 0;
    if (z < 0 || z >= 3 * CHUNK_SIZE) return 0;
    int chunkX = x / CHUNK_SIZE;
    int chunkZ = z / CHUNK_SIZE;
    int chunkI = chunkX + chunkZ * 3;
    int blockX = x % CHUNK_SIZE;
    int blockZ = z % CHUNK_SIZE;
    return world->chunks[chunkI].blocks[blockX][y][blockZ];
}

void Chunk_GenerateMesh(World *world, Chunk *chunk) {
    int maxVerts = CHUNK_SIZE * CHUNK_SIZE * CHUNK_SIZE * 36;
    Vector3 *vertices = malloc(maxVerts * sizeof(Vector3));
    Vector3 *normals = malloc(maxVerts * sizeof(Vector3));
    Color *colors = malloc(maxVerts * sizeof(Color));
    int vertCount = 0;

    int offsetX = chunk->chunkX * CHUNK_SIZE;
    int offsetZ = chunk->chunkZ * CHUNK_SIZE;

    for (int x = 0; x < CHUNK_SIZE; x++) {
        for (int y = 0; y < CHUNK_SIZE; y++) {
            for (int z = 0; z < CHUNK_SIZE; z++) {
                if (chunk->blocks[x][y][z] == 0) continue;

                int gx = chunk->chunkX * CHUNK_SIZE + x;
                int gz = chunk->chunkZ * CHUNK_SIZE + z;
                bool faceTop    = (World_GetBlock(world, gx, y + 1, gz) == 0);
                bool faceBottom = (World_GetBlock(world, gx, y - 1, gz) == 0);
                bool faceLeft   = (World_GetBlock(world, gx - 1, y, gz) == 0);
                bool faceRight  = (World_GetBlock(world, gx + 1, y, gz) == 0);
                bool faceFront  = (World_GetBlock(world, gx, y, gz + 1) == 0);
                bool faceBack   = (World_GetBlock(world, gx, y, gz - 1) == 0);

                float fx = (float)(offsetX + x);
                float fy = (float)y;
                float fz = (float)(offsetZ + z);

                Color faceColor = GRAY;
                if (faceTop) {
                    vertices[vertCount] = (Vector3){fx, fy + 1.0f, fz}; normals[vertCount] = (Vector3){0, 1, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy + 1.0f, fz + 1.0f}; normals[vertCount] = (Vector3){0, 1, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f}; normals[vertCount] = (Vector3){0, 1, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy + 1.0f, fz}; normals[vertCount] = (Vector3){0, 1, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f}; normals[vertCount] = (Vector3){0, 1, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy + 1.0f, fz}; normals[vertCount] = (Vector3){0, 1, 0}; colors[vertCount] = faceColor; vertCount++;
                }
                if (faceBottom) {
                    vertices[vertCount] = (Vector3){fx, fy, fz}; normals[vertCount] = (Vector3){0, -1, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy, fz}; normals[vertCount] = (Vector3){0, -1, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy, fz + 1.0f}; normals[vertCount] = (Vector3){0, -1, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy, fz}; normals[vertCount] = (Vector3){0, -1, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy, fz + 1.0f}; normals[vertCount] = (Vector3){0, -1, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy, fz + 1.0f}; normals[vertCount] = (Vector3){0, -1, 0}; colors[vertCount] = faceColor; vertCount++;
                }
                if (faceLeft) {
                    vertices[vertCount] = (Vector3){fx, fy, fz}; normals[vertCount] = (Vector3){-1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy + 1.0f, fz + 1.0f}; normals[vertCount] = (Vector3){-1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy + 1.0f, fz}; normals[vertCount] = (Vector3){-1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy, fz}; normals[vertCount] = (Vector3){-1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy, fz + 1.0f}; normals[vertCount] = (Vector3){-1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy + 1.0f, fz + 1.0f}; normals[vertCount] = (Vector3){-1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                }
                if (faceRight) {
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy, fz}; normals[vertCount] = (Vector3){1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy + 1.0f, fz}; normals[vertCount] = (Vector3){1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f}; normals[vertCount] = (Vector3){1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy, fz}; normals[vertCount] = (Vector3){1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f}; normals[vertCount] = (Vector3){1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy, fz + 1.0f}; normals[vertCount] = (Vector3){1, 0, 0}; colors[vertCount] = faceColor; vertCount++;
                }
                if (faceFront) {
                    vertices[vertCount] = (Vector3){fx, fy, fz + 1.0f}; normals[vertCount] = (Vector3){0, 0, 1}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f}; normals[vertCount] = (Vector3){0, 0, 1}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy + 1.0f, fz + 1.0f}; normals[vertCount] = (Vector3){0, 0, 1}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy, fz + 1.0f}; normals[vertCount] = (Vector3){0, 0, 1}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy, fz + 1.0f}; normals[vertCount] = (Vector3){0, 0, 1}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f}; normals[vertCount] = (Vector3){0, 0, 1}; colors[vertCount] = faceColor; vertCount++;
                }
                if (faceBack) {
                    vertices[vertCount] = (Vector3){fx, fy, fz}; normals[vertCount] = (Vector3){0, 0, -1}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy + 1.0f, fz}; normals[vertCount] = (Vector3){0, 0, -1}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy, fz}; normals[vertCount] = (Vector3){0, 0, -1}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy, fz}; normals[vertCount] = (Vector3){0, 0, -1}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx, fy + 1.0f, fz}; normals[vertCount] = (Vector3){0, 0, -1}; colors[vertCount] = faceColor; vertCount++;
                    vertices[vertCount] = (Vector3){fx + 1.0f, fy + 1.0f, fz}; normals[vertCount] = (Vector3){0, 0, -1}; colors[vertCount] = faceColor; vertCount++;
                }
            }
        }
    }

    Mesh mesh = { 0 };
    mesh.vertexCount = vertCount;
    mesh.triangleCount = vertCount / 3;
    mesh.vertices = (float *)vertices;
    mesh.normals = (float *)normals;
    mesh.colors = (unsigned char *)colors;
    
    mesh.texcoords = malloc(vertCount * 2 * sizeof(float));
    for (int i = 0; i < vertCount * 2; i++) mesh.texcoords[i] = 0;

    UploadMesh(&mesh, false);
    chunk->model = LoadModelFromMesh(mesh);
}

void World_Init(World *world) {
    world->count = 9;
    world->render_distance = 10;
    world->chunks = calloc(world->count, sizeof(Chunk));
    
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

    for (int cx = 0; cx < 3; cx++) {
        for (int cz = 0; cz < 3; cz++) {
            int i = cx + cz * 3;
            Chunk_GenerateMesh(world, &world->chunks[i]);
        }
    }
}

void World_Update(World *world, Vector3 playerPos) {
    (void)world;
    (void)playerPos;
}

void World_Draw(World *world) {
    for (int i = 0; i < world->count; i++) {
        DrawModel(world->chunks[i].model, (Vector3){0, 0, 0}, 1.0f, WHITE);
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

    for (int i = 0; i < 100; i++) {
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

void World_Unload(World *world) {
    for (int i = 0; i < world->count; i++) {
        UnloadModel(world->chunks[i].model);
    }
    free(world->chunks);
}
