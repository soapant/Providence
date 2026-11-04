#include "world.h"
#include "deps/raymath.h"
#include <stdlib.h>
#include <math.h>

static int World_Side(const World *world) {
    return world->render_distance * 2 + 1;
}

static uint32_t NoiseHash(int x, int y, int z) {
    uint32_t h = (uint32_t)(x * 374761393u)
               ^ (uint32_t)(y * 668265263u)
               ^ (uint32_t)(z * 1440662683u);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static float Hash01(int x, int y, int z) {
    return (float)(NoiseHash(x, y, z) & 0xFFFFFF) / 16777215.0f;
}

static float Smooth(float t) {
    return t * t * (3.0f - 2.0f * t);
}

static float ValueNoise2(float x, float z) {
    int ix = (int)floorf(x), iz = (int)floorf(z);
    float fx = x - (float)ix, fz = z - (float)iz;
    float a = Hash01(ix, 0, iz);
    float b = Hash01(ix + 1, 0, iz);
    float c = Hash01(ix, 0, iz + 1);
    float d = Hash01(ix + 1, 0, iz + 1);
    float sx = Smooth(fx), sz = Smooth(fz);
    float v = a + (b - a) * sx;
    float w = c + (d - c) * sx;
    return v + (w - v) * sz;
}

static float ValueNoise3(float x, float y, float z) {
    int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
    float fx = x - (float)ix, fy = y - (float)iy, fz = z - (float)iz;
    float sx = Smooth(fx), sy = Smooth(fy), sz = Smooth(fz);

    float a = Hash01(ix, iy, iz),     b = Hash01(ix + 1, iy, iz);
    float c = Hash01(ix, iy, iz + 1), d = Hash01(ix + 1, iy, iz + 1);
    float e = Hash01(ix, iy + 1, iz),     f = Hash01(ix + 1, iy + 1, iz);
    float g = Hash01(ix, iy + 1, iz + 1), h = Hash01(ix + 1, iy + 1, iz + 1);

    float v00 = a + (b - a) * sx;
    float v01 = c + (d - c) * sx;
    float v10 = e + (f - e) * sx;
    float v11 = g + (h - g) * sx;

    float w0 = v00 + (v01 - v00) * sz;
    float w1 = v10 + (v11 - v10) * sz;
    return w0 + (w1 - w0) * sy;
}

static int SurfaceHeight(int x, int z) {
    float n = ValueNoise2((float)x * 0.06f, (float)z * 0.06f) * 0.8f
            + ValueNoise2((float)x * 0.18f + 31.7f, (float)z * 0.18f + 31.7f) * 0.2f;
    float h = (n - 0.5f) * 5.0f;
    if (h > -0.3f && h < 0.3f) h = 0.0f;
    return (int)floorf(h);
}

static int DirtDepth(int x, int z) {
    return 3 + (int)(Hash01(x, 7777, z) * 3.0f);
}

static bool IsCave(int x, int y, int z) {
    float c = ValueNoise3((float)x * 0.11f + 500.0f, (float)y * 0.22f + 500.0f, (float)z * 0.11f + 500.0f);
    return c > 0.82f;
}

int World_GetBlock(World *world, int x, int y, int z) {
    int side = World_Side(world);
    if (x < 0 || x >= side * CHUNK_SIZE) return 0;
    if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT) return 0;
    if (z < 0 || z >= side * CHUNK_SIZE) return 0;
    int chunkX = x / CHUNK_SIZE;
    int chunkZ = z / CHUNK_SIZE;
    int chunkI = chunkX + chunkZ * side;
    int blockX = x % CHUNK_SIZE;
    int blockZ = z % CHUNK_SIZE;
    return world->chunks[chunkI].blocks[blockX][y - WORLD_HEIGHT_BASE][blockZ];
}

