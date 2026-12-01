#define NOB_IMPLEMENTATION
#define NOB_EXPERIMENTAL_DELETE_OLD
#include "nob.h"

#define SRC_FOLDER "src"
#define BUILD_FOLDER "build"
#define OBJ_FOLDER BUILD_FOLDER "/obj"
#ifdef _WIN32
#define BIN_OUTPUT BUILD_FOLDER "/randomvoxelgame.exe"
#else
#define BIN_OUTPUT BUILD_FOLDER "/randomvoxelgame"
#endif

static Nob_File_Paths sources = {0};
static Nob_File_Paths headers = {0};

static bool collect_source(Nob_Walk_Entry entry) {
    if (entry.type == NOB_FILE_REGULAR) {
        Nob_String_View path = nob_sv_from_cstr(entry.path);
        if (nob_sv_ends_with_cstr(path, ".c")) {
            nob_da_append(&sources, strdup(entry.path));
        }
    }
    return true;
}

static bool collect_header(Nob_Walk_Entry entry) {
    if (entry.type == NOB_FILE_REGULAR) {
        Nob_String_View path = nob_sv_from_cstr(entry.path);
        if (nob_sv_ends_with_cstr(path, ".h")) {
            nob_da_append(&headers, strdup(entry.path));
        }
    }
    return true;
}

static const char *get_obj_path(const char *src) {
    return nob_temp_sprintf(OBJ_FOLDER "/%s.o", nob_path_name(src));
}

int main(int argc, char **argv) {
    NOB_GO_REBUILD_URSELF(argc, argv);
    bool do_run = false;
    if (argc == 2) {
        if (strcmp("-run", argv[1]) == 0) {
            do_run = true;
        }
    }

    if (!nob_mkdir_if_not_exists(BUILD_FOLDER)) return 1;
    if (!nob_mkdir_if_not_exists(OBJ_FOLDER)) return 1;

    sources.count = 0;
    if (!nob_walk_dir(SRC_FOLDER, collect_source)) {
        nob_log(NOB_ERROR, "Failed to walk source directory: %s", SRC_FOLDER);
        return 1;
    }

    headers.count = 0;
    if (!nob_walk_dir("include", collect_header)) {
        nob_log(NOB_ERROR, "Failed to walk include directory");
        return 1;
    }

    if (sources.count == 0) {
        nob_log(NOB_ERROR, "No .c files found in %s/", SRC_FOLDER);
        return 1;
    }

    bool any_compiled = false;
    Nob_Procs procs = {0};
    size_t max_procs = nob_nprocs() ? nob_nprocs() : 4;

    for (size_t i = 0; i < sources.count; ++i) {
        const char *src = sources.items[i];
        const char *obj = get_obj_path(src);

        Nob_File_Paths inputs = {0};
        nob_da_append(&inputs, src);
        for (size_t h = 0; h < headers.count; h++) {
            nob_da_append(&inputs, headers.items[h]);
        }

        if (nob_needs_rebuild(obj, inputs.items, inputs.count)) {
            Nob_Cmd cmd = {0};
            nob_cc(&cmd);
            nob_cmd_append(&cmd, "-Wall", "-Wextra", "-ggdb", "-O3");
            nob_cmd_append(&cmd, "-Iinclude");
#ifndef _WIN32
            nob_cmd_append(&cmd, "-pthread");
#endif
            nob_cmd_append(&cmd, "-c", src);
            nob_cmd_append(&cmd, "-o", obj);

            if (!nob_cmd_run(&cmd, .async = &procs, .max_procs = max_procs)) {
                return 1;
            }
            any_compiled = true;
        }
    }

    if (!nob_procs_wait_and_reset(&procs)) {
        return 1;
    }

    Nob_File_Paths objs = {0};
    for (size_t i = 0; i < sources.count; ++i) {
        nob_da_append(&objs, strdup(get_obj_path(sources.items[i])));
    }

    bool needs_link = any_compiled || !nob_file_exists(BIN_OUTPUT) ||
                      nob_needs_rebuild(BIN_OUTPUT, (const char **)objs.items, objs.count) != 0;

    if (needs_link) {
        nob_log(NOB_INFO, "Linking %s...", BIN_OUTPUT);
        Nob_Cmd cmd = {0};
        nob_cc(&cmd);
        nob_cmd_append(&cmd, "-o", BIN_OUTPUT);
        for (size_t i = 0; i < objs.count; ++i) {
            nob_cmd_append(&cmd, objs.items[i]);
        }
        nob_cmd_append(&cmd, "-Lexternal", "-lraylib");
#ifndef _WIN32
        nob_cmd_append(&cmd, "-Wl,-rpath,$ORIGIN/../external");
        nob_cmd_append(&cmd, "-pthread");
#endif
#ifdef _WIN32
        nob_cmd_append(&cmd, "-lopengl32", "-lgdi32", "-lwinmm");
#endif
        nob_cmd_append(&cmd, "-lm");
        nob_cmd_append(&cmd, "-O3");

        if (!nob_cmd_run(&cmd)) {
            return 1;
        }
        nob_log(NOB_INFO, "Build successful!");
    } else {
        nob_log(NOB_INFO, "Binaries are up to date.");
    }

#ifdef _WIN32
    if (!nob_copy_file("external/raylib.dll", BUILD_FOLDER "/raylib.dll")) return 1;
#endif

    if (do_run) {
        Nob_Cmd run_cmd = {0};
        nob_cmd_append(&run_cmd, BIN_OUTPUT);
        if (!nob_cmd_run(&run_cmd)) {
            return 1;
        }
    }

    return 0;
}
