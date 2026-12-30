#include "deps/raylib.h"
#include "game.h"
#include "atlas_bake.h"
#include "item_chain.h"
#include "block.h"
#include "machines.h"
#include "multiblock.h"
#include "recipes.h"
#include "quests.h"
#include "registry_cook.h"
#include "platform.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int RunCheck(void) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Data Check");
  Game_InitData();
  int errors = Game_CheckData(stdout);
  bool loose = Game_CheckIsLoose();
  CloseWindow();
  if (loose)
    return 0;
  return errors > 0 || Recipes_DefErrorCount() > 0 ? 1 : 0;
}

static int RunDumpMultiblock(const char *name) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Multiblock Dump");
  Game_InitData();
  const MachineDef *def = Machine_Find(name);
  if (def == NULL) {
    BlockId id = Block_FromName(name);
    def = Block_GetMachineDef(id);
  }
  int rc = 0;
  if (def == NULL || def->multiblock == NULL) {
    fprintf(stderr, "no multiblock machine '%s'\n", name);
    rc = 1;
  } else {
    Multiblock_DumpSet(def->multiblock, def->name, stdout);
  }
  CloseWindow();
  return rc;
}

static int RunQuery(const char *kind, const char *name) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "Providence Query");
  Game_InitData();
  int rc = strcmp(kind, "quest") == 0 ? Quest_QueryPrint(name)
                                      : Registry_QueryPrint(kind, name);
  CloseWindow();
  return rc;
}

static int RunFind(const char *name, bool uses) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "Providence Recipe Find");
  Game_InitData();
  int matches = Recipes_PrintMatches(name, uses);
  CloseWindow();
  return matches > 0 ? 0 : 1;
}

static int RunCheckChain(const char *tierName, char **targets,
                         int targetCount) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Chain Check");
  Game_InitData();
  const VoltageTierDef *def = VoltageTier_Find(tierName);
  if (def == NULL) {
    fprintf(stderr, "unknown tier '%s'\n", tierName);
    CloseWindow();
    return 1;
  }
  int failures =
      Game_CheckChainTier(stdout, (int)def->tier, targets, targetCount);
  CloseWindow();
  return failures > 0 ? 1 : 0;
}


static int RunCheckRecipes(void) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Recipe Check");
  Game_InitData();
  int errors = Recipes_DefErrorCount();
  CloseWindow();
  return errors > 0 ? 1 : 0;
}

static int RunDump(const char *path) {
  GameDumpOptions opts = {0};
  opts.path = path;
  opts.mode = "full";
  opts.kind = "both";
  opts.format = "json";
  opts.sort = "name";
  opts.usesRecipes = -1;
  opts.producerRecipes = -1;
  opts.consumerRecipes = -1;
  opts.minUses = -1;
  opts.maxUses = -1;
  opts.limit = -1;
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Data Dump");
  Game_InitData();
  bool ok = Game_DumpDataFiltered(&opts);
  CloseWindow();
  if (!ok) {
    fprintf(stderr, "failed to write dump: %s\n", path);
    return 1;
  }
  printf("%s\n", path);
  return 0;
}

static int RunDumpFiltered(const GameDumpOptions *opts) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Data Dump");
  Game_InitData();
  bool ok = Game_DumpDataFiltered(opts);
  CloseWindow();
  if (!ok) {
    fprintf(stderr, "failed to write dump: %s\n",
            opts && opts->path ? opts->path : "build/game_dump.json");
    return 1;
  }
  if (opts && opts->path)
    printf("%s\n", opts->path);
  return 0;
}