void World_SetBlock(World *world, int x, int y, int z, BlockId id) {
    int side = World_Side(world);
    if (x < 0 || x >= side * CHUNK_SIZE) return;
    if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT) return;
    if (z < 0 || z >= side * CHUNK_SIZE) return;

    int chunkX = x / CHUNK_SIZE;
    int chunkZ = z / CHUNK_SIZE;
    int blockX = x % CHUNK_SIZE;
    int blockZ = z % CHUNK_SIZE;

    world->chunks[chunkX + chunkZ * side].blocks[blockX][y - WORLD_HEIGHT_BASE][blockZ] = id;

    Chunk_GenerateMesh(world, &world->chunks[chunkX + chunkZ * side]);

    if (blockX == 0 && chunkX > 0) {
        Chunk_GenerateMesh(world, &world->chunks[(chunkX - 1) + chunkZ * side]);
    }
    if (blockX == CHUNK_SIZE - 1 && chunkX < side - 1) {
        Chunk_GenerateMesh(world, &world->chunks[(chunkX + 1) + chunkZ * side]);
    }
    if (blockZ == 0 && chunkZ > 0) {
        Chunk_GenerateMesh(world, &world->chunks[chunkX + (chunkZ - 1) * side]);
    }
    if (blockZ == CHUNK_SIZE - 1 && chunkZ < side - 1) {
        Chunk_GenerateMesh(world, &world->chunks[chunkX + (chunkZ + 1) * side]);
    }
}

static void PushFace(Vector3 *vertices, Vector3 *normals, float *texcoords, int *vertCount,
                            Vector3 bl, Vector3 br, Vector3 tr, Vector3 tl,
                            Vector3 norm, FaceUV fuv) {
    Vector3 verts[] = { bl, br, tr, bl, tr, tl };
    float uvs[] = {
        fuv.u0, fuv.v1,
        fuv.u1, fuv.v1,
        fuv.u1, fuv.v0,
        fuv.u0, fuv.v1,
        fuv.u1, fuv.v0,
        fuv.u0, fuv.v0
    };
    for(int i = 0; i < 6; i++) {
        vertices[*vertCount] = verts[i];
        normals[*vertCount] = norm;
        texcoords[(*vertCount) * 2 + 0] = uvs[i * 2 + 0];
        texcoords[(*vertCount) * 2 + 1] = uvs[i * 2 + 1];
        (*vertCount)++;
    }
}

