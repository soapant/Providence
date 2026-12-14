#include "deps/raylib.h"
#include "game.h"
#include "atlas_bake.h"
#include "recipes.h"
#include <stdio.h>
#include <string.h>

static int RunCheck(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Data Check");
  Game_InitData();
  int errors = Game_CheckData(stdout);
  CloseWindow();
  return errors > 0 || Recipes_DefErrorCount() > 0 ? 1 : 0;
}

static int RunCheckRecipes(void) {
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Recipe Check");
  Game_InitData();
  int errors = Recipes_DefErrorCount();
  CloseWindow();
  return errors > 0 ? 1 : 0;
}

static int RunDump(const char *path) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Data Dump");
  Game_InitData();
  bool ok = Game_DumpData(path);
  CloseWindow();
  if (!ok) {
    fprintf(stderr, "failed to write dump: %s\n", path);
    return 1;
  }
  printf("%s\n", path);
  return 0;
}

static int RunBakeAtlas(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "VoxelGame Atlas Bake");
  g_bakeAtlasMode = true;
  Game_InitData();
  CloseWindow();
  return 0;
}

int main(int argc, char **argv) {
  const char *dumpPath = NULL;
  bool doCheck = false;
  bool doCheckRecipes = false;
  bool doBakeAtlas = false;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--check") == 0) {
      doCheck = true;
    } else if (strcmp(argv[i], "--check-recipes") == 0) {
      doCheckRecipes = true;
    } else if (strcmp(argv[i], "--bake-atlas") == 0) {
      doBakeAtlas = true;
    } else if (strcmp(argv[i], "--dump") == 0) {
      dumpPath = "build/game_dump.json";
      if (i + 1 < argc && argv[i + 1][0] != '-')
        dumpPath = argv[++i];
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
               strcmp(argv[i], "-no-items") == 0) {
      Game_CheckFilterArg(argv[i]);
    }
  }
  if (doCheck)
    return RunCheck();
  if (doCheckRecipes)
    return RunCheckRecipes();
  if (doBakeAtlas)
    return RunBakeAtlas();
  if (dumpPath != NULL)
    return RunDump(dumpPath);

  SetTraceLogLevel(LOG_WARNING);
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