static int RunItemChain(const char *name, int direction, int maxDepth,
                        const char *outPath) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Item Chain");
  Game_InitData();
  uint8_t kind = CHAIN_KIND_ITEM;
  ItemId item = ITEM_NONE;
  FluidId fluid = FLUID_NONE;
  int matches = ItemChain_Resolve(name, &kind, &item, &fluid);
  if (matches == 0) {
    fprintf(stderr, "item-chain: no item or fluid named '%s'\n", name);
    CloseWindow();
    return 1;
  }
  if (matches > 1) {
    fprintf(stderr, "item-chain: '%s' is ambiguous (%d matches)\n", name,
            matches);
    CloseWindow();
    return 1;
  }
  ChainGraph graph;
  if (!ItemChain_Build(kind, item, fluid, direction, maxDepth, &graph)) {
    fprintf(stderr, "item-chain: failed to build chain for '%s'\n", name);
    CloseWindow();
    return 1;
  }
  char slug[160];
  char defaultOut[256];
  const char *useOut = outPath;
  if (useOut == NULL) {
    ItemChain_SlugName(name, slug, sizeof(slug));
    snprintf(defaultOut, sizeof(defaultOut), "build/%s.json", slug);
    useOut = defaultOut;
  }
  FILE *out = fopen(useOut, "w");
  if (out == NULL) {
    fprintf(stderr, "item-chain: cannot open '%s' for writing\n", useOut);
    ItemChain_Free(&graph);
    CloseWindow();
    return 1;
  }
  bool closeOut = true;
  ItemChain_WriteJson(out, &graph);
  if (closeOut)
    fclose(out);
  ItemChain_Free(&graph);
  CloseWindow();
  return 0;
}

typedef struct {
  const char *dir;
  int depth;
  int written;
  int failed;
} ChainScanCtx;

static bool ChainScanWrite(int recipeIndex, const ChainGraph *graph,
                           void *user) {
  ChainScanCtx *ctx = user;
  const Recipe *r = Recipes_Get(recipeIndex);
  if (r == NULL || graph == NULL)
    return true;
  const char *name = NULL;
  if (graph->targetKind == CHAIN_KIND_ITEM) {
    const Item *it = Item_Get(graph->targetItem);
    name = it != NULL ? it->name : NULL;
  } else {
    const Fluid *fl = Fluid_Get(graph->targetFluid);
    name = fl != NULL ? fl->name : NULL;
  }
  if (name == NULL)
    return true;
  char machineSlug[160];
  char nameSlug[160];
  ItemChain_SlugName(r->machine, machineSlug, sizeof(machineSlug));
  ItemChain_SlugName(name, nameSlug, sizeof(nameSlug));
  if (machineSlug[0] == '\0')
    snprintf(machineSlug, sizeof(machineSlug), "machine");
  if (nameSlug[0] == '\0')
    snprintf(nameSlug, sizeof(nameSlug), "output");
  char path[512];
  snprintf(path, sizeof(path), "%s/r%06d_%s_%s.json", ctx->dir, recipeIndex,
           machineSlug, nameSlug);
  FILE *out = fopen(path, "w");
  if (out == NULL) {
    ctx->failed++;
  } else {
    ItemChain_WriteJson(out, graph);
    fclose(out);
    ctx->written++;
    if (ctx->written % 500 == 0)
      fprintf(stderr, "chain-scan: %d files...\n", ctx->written);
  }
  return true;
}

static int RunChainScan(int depth, const char *outDir) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Chain Scan");
  Game_InitData();
  if (depth <= 0) {
    fprintf(stderr, "chain-scan: depth must be positive\n");
    CloseWindow();
    return 1;
  }
  char defaultDir[128];
  if (outDir == NULL) {
    snprintf(defaultDir, sizeof(defaultDir), "build/chain_%d", depth);
    outDir = defaultDir;
  }
  if (!Platform_MakeDirectory(outDir)) {
    fprintf(stderr, "chain-scan: cannot create '%s'\n", outDir);
    CloseWindow();
    return 1;
  }
  ChainScanCtx ctx = {.dir = outDir, .depth = depth};
  int found = ItemChain_ScanDepth(depth, ChainScanWrite, &ctx);
  CloseWindow();
  if (found < 0) {
    fprintf(stderr, "chain-scan: failed\n");
    return 1;
  }
  printf("chain-scan: %d recipes at depth %d -> %s (%d files", found, depth,
         outDir, ctx.written);
  if (ctx.failed > 0)
    printf(", %d failed", ctx.failed);
  printf(")\n");
  return ctx.failed > 0 ? 1 : 0;
}