void Chunk_GenerateMesh(World *world, Chunk *chunk) {
    if (chunk->model.meshes != NULL) {
        UnloadModel(chunk->model);
    }

    int maxVerts = CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE * 36;
    Vector3 *vertices = malloc(maxVerts * sizeof(Vector3));
    Vector3 *normals = malloc(maxVerts * sizeof(Vector3));
    float *texcoords = malloc(maxVerts * 2 * sizeof(float));
    int vertCount = 0;

    int offsetX = chunk->chunkX * CHUNK_SIZE;
    int offsetZ = chunk->chunkZ * CHUNK_SIZE;

    for (int x = 0; x < CHUNK_SIZE; x++) {
        for (int iy = 0; iy < WORLD_HEIGHT; iy++) {
            int y = iy + WORLD_HEIGHT_BASE;
            for (int z = 0; z < CHUNK_SIZE; z++) {
                BlockId blockId = chunk->blocks[x][iy][z];
                if (blockId == 0) continue;

                int gx = chunk->chunkX * CHUNK_SIZE + x;
                int gz = chunk->chunkZ * CHUNK_SIZE + z;
                bool faceTop    = (World_GetBlock(world, gx, y + 1, gz) == 0);
                bool faceBottom = (y != WORLD_HEIGHT_BASE) && (World_GetBlock(world, gx, y - 1, gz) == 0);
                bool faceLeft   = (World_GetBlock(world, gx - 1, y, gz) == 0);
                bool faceRight  = (World_GetBlock(world, gx + 1, y, gz) == 0);
                bool faceFront  = (World_GetBlock(world, gx, y, gz + 1) == 0);
                bool faceBack   = (World_GetBlock(world, gx, y, gz - 1) == 0);

                float fx = (float)(offsetX + x);
                float fy = (float)y;
                float fz = (float)(offsetZ + z);

                if (faceTop) {
                    PushFace(vertices, normals, texcoords, &vertCount,
                        (Vector3){fx, fy + 1.0f, fz + 1.0f}, (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f},
                        (Vector3){fx + 1.0f, fy + 1.0f, fz}, (Vector3){fx, fy + 1.0f, fz},
                        (Vector3){0, 1, 0}, Block_GetFaceUV(blockId, 0));
                }
                if (faceBottom) {
                    PushFace(vertices, normals, texcoords, &vertCount,
                        (Vector3){fx, fy, fz}, (Vector3){fx + 1.0f, fy, fz},
                        (Vector3){fx + 1.0f, fy, fz + 1.0f}, (Vector3){fx, fy, fz + 1.0f},
                        (Vector3){0, -1, 0}, Block_GetFaceUV(blockId, 1));
                }
                if (faceLeft) {
                    PushFace(vertices, normals, texcoords, &vertCount,
                        (Vector3){fx, fy, fz}, (Vector3){fx, fy, fz + 1.0f},
                        (Vector3){fx, fy + 1.0f, fz + 1.0f}, (Vector3){fx, fy + 1.0f, fz},
                        (Vector3){-1, 0, 0}, Block_GetFaceUV(blockId, 2));
                }
                if (faceRight) {
                    PushFace(vertices, normals, texcoords, &vertCount,
                        (Vector3){fx + 1.0f, fy, fz + 1.0f}, (Vector3){fx + 1.0f, fy, fz},
                        (Vector3){fx + 1.0f, fy + 1.0f, fz}, (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f},
                        (Vector3){1, 0, 0}, Block_GetFaceUV(blockId, 3));
                }
                if (faceFront) {
                    PushFace(vertices, normals, texcoords, &vertCount,
                        (Vector3){fx, fy, fz + 1.0f}, (Vector3){fx + 1.0f, fy, fz + 1.0f},
                        (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f}, (Vector3){fx, fy + 1.0f, fz + 1.0f},
                        (Vector3){0, 0, 1}, Block_GetFaceUV(blockId, 4));
                }
                if (faceBack) {
                    PushFace(vertices, normals, texcoords, &vertCount,
                        (Vector3){fx + 1.0f, fy, fz}, (Vector3){fx, fy, fz},
                        (Vector3){fx, fy + 1.0f, fz}, (Vector3){fx + 1.0f, fy + 1.0f, fz},
                        (Vector3){0, 0, -1}, Block_GetFaceUV(blockId, 5));
                }
            }
        }
    }

    if (vertCount > 0) {
        vertices = realloc(vertices, vertCount * sizeof(Vector3));
        normals = realloc(normals, vertCount * sizeof(Vector3));
        texcoords = realloc(texcoords, vertCount * 2 * sizeof(float));
    }

    Mesh mesh = { 0 };
    mesh.vertexCount = vertCount;
    mesh.triangleCount = vertCount / 3;
    mesh.vertices = (float *)vertices;
    mesh.normals = (float *)normals;
    mesh.colors = NULL;
    mesh.texcoords = texcoords;

    UploadMesh(&mesh, false);
    chunk->model = LoadModelFromMesh(mesh);
    chunk->model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = Block_GetAtlasTexture();
}

void World_Init(World *world) {
    world->render_distance = 10;
    int side = World_Side(world);
    world->count = side * side;
    world->chunks = calloc(world->count, sizeof(Chunk));
    
    for (int cx = 0; cx < side; cx++) {
        for (int cz = 0; cz < side; cz++) {
            int i = cx + cz * side;
            world->chunks[i].chunkX = cx;
            world->chunks[i].chunkZ = cz;
            
            for (int x = 0; x < CHUNK_SIZE; x++) {
                for (int z = 0; z < CHUNK_SIZE; z++) {
                    int gx = cx * CHUNK_SIZE + x;
                    int gz = cz * CHUNK_SIZE + z;
                    int surface = SurfaceHeight(gx, gz);
                    int dirt = DirtDepth(gx, gz);

                    for (int y = WORLD_HEIGHT_BASE; y <= surface; y++) {
                        if (IsCave(gx, y, gz)) continue;

                        BlockId id;
                        if (y == surface) id = BLOCK_GRASS;
                        else if (y > surface - dirt) id = BLOCK_DIRT;
                        else id = BLOCK_STONE;

                        world->chunks[i].blocks[x][y - WORLD_HEIGHT_BASE][z] = id;
                    }
                }
            }
        }
    }

    for (int cx = 0; cx < side; cx++) {
        for (int cz = 0; cz < side; cz++) {
            int i = cx + cz * side;
            Chunk_GenerateMesh(world, &world->chunks[i]);
        }
    }
}

void World_Update(World *world, Vector3 playerPos) {
}

void World_Draw(World *world, Camera3D camera) {
    Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
    Vector3 up = Vector3CrossProduct(right, forward);

    float aspect = (float)GetScreenWidth() / (float)GetScreenHeight();
    float tanV = tanf(DEG2RAD * camera.fovy * 0.5f);
    float tanH = tanV * aspect;

    Vector3 planes[5];
    planes[0] = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(forward, Vector3Scale(right, tanH)), up));
    planes[1] = Vector3Normalize(Vector3CrossProduct(up, Vector3Add(forward, Vector3Scale(right, tanH))));
    planes[2] = Vector3Normalize(Vector3CrossProduct(Vector3Add(forward, Vector3Scale(up, tanV)), right));
    planes[3] = Vector3Normalize(Vector3CrossProduct(right, Vector3Subtract(forward, Vector3Scale(up, tanV))));
    planes[4] = forward;

    float radius = sqrtf(
        CHUNK_SIZE * CHUNK_SIZE * 2 +
        WORLD_HEIGHT * WORLD_HEIGHT
    ) * 0.5f;

    for (int i = 0; i < world->count; i++) {
        Chunk *chunk = &world->chunks[i];
        Vector3 center = {
            chunk->chunkX * CHUNK_SIZE + CHUNK_SIZE * 0.5f,
            (float)(WORLD_HEIGHT_BASE + WORLD_HEIGHT / 2),
            chunk->chunkZ * CHUNK_SIZE + CHUNK_SIZE * 0.5f
        };

        bool visible = true;
        for (int p = 0; p < 5; p++) {
            if (Vector3DotProduct(planes[p], Vector3Subtract(center, camera.position)) < -radius) {
                visible = false;
                break;
            }
        }

        if (visible) {
            DrawModel(chunk->model, (Vector3){0, 0, 0}, 1.0f, WHITE);
        }
    }
}

int World_Raycast(World *world, Vector3 origin, Vector3 dir, Vector3 *outBlock, Vector3 *outNormal) {
    int x = (int)floorf(origin.x);
    int y = (int)floorf(origin.y);
    int z = (int)floorf(origin.z);
    int px = x, py = y, pz = z;

    float stepX = (dir.x > 0) ? 1 : -1;
    float stepY = (dir.y > 0) ? 1 : -1;
    float stepZ = (dir.z > 0) ? 1 : -1;

    float tDeltaX = (dir.x == 0) ? INFINITY : fabsf(1.0f / dir.x);
    float tDeltaY = (dir.y == 0) ? INFINITY : fabsf(1.0f / dir.y);
    float tDeltaZ = (dir.z == 0) ? INFINITY : fabsf(1.0f / dir.z);

    float tMaxX = (dir.x > 0) ? ((x + 1.0f - origin.x) * tDeltaX) : ((origin.x - x) * tDeltaX);
    float tMaxY = (dir.y > 0) ? ((y + 1.0f - origin.y) * tDeltaY) : ((origin.y - y) * tDeltaY);
    float tMaxZ = (dir.z > 0) ? ((z + 1.0f - origin.z) * tDeltaZ) : ((origin.z - z) * tDeltaZ);

    for (int i = 0; i < 30; i++) {
        if (World_GetBlock(world, x, y, z) != 0) {
            *outBlock = (Vector3){(float)x, (float)y, (float)z};
            *outNormal = (Vector3){(float)(px - x), (float)(py - y), (float)(pz - z)};
            return 1;
        }

        px = x;
        py = y;
        pz = z;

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
    Block_UnloadRegistry();
    free(world->chunks);
}