static int RunBakeAtlas(void) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Atlas Bake");
  g_bakeAtlasMode = true;
  Game_InitData();
  CloseWindow();
  return 0;
}

static int RunCookRegistries(const char *outPath, const char *hashPath,
                             uint64_t dataHash) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Cook Registries");
  RegistryCook_Disable();
  Game_InitData();
  bool ok = RegistryCook_Write(outPath, dataHash);
  if (ok && hashPath != NULL) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%llx\n", (unsigned long long)dataHash);
    FILE *f = fopen(hashPath, "wb");
    if (f != NULL) {
      fputs(buf, f);
      fclose(f);
    } else {
      ok = false;
    }
  }
  CloseWindow();
  if (!ok) {
    fprintf(stderr, "failed to cook registries: %s\n", outPath);
    return 1;
  }
  return 0;
}

int main(int argc, char **argv) {
  Platform_ResolveWorkingDir("core/blocks_data.json");
  SetTraceLogLevel(LOG_WARNING);
  const char *dumpPath = NULL;
  GameDumpOptions dumpOpts = {0};
  bool dumpOptsUsed = false;
  dumpOpts.mode = "full";
  dumpOpts.kind = "both";
  dumpOpts.format = "json";
  dumpOpts.sort = "name";
  dumpOpts.usesRecipes = -1;
  dumpOpts.producerRecipes = -1;
  dumpOpts.consumerRecipes = -1;
  dumpOpts.minUses = -1;
  dumpOpts.maxUses = -1;
  dumpOpts.limit = -1;
  const char *multiblockDumpName = NULL;
  const char *chainName = NULL;
  const char *chainOut = NULL;
  const char *findName = NULL;
  const char *queryKind = NULL;
  const char *queryName = NULL;
  bool findUses = false;
  int chainDir = CHAIN_UPSTREAM;
  int chainDepth = CHAIN_DEFAULT_DEPTH;
  bool chainScan = false;
  int chainScanDepth = 0;
  bool doCheck = false;
  bool doCheckRecipes = false;
  const char *checkChainTier = NULL;
  char *checkChainTargets[512];
  int checkChainTargetCount = 0;
  bool doBakeAtlas = false;
  bool doCookRegistries = false;
  bool noCook = false;
  const char *cookOut = NULL;
  const char *cookHashOut = NULL;
  uint64_t cookHash = 0;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--check") == 0) {
      doCheck = true;
    } else if (strcmp(argv[i], "--check-recipes") == 0) {
      doCheckRecipes = true;
    } else if (strcmp(argv[i], "--check-chain") == 0) {
      if (i + 1 >= argc) {
        fprintf(stderr,
                "--check-chain requires a tier and at least one target\n");
        return 1;
      }
      checkChainTier = argv[++i];
      while (i + 1 < argc) {
        if (checkChainTargetCount >= 512) {
          fprintf(stderr, "too many --check-chain targets\n");
          return 1;
        }
        checkChainTargets[checkChainTargetCount++] = argv[++i];
      }
      if (checkChainTargetCount == 0) {
        fprintf(stderr, "--check-chain requires at least one target\n");
        return 1;
      }
    } else if (strcmp(argv[i], "--no-cook") == 0) {
      noCook = true;
    } else if (strcmp(argv[i], "--bake-atlas") == 0) {
      doBakeAtlas = true;
    } else if (strcmp(argv[i], "--cook-registries") == 0) {
      doCookRegistries = true;
      if (i + 1 < argc)
        cookOut = argv[++i];
      if (i + 1 < argc)
        cookHashOut = argv[++i];
      if (i + 1 < argc)
        cookHash = strtoull(argv[++i], NULL, 16);
    } else if (strcmp(argv[i], "--dump") == 0) {
      dumpPath = "build/game_dump.json";
      dumpOpts.path = dumpPath;
      if (i + 1 < argc && argv[i + 1][0] != '-') {
        dumpPath = argv[++i];
        dumpOpts.path = dumpPath;
      }
    } else if (strcmp(argv[i], "--dump-mode") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.mode = argv[++i];
    } else if (strcmp(argv[i], "--kind") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.kind = argv[++i];
    } else if (strcmp(argv[i], "--tier") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.tier = argv[++i];
    } else if (strcmp(argv[i], "--only") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.only = argv[++i];
    } else if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.name = argv[++i];
    } else if (strcmp(argv[i], "--tag") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.tag = argv[++i];
    } else if (strcmp(argv[i], "--machine") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.machine = argv[++i];
    } else if (strcmp(argv[i], "--produced-by") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.producedBy = argv[++i];
    } else if (strcmp(argv[i], "--consumed-by") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.consumedBy = argv[++i];
    } else if (strcmp(argv[i], "--format") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.format = argv[++i];
    } else if (strcmp(argv[i], "--sort") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.sort = argv[++i];
    } else if (strcmp(argv[i], "--desc") == 0) {
      dumpOptsUsed = true;
      dumpOpts.desc = true;
    } else if (strcmp(argv[i], "--summary") == 0) {
      dumpOptsUsed = true;
      dumpOpts.summary = true;
    } else if (strcmp(argv[i], "--include-exempt") == 0) {
      dumpOptsUsed = true;
      dumpOpts.includeExempt = true;
    } else if (strcmp(argv[i], "--recipe-ids") == 0) {
      dumpOptsUsed = true;
      dumpOpts.recipeIds = true;
    } else if (strcmp(argv[i], "--uses-recipes") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.usesRecipes = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--producer-recipes") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.producerRecipes = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--consumer-recipes") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.consumerRecipes = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--min-uses") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.minUses = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--max-uses") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.maxUses = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--limit") == 0 && i + 1 < argc) {
      dumpOptsUsed = true;
      dumpOpts.limit = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--dump-multiblock") == 0) {
      if (i + 1 >= argc) {
        fprintf(stderr, "--dump-multiblock requires a machine or block name\n");
        return 1;
      }
      multiblockDumpName = argv[++i];
    } else if (strcmp(argv[i], "--find") == 0 ||
               strcmp(argv[i], "--find-recipe") == 0 ||
               strcmp(argv[i], "--find-use") == 0) {
      if (i + 1 >= argc) {
        fprintf(stderr, "%s requires an item or fluid name\n", argv[i]);
        return 1;
      }
      findUses = strcmp(argv[i], "--find-use") == 0;
      findName = argv[++i];
    } else if (strcmp(argv[i], "--query") == 0) {
      if (i + 2 >= argc) {
        fprintf(stderr, "--query requires a kind and a name\n");
        return 1;
      }
      queryKind = argv[++i];
      queryName = argv[++i];
    } else if (strcmp(argv[i], "--item-chain") == 0) {
      if (i + 1 >= argc) {
        fprintf(stderr, "--item-chain requires an item or fluid name\n");
        return 1;
      }
      chainName = argv[++i];
    } else if (strcmp(argv[i], "--chain-scan") == 0) {
      if (i + 1 >= argc) {
        fprintf(stderr, "--chain-scan requires a depth\n");
        return 1;
      }
      chainScan = true;
      chainScanDepth = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--chain-direction") == 0) {
      if (i + 1 >= argc) {
        fprintf(stderr, "--chain-direction requires a value\n");
        return 1;
      }
      const char *d = argv[++i];
      if (strcmp(d, "upstream") == 0)
        chainDir = CHAIN_UPSTREAM;
      else if (strcmp(d, "downstream") == 0)
        chainDir = CHAIN_DOWNSTREAM;
      else if (strcmp(d, "both") == 0)
        chainDir = CHAIN_UPSTREAM | CHAIN_DOWNSTREAM;
      else {
        fprintf(stderr, "unknown --chain-direction '%s'\n", d);
        return 1;
      }
    } else if (strcmp(argv[i], "--chain-depth") == 0) {
      if (i + 1 >= argc) {
        fprintf(stderr, "--chain-depth requires a value\n");
        return 1;
      }
      chainDepth = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--chain-out") == 0) {
      if (i + 1 >= argc) {
        fprintf(stderr, "--chain-out requires a path\n");
        return 1;
      }
      chainOut = argv[++i];
    } else if (strncmp(argv[i], "-W", 2) == 0 ||
               strncmp(argv[i], "-w", 2) == 0 ||
               (argv[i][0] == '-' && argv[i][1] != '-' &&
                strchr(argv[i] + 1, '-') != NULL) ||
               strcmp(argv[i], "-error") == 0 ||
               strcmp(argv[i], "-errors") == 0 ||
               strcmp(argv[i], "-warning") == 0 ||
               strcmp(argv[i], "-warnings") == 0 ||
               strcmp(argv[i], "--errors-only") == 0 ||
               strcmp(argv[i], "--warnings-only") == 0 ||
               strcmp(argv[i], "--machines") == 0 ||
               strcmp(argv[i], "-machines") == 0 ||
               strcmp(argv[i], "--items") == 0 ||
               strcmp(argv[i], "-items") == 0 ||
               strcmp(argv[i], "--no-machines") == 0 ||
               strcmp(argv[i], "-no-machines") == 0 ||
               strcmp(argv[i], "--no-items") == 0 ||
               strcmp(argv[i], "-no-items") == 0 ||
               strcmp(argv[i], "--loose") == 0 ||
               strcmp(argv[i], "-loose") == 0) {
      Game_CheckFilterArg(argv[i]);
    }
  }
  if (checkChainTier != NULL)
    return RunCheckChain(checkChainTier, checkChainTargets,
                         checkChainTargetCount);
  if (doCheck)
    return RunCheck();
  if (doCheckRecipes)
    return RunCheckRecipes();
  if (noCook)
    RegistryCook_Disable();
  if (doBakeAtlas)
    return RunBakeAtlas();
  if (doCookRegistries)
    return RunCookRegistries(cookOut ? cookOut : "build/registry_cook.bin",
                             cookHashOut, cookHash);
  if (dumpPath != NULL || dumpOptsUsed) {
    if (dumpOpts.path == NULL)
      dumpOpts.path = dumpPath != NULL ? dumpPath : "build/game_dump.json";
    return RunDumpFiltered(&dumpOpts);
  }
  if (multiblockDumpName != NULL)
    return RunDumpMultiblock(multiblockDumpName);
  if (chainScan)
    return RunChainScan(chainScanDepth, chainOut);
  if (chainName != NULL)
    return RunItemChain(chainName, chainDir, chainDepth, chainOut);
  if (findName != NULL)
    return RunFind(findName, findUses);
  if (queryKind != NULL && queryName != NULL)
    return RunQuery(queryKind, queryName);

  GameState game = {0};
  Game_Init(&game);
  DisableCursor();
  while (!WindowShouldClose() && !game.quit) {
    Game_Update(&game);
    if (WindowShouldClose() || game.quit)
      break;
    BeginDrawing();
    BeginMode3D(game.player.camera);
    Game_Draw3D(&game);
    EndMode3D();
    Game_Draw2D(&game);
    EndDrawing();
  }
  EnableCursor();
  Game_Shutdown(&game);
  return 0;
}
