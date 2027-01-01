#define NOB_IMPLEMENTATION
#define NOB_EXPERIMENTAL_DELETE_OLD
#define NOB_NO_ECHO
#include "nob.h"
#include <dirent.h>
#include <sys/stat.h>
#include <ctype.h>

#define SRC_FOLDER "src"
#define BUILD_FOLDER "build"
#define OBJ_FOLDER BUILD_FOLDER "/obj"
#define OBJ_FOLDER_WIN BUILD_FOLDER "/obj-win"
#ifdef _WIN32
#define HOST_WINDOWS 1
#else
#define HOST_WINDOWS 0
#endif

static const char *BinPath(bool windows) {
  return windows ? BUILD_FOLDER "/providence.exe" : BUILD_FOLDER "/providence";
}

#define CC_COMMON_FLAGS                                                        \
  "-Wall", "-Wextra", "-Wno-missing-field-initializers", "-g", "-Iinclude",    \
      "-Wno-format-truncation"

static const char *embedded_stub_c =
    "const unsigned char *providence_items_atlas_png = 0;\n"
    "const unsigned int providence_items_atlas_png_len = 0;\n"
    "const unsigned char *providence_items_atlas_raw = 0;\n"
    "const unsigned int providence_items_atlas_raw_len = 0;\n"
    "const unsigned long long providence_items_atlas_sig = 0;\n"
    "const int providence_items_atlas_npaths = 0;\n"
    "const int providence_items_atlas_tilesPerRow = 0;\n"
    "const int providence_items_atlas_pixelSize = 0;\n"
    "const unsigned char *providence_blocks_atlas_png = 0;\n"
    "const unsigned int providence_blocks_atlas_png_len = 0;\n"
    "const unsigned char *providence_blocks_atlas_raw = 0;\n"
    "const unsigned int providence_blocks_atlas_raw_len = 0;\n"
    "const unsigned long long providence_blocks_atlas_sig = 0;\n"
    "const int providence_blocks_atlas_npaths = 0;\n"
    "const int providence_blocks_atlas_tilesPerRow = 0;\n"
    "const int providence_blocks_atlas_pixelSize = 0;\n"
    "const unsigned char *providence_assets_pack = 0;\n"
    "const unsigned int providence_assets_pack_len = 0;\n"
    "const unsigned long long providence_assets_pack_hash = 0ULL;\n"
    "const unsigned char *providence_registry_cook_blob = 0;\n"
    "const unsigned int providence_registry_cook_blob_len = 0;\n"
    "const unsigned long long providence_registry_cook_hash = 0ULL;\n";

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

static const char *get_obj_path_for(const char *src, bool target_windows) {
  if (target_windows)
    return nob_temp_sprintf(OBJ_FOLDER_WIN "/%s.o", nob_path_name(src));
  return nob_temp_sprintf(OBJ_FOLDER "/%s.o", nob_path_name(src));
}

typedef struct {
  const char *dir;
  const char *suffix;
  const char *name;
  const char *data;
  bool override;
  bool variant_group;
  const char *exclude_forms_no_ore;
  const char *exclude_name;
  const char *name_template;
  bool require_flag;
  const char *flag_column;
  const char *part_materials;
  bool keep_gray;
  const char *strip_prefix;
  bool lower_names;
  const char *composite_under;
  bool voltage_materials_only;
} GenTextureStep;

static uint64_t gen_fnv64(const char *s) {
  uint64_t h = 1469598103934665603ull;
  while (*s) {
    h ^= (uint64_t)(unsigned char)*s++;
    h *= 1099511628211ull;
  }
  return h;
}

static uint64_t gen_hash_mix(uint64_t h, const void *data, size_t len) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < len; i++) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ull;
  }
  return h;
}

static void gen_step_key(const GenTextureStep *step, char *out, size_t cap) {
  snprintf(out, cap, "%s|%s|%s|%s|%d|%d|%s|%s|%d|%d|%s|%s|%s|%s", step->dir,
           step->suffix ? step->suffix : "", step->name ? step->name : "",
           step->data ? step->data : "", step->override, step->variant_group,
           step->name_template ? step->name_template : "",
           step->strip_prefix ? step->strip_prefix : "", step->lower_names,
           step->keep_gray, step->composite_under ? step->composite_under : "",
           step->exclude_name ? step->exclude_name : "",
           step->flag_column ? step->flag_column : "",
           step->part_materials ? step->part_materials : "");
}

static bool gen_stamp_hash(const GenTextureStep *step, Nob_File_Paths *inputs,
                           char *out, size_t cap) {
  char key[512];
  gen_step_key(step, key, sizeof(key));
  uint64_t h = gen_hash_mix(1469598103934665603ull, key, strlen(key));
  for (size_t i = 0; i < inputs->count; i++) {
    const char *path = inputs->items[i];
    h = gen_hash_mix(h, path, strlen(path));
    Nob_String_Builder sb = {0};
    if (!nob_read_entire_file(path, &sb)) {
      nob_sb_free(sb);
      return false;
    }
    if (sb.count > 0)
      h = gen_hash_mix(h, sb.items, sb.count);
    nob_sb_free(sb);
  }
  snprintf(out, cap, "%016llx", (unsigned long long)h);
  return true;
}

static void gen_stamp_path(const GenTextureStep *step, char *out, size_t cap) {
  char key[512];
  gen_step_key(step, key, sizeof(key));
  snprintf(out, cap, "build/gen_stamps/%016llx.stamp",
           (unsigned long long)gen_fnv64(key));
}

static bool gen_name_excluded(const char *name, const char *csv) {
  if (csv == NULL || csv[0] == '\0')
    return false;
  const char *p = csv;
  while (*p != '\0') {
    while (*p == ' ' || *p == ',')
      p++;
    if (*p == '\0')
      break;
    const char *e = p;
    while (*e != '\0' && *e != ',')
      e++;
    size_t n = (size_t)(e - p);
    while (n > 0 && p[n - 1] == ' ')
      n--;
    if (strlen(name) == n && memcmp(name, p, n) == 0)
      return true;
    p = e;
  }
  return false;
}

static int gen_count_outputs(const GenTextureStep *step) {
  Nob_File_Paths children = {0};
  int n = 0;
  if (!nob_read_entire_dir(step->dir, &children))
    return -1;
  for (size_t i = 0; i < children.count; i++) {
    const char *child = children.items[i];
    if (strcmp(child, ".") == 0 || strcmp(child, "..") == 0)
      continue;
    if (!nob_sv_ends_with_cstr(nob_sv_from_cstr(child), ".png"))
      continue;
    if (step->suffix &&
        nob_sv_ends_with_cstr(nob_sv_from_cstr(child), step->suffix))
      continue;
    if (step->name && strcmp(child, step->name) == 0)
      continue;
    n++;
  }
  nob_da_free(children);
  return n;
}

static bool gen_force_clean_dir(const char *dir) {
  Nob_File_Paths children = {0};
  if (!nob_read_entire_dir(dir, &children))
    return false;
  for (size_t i = 0; i < children.count; i++) {
    const char *child = children.items[i];
    if (strcmp(child, ".") == 0 || strcmp(child, "..") == 0)
      continue;
    const char *path = nob_temp_sprintf("%s/%s", dir, child);
    if (!nob_sv_ends_with_cstr(nob_sv_from_cstr(child), ".png"))
      continue;
    if (nob_sv_ends_with_cstr(nob_sv_from_cstr(child), "_base.png"))
      continue;
    if (strcmp(dir, "assets/block/ores") == 0 &&
        nob_sv_ends_with_cstr(nob_sv_from_cstr(child), "_ore.png"))
      continue;
    if (!nob_delete_file(path))
      return false;
  }
  return true;
}

static bool gen_textures_run_step(const GenTextureStep *step, bool force) {
  Nob_File_Paths files = {0};
  Nob_File_Paths children = {0};
  if (!nob_read_entire_dir(step->dir, &children)) {
    nob_log(NOB_ERROR, "Failed to read dir: %s", step->dir);
    return false;
  }
  for (size_t i = 0; i < children.count; i++) {
    const char *child = children.items[i];
    if (strcmp(child, ".") == 0 || strcmp(child, "..") == 0)
      continue;
    bool match = false;
    if (step->suffix) {
      match = nob_sv_ends_with_cstr(nob_sv_from_cstr(child), step->suffix);
    } else if (step->name) {
      match = strcmp(child, step->name) == 0;
    }
    if (step->exclude_name && gen_name_excluded(child, step->exclude_name))
      match = false;
    if (!match)
      continue;
    nob_da_append(&files, nob_temp_sprintf("%s/%s", step->dir, child));
  }
  if (files.count == 0) {
    return true;
  }
  char stampPath[160];
  gen_stamp_path(step, stampPath, sizeof(stampPath));
  char stampHash[32] = {0};
  {
    Nob_File_Paths inputs = {0};
    for (size_t i = 0; i < files.count; i++)
      nob_da_append(&inputs, files.items[i]);
    if (step->data && step->data[0])
      nob_da_append(&inputs, step->data);
    if (step->composite_under && step->composite_under[0])
      nob_da_append(&inputs, step->composite_under);
    if (step->part_materials && step->part_materials[0])
      nob_da_append(&inputs, step->part_materials);
    if (step->voltage_materials_only)
      nob_da_append(&inputs, "core/voltage_data.json");
    gen_stamp_hash(step, &inputs, stampHash, sizeof(stampHash));
    nob_da_free(inputs);
  }
  if (!force && stampHash[0] != '\0' && nob_file_exists(stampPath) &&
      gen_count_outputs(step) > 0) {
    Nob_String_Builder stamp = {0};
    bool fresh = false;
    if (nob_read_entire_file(stampPath, &stamp)) {
      while (stamp.count > 0 && stamp.items[stamp.count - 1] <= ' ')
        stamp.count--;
      fresh = stamp.count == strlen(stampHash) &&
              memcmp(stamp.items, stampHash, stamp.count) == 0;
    }
    nob_sb_free(stamp);
    if (fresh) {
      return true;
    }
  }
  Nob_Cmd cmd = {0};
  nob_cmd_append(&cmd, "python3", "tools/apply_colors.py");
  for (size_t i = 0; i < files.count; i++)
    nob_cmd_append(&cmd, files.items[i]);
  if (step->data && step->data[0])
    nob_cmd_append(&cmd, "--data", step->data);
  if (step->override)
    nob_cmd_append(&cmd, "--override");
  if (force)
    nob_cmd_append(&cmd, "--force");
  if (step->variant_group)
    nob_cmd_append(&cmd, "--variant-group");
  if (step->name_template && step->name_template[0])
    nob_cmd_append(&cmd, "--name-template", step->name_template);
  if (step->require_flag)
    nob_cmd_append(&cmd, "--require-flag",
                   step->flag_column ? step->flag_column : "hasOre");
  if (step->keep_gray)
    nob_cmd_append(&cmd, "--keep-gray");
  if (step->part_materials && step->part_materials[0])
    nob_cmd_append(&cmd, "--part-materials", step->part_materials);
  if (step->voltage_materials_only)
    nob_cmd_append(&cmd, "--only-tier-materials");
  if (step->exclude_forms_no_ore && step->exclude_forms_no_ore[0])
    nob_cmd_append(&cmd, "--exclude-forms-no-ore", step->exclude_forms_no_ore);
  if (step->strip_prefix && step->strip_prefix[0])
    nob_cmd_append(&cmd, "--strip-prefix", step->strip_prefix);
  if (step->lower_names)
    nob_cmd_append(&cmd, "--lower-names");
  if (step->composite_under && step->composite_under[0])
    nob_cmd_append(&cmd, "--composite-under", step->composite_under);
  if (!nob_cmd_run(&cmd))
    return false;
  if (stampHash[0] != '\0')
    return nob_write_entire_file(stampPath, stampHash, strlen(stampHash));
  return nob_write_entire_file(stampPath, "ok\n", 3);
}

typedef struct {
  uint32_t state[8];
  uint64_t bitlen;
  unsigned char data[64];
  uint32_t datalen;
} GenSha256;

static const uint32_t genSha256K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
    0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
    0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
    0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

#define GEN_ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void gen_sha256_transform(GenSha256 *ctx, const unsigned char data[]) {
  uint32_t m[64];
  for (int i = 0, j = 0; i < 16; ++i, j += 4)
    m[i] = ((uint32_t)data[j] << 24) | ((uint32_t)data[j + 1] << 16) |
           ((uint32_t)data[j + 2] << 8) | ((uint32_t)data[j + 3]);
  for (int i = 16; i < 64; ++i) {
    uint32_t s0 =
        GEN_ROTR(m[i - 15], 7) ^ GEN_ROTR(m[i - 15], 18) ^ (m[i - 15] >> 3);
    uint32_t s1 =
        GEN_ROTR(m[i - 2], 17) ^ GEN_ROTR(m[i - 2], 19) ^ (m[i - 2] >> 10);
    m[i] = m[i - 16] + s0 + m[i - 7] + s1;
  }
  uint32_t a = ctx->state[0], b = ctx->state[1], c = ctx->state[2],
           d = ctx->state[3], e = ctx->state[4], f = ctx->state[5],
           g = ctx->state[6], h = ctx->state[7];
  for (int i = 0; i < 64; ++i) {
    uint32_t S1 = GEN_ROTR(e, 6) ^ GEN_ROTR(e, 11) ^ GEN_ROTR(e, 25);
    uint32_t ch = (e & f) ^ (~e & g);
    uint32_t t1 = h + S1 + ch + genSha256K[i] + m[i];
    uint32_t S0 = GEN_ROTR(a, 2) ^ GEN_ROTR(a, 13) ^ GEN_ROTR(a, 22);
    uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
    uint32_t t2 = S0 + maj;
    h = g;
    g = f;
    f = e;
    e = d + t1;
    d = c;
    c = b;
    b = a;
    a = t1 + t2;
  }
  ctx->state[0] += a;
  ctx->state[1] += b;
  ctx->state[2] += c;
  ctx->state[3] += d;
  ctx->state[4] += e;
  ctx->state[5] += f;
  ctx->state[6] += g;
  ctx->state[7] += h;
}

static void gen_sha256_init(GenSha256 *ctx) {
  ctx->datalen = 0;
  ctx->bitlen = 0;
  ctx->state[0] = 0x6a09e667;
  ctx->state[1] = 0xbb67ae85;
  ctx->state[2] = 0x3c6ef372;
  ctx->state[3] = 0xa54ff53a;
  ctx->state[4] = 0x510e527f;
  ctx->state[5] = 0x9b05688c;
  ctx->state[6] = 0x1f83d9ab;
  ctx->state[7] = 0x5be0cd19;
}

static void gen_sha256_update(GenSha256 *ctx, const unsigned char data[],
                              size_t len) {
  for (size_t i = 0; i < len; ++i) {
    ctx->data[ctx->datalen] = data[i];
    ctx->datalen++;
    if (ctx->datalen == 64) {
      gen_sha256_transform(ctx, ctx->data);
      ctx->bitlen += 512;
      ctx->datalen = 0;
    }
  }
}

static void gen_sha256_final(GenSha256 *ctx, unsigned char hash[]) {
  uint32_t i = ctx->datalen;
  if (ctx->datalen < 56) {
    ctx->data[i++] = 0x80;
    while (i < 56)
      ctx->data[i++] = 0x00;
  } else {
    ctx->data[i++] = 0x80;
    while (i < 64)
      ctx->data[i++] = 0x00;
    gen_sha256_transform(ctx, ctx->data);
    memset(ctx->data, 0, 56);
  }
  ctx->bitlen += ctx->datalen * 8;
  ctx->data[63] = (unsigned char)ctx->bitlen;
  ctx->data[62] = (unsigned char)(ctx->bitlen >> 8);
  ctx->data[61] = (unsigned char)(ctx->bitlen >> 16);
  ctx->data[60] = (unsigned char)(ctx->bitlen >> 24);
  ctx->data[59] = (unsigned char)(ctx->bitlen >> 32);
  ctx->data[58] = (unsigned char)(ctx->bitlen >> 40);
  ctx->data[57] = (unsigned char)(ctx->bitlen >> 48);
  ctx->data[56] = (unsigned char)(ctx->bitlen >> 56);
  gen_sha256_transform(ctx, ctx->data);
  for (int j = 0; j < 4; ++j) {
    for (int k = 0; k < 8; ++k) {
      hash[k + (j * 4)] =
          (unsigned char)((ctx->state[j] >> (24 - k * 8)) & 0xff);
    }
  }
}

static uint64_t gen_data_hash(const void *data, size_t len) {
  GenSha256 ctx;
  unsigned char hash[32];
  gen_sha256_init(&ctx);
  gen_sha256_update(&ctx, (const unsigned char *)data, len);
  gen_sha256_final(&ctx, hash);
  uint64_t v = 0;
  for (int i = 0; i < 8; i++)
    v |= (uint64_t)hash[i] << (8 * i);
  return v;
}

static void gen_collect_pack_dir(const char *dir, bool topAssets,
                                 Nob_File_Paths *out) {
  DIR *d = opendir(dir);
  if (d == NULL)
    return;
  struct dirent *ent;
  while ((ent = readdir(d)) != NULL) {
    if (ent->d_name[0] == '.' &&
        (ent->d_name[1] == '\0' ||
         (ent->d_name[1] == '.' && ent->d_name[2] == '\0')))
      continue;
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", dir, ent->d_name);
    struct stat st;
    if (stat(path, &st) != 0)
      continue;
    if (S_ISDIR(st.st_mode)) {
      if (topAssets && (strcmp(ent->d_name, "item") == 0 ||
                        strcmp(ent->d_name, "block") == 0 ||
                        strcmp(ent->d_name, "atlas") == 0))
        continue;
      gen_collect_pack_dir(path, false, out);
    } else if (S_ISREG(st.st_mode)) {
      nob_da_append(out, strdup(path));
    }
  }
  closedir(d);
}

static int gen_strcmp_ptr(const void *a, const void *b) {
  return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static void gen_sb_append_u16le(Nob_String_Builder *sb, uint16_t v) {
  unsigned char b[2] = {(unsigned char)v, (unsigned char)(v >> 8)};
  nob_sb_append_buf(sb, b, sizeof(b));
}

static void gen_sb_append_u32le(Nob_String_Builder *sb, uint32_t v) {
  unsigned char b[4];
  for (int i = 0; i < 4; i++)
    b[i] = (unsigned char)(v >> (8 * i));
  nob_sb_append_buf(sb, b, sizeof(b));
}

static void gen_sb_append_u64le(Nob_String_Builder *sb, uint64_t v) {
  unsigned char b[8];
  for (int i = 0; i < 8; i++)
    b[i] = (unsigned char)(v >> (8 * i));
  nob_sb_append_buf(sb, b, sizeof(b));
}

static bool copy_file_to(const char *src, const char *dst) {
  return nob_copy_file(src, dst);
}

static bool copy_dir_recursive(const char *srcDir, const char *dstDir) {
  if (!nob_mkdir_if_not_exists(dstDir))
    return false;
  Nob_File_Paths children = {0};
  if (!nob_read_entire_dir(srcDir, &children))
    return false;
  for (size_t i = 0; i < children.count; i++) {
    const char *name = children.items[i];
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
      continue;
    const char *src = nob_temp_sprintf("%s/%s", srcDir, name);
    const char *dst = nob_temp_sprintf("%s/%s", dstDir, name);
    Nob_File_Type t = nob_get_file_type(src);
    if (t == NOB_FILE_DIRECTORY) {
      if (!copy_dir_recursive(src, dst))
        return false;
    } else if (t == NOB_FILE_REGULAR) {
      if (!copy_file_to(src, dst))
        return false;
    }
  }
  return true;
}

static bool gen_emit_atlas(Nob_String_Builder *lines, const char *name) {
  char pngPath[256], rawPath[256], metaPath[256];
  snprintf(pngPath, sizeof(pngPath), "build/atlas/%s.png", name);
  snprintf(rawPath, sizeof(rawPath), "build/atlas/%s.raw", name);
  snprintf(metaPath, sizeof(metaPath), "build/atlas/%s.meta", name);
  if (!nob_file_exists(metaPath))
    return false;
  Nob_String_Builder meta = {0};
  if (!nob_read_entire_file(metaPath, &meta))
    return false;
  nob_sb_append_null(&meta);
  unsigned long long sig = 0;
  int npaths = 0, tpr = 0, px = 0;
  if (sscanf(meta.items, "%llu %d %d %d", &sig, &npaths, &tpr, &px) != 4) {
    nob_sb_free(meta);
    return false;
  }
  bool useRaw = false;
  Nob_String_Builder blob = {0};
  size_t rawExpected = (size_t)px * (size_t)px * 4;
  if (nob_file_exists(rawPath) && nob_read_entire_file(rawPath, &blob) &&
      blob.count == rawExpected) {
    useRaw = true;
  } else {
    nob_sb_free(blob);
    blob = (Nob_String_Builder){0};
    if (!nob_file_exists(pngPath) || !nob_read_entire_file(pngPath, &blob)) {
      nob_sb_free(meta);
      return false;
    }
  }
  const char *prefixFmt = "providence_%s_atlas";
  char prefix[128];
  snprintf(prefix, sizeof(prefix), prefixFmt, name);
  nob_sb_append_cstr(lines, "__asm__(\n");
  nob_sb_append_cstr(lines, "\".section .rodata\\n\"\n");
  nob_sb_appendf(lines, "\".global %s_data\\n\"\n", prefix);
  nob_sb_appendf(lines, "\"%s_data:\\n\"\n", prefix);
  nob_sb_appendf(lines, "\".incbin \\\"%s\\\"\\n\"\n",
                 useRaw ? rawPath : pngPath);
  nob_sb_append_cstr(lines, ");\n");
  nob_sb_appendf(lines, "extern const unsigned char %s_data[];\n", prefix);
  if (useRaw) {
    nob_sb_appendf(lines, "const unsigned char *%s_raw = %s_data;\n", prefix,
                   prefix);
    nob_sb_appendf(lines, "const unsigned int %s_raw_len = %zuU;\n", prefix,
                   blob.count);
    nob_sb_appendf(lines, "const unsigned char *%s_png = 0;\n", prefix);
    nob_sb_appendf(lines, "const unsigned int %s_png_len = 0U;\n", prefix);
    nob_sb_appendf(lines, "const unsigned long long %s_png_hash = 0ULL;\n",
                   prefix);
  } else {
    nob_sb_appendf(lines, "const unsigned char *%s_raw = 0;\n", prefix);
    nob_sb_appendf(lines, "const unsigned int %s_raw_len = 0U;\n", prefix);
    nob_sb_appendf(lines, "const unsigned char *%s_png = %s_data;\n", prefix,
                   prefix);
    nob_sb_appendf(lines, "const unsigned int %s_png_len = %zuU;\n", prefix,
                   blob.count);
    nob_sb_appendf(lines, "const unsigned long long %s_png_hash = %lluULL;\n",
                   prefix,
                   (unsigned long long)gen_data_hash(blob.items, blob.count));
  }
  nob_sb_appendf(lines, "const unsigned long long %s_sig = %lluULL;\n", prefix,
                 sig);
  nob_sb_appendf(lines, "const int %s_npaths = %d;\n", prefix, npaths);
  nob_sb_appendf(lines, "const int %s_tilesPerRow = %d;\n", prefix, tpr);
  nob_sb_appendf(lines, "const int %s_pixelSize = %d;\n", prefix, px);
  nob_sb_append_cstr(lines, "\n");
  nob_sb_free(blob);
  nob_sb_free(meta);
  return true;
}

static bool gen_embedded_run(void) {
  Nob_String_Builder lines = {0};
  nob_sb_append_cstr(&lines, "#include <stddef.h>\n\n");
  if (!gen_emit_atlas(&lines, "items") || !gen_emit_atlas(&lines, "blocks")) {
    nob_sb_free(lines);
    return false;
  }

  Nob_File_Paths rels = {0};
  gen_collect_pack_dir("assets", true, &rels);
  DIR *core = opendir("core");
  if (core != NULL) {
    struct dirent *ent;
    while ((ent = readdir(core)) != NULL) {
      size_t len = strlen(ent->d_name);
      if (ent->d_name[0] == '.' || len < 5 ||
          strcmp(ent->d_name + len - 5, ".json") != 0)
        continue;
      char path[1024];
      snprintf(path, sizeof(path), "core/%s", ent->d_name);
      struct stat st;
      if (stat(path, &st) == 0 && S_ISREG(st.st_mode))
        nob_da_append(&rels, strdup(path));
    }
    closedir(core);
  }
  qsort(rels.items, rels.count, sizeof(rels.items[0]), gen_strcmp_ptr);

  Nob_String_Builder *blobs =
      calloc(rels.count > 0 ? rels.count : 1, sizeof(*blobs));
  uint64_t headerSize = 8;
  for (size_t i = 0; i < rels.count; i++) {
    if (!nob_read_entire_file(rels.items[i], &blobs[i]))
      return false;
    headerSize += 2 + strlen(rels.items[i]) + 16;
  }
  Nob_String_Builder pack = {0};
  nob_sb_append_buf(&pack, "PAK1", 4);
  gen_sb_append_u32le(&pack, (uint32_t)rels.count);
  uint64_t offset = headerSize;
  for (size_t i = 0; i < rels.count; i++) {
    gen_sb_append_u16le(&pack, (uint16_t)strlen(rels.items[i]));
    nob_sb_append_cstr(&pack, rels.items[i]);
    gen_sb_append_u64le(&pack, offset);
    gen_sb_append_u64le(&pack, (uint64_t)blobs[i].count);
    offset += blobs[i].count;
  }
  for (size_t i = 0; i < rels.count; i++) {
    if (blobs[i].count > 0)
      nob_sb_append_buf(&pack, blobs[i].items, blobs[i].count);
    nob_sb_free(blobs[i]);
  }
  free(blobs);

  bool packSame = false;
  Nob_String_Builder existing = {0};
  if (nob_file_exists("build/assets.pack") &&
      nob_read_entire_file("build/assets.pack", &existing) &&
      existing.count == pack.count &&
      memcmp(existing.items, pack.items, pack.count) == 0)
    packSame = true;
  nob_sb_free(existing);
  if (!packSame &&
      !nob_write_entire_file("build/assets.pack", pack.items, pack.count)) {
    nob_sb_free(pack);
    nob_sb_free(lines);
    return false;
  }

  nob_sb_append_cstr(&lines, "__asm__(\n");
  nob_sb_append_cstr(&lines, "\".section .rodata\\n\"\n");
  nob_sb_append_cstr(&lines, "\".global providence_assets_pack_data\\n\"\n");
  nob_sb_append_cstr(&lines, "\"providence_assets_pack_data:\\n\"\n");
  nob_sb_append_cstr(&lines, "\".incbin \\\"build/assets.pack\\\"\\n\"\n");
  nob_sb_append_cstr(&lines, ");\n");
  nob_sb_append_cstr(
      &lines, "extern const unsigned char providence_assets_pack_data[];\n");
  nob_sb_append_cstr(&lines, "const unsigned char *providence_assets_pack = "
                             "providence_assets_pack_data;\n");
  nob_sb_appendf(&lines,
                 "const unsigned int providence_assets_pack_len = %zuU;\n",
                 pack.count);
  nob_sb_appendf(&lines,
                 "const unsigned long long providence_assets_pack_hash = "
                 "%lluULL;\n",
                 (unsigned long long)gen_data_hash(pack.items, pack.count));
  nob_sb_free(pack);

  {
    Nob_String_Builder cook = {0};
    unsigned long long cookHash = 0;
    if (nob_file_exists("build/registry_cook.bin") &&
        nob_read_entire_file("build/registry_cook.bin", &cook) &&
        cook.count > 0) {
      Nob_String_Builder hashSb = {0};
      if (nob_file_exists("build/registry_cook.hash") &&
          nob_read_entire_file("build/registry_cook.hash", &hashSb) &&
          hashSb.count > 0) {
        char tmp[64] = {0};
        size_t n =
            hashSb.count < sizeof(tmp) - 1 ? hashSb.count : sizeof(tmp) - 1;
        memcpy(tmp, hashSb.items, n);
        cookHash = strtoull(tmp, NULL, 16);
      }
      nob_sb_free(hashSb);
      nob_sb_append_cstr(&lines, "__asm__(\n");
      nob_sb_append_cstr(&lines, "\".section .rodata\\n\"\n");
      nob_sb_append_cstr(&lines,
                         "\".global providence_registry_cook_data\\n\"\n");
      nob_sb_append_cstr(&lines, "\"providence_registry_cook_data:\\n\"\n");
      nob_sb_append_cstr(&lines,
                         "\".incbin \\\"build/registry_cook.bin\\\"\\n\"\n");
      nob_sb_append_cstr(&lines, ");\n");
      nob_sb_append_cstr(
          &lines,
          "extern const unsigned char providence_registry_cook_data[];\n");
      nob_sb_append_cstr(&lines,
                         "const unsigned char *providence_registry_cook_blob = "
                         "providence_registry_cook_data;\n");
      nob_sb_appendf(
          &lines,
          "const unsigned int providence_registry_cook_blob_len = %zuU;\n",
          cook.count);
      nob_sb_appendf(
          &lines,
          "const unsigned long long providence_registry_cook_hash = %lluULL;\n",
          cookHash);
    } else {
      nob_sb_append_cstr(
          &lines, "const unsigned char *providence_registry_cook_blob = 0;\n");
      nob_sb_append_cstr(
          &lines,
          "const unsigned int providence_registry_cook_blob_len = 0;\n");
      nob_sb_append_cstr(
          &lines,
          "const unsigned long long providence_registry_cook_hash = 0ULL;\n");
    }
    nob_sb_free(cook);
  }

  bool textSame = false;
  Nob_String_Builder existingC = {0};
  if (nob_read_entire_file("build/embedded_data.c", &existingC) &&
      existingC.count == lines.count &&
      memcmp(existingC.items, lines.items, lines.count) == 0)
    textSame = true;
  nob_sb_free(existingC);
  if (!textSame && !nob_write_entire_file("build/embedded_data.c", lines.items,
                                          lines.count)) {
    nob_sb_free(lines);
    return false;
  }
  nob_sb_free(lines);
  return true;
}

static bool gen_textures(bool force) {
  if (!nob_mkdir_if_not_exists("build/gen_stamps"))
    return false;
  if (force) {
    const char *dirs[] = {
        "assets/fluid",         "assets/item/ores",
        "assets/item/dusts",    "assets/item/cables",
        "assets/item/misc",     "assets/block/ores",
        "assets/block/casings", "assets/item/sciences",
        "assets/item/voltages", "assets/item/voltage_materials"};
    for (size_t i = 0; i < NOB_ARRAY_LEN(dirs); i++) {
      if (!gen_force_clean_dir(dirs[i]))
        return false;
    }
  }
  static const GenTextureStep steps[] = {
      {.dir = "assets/item/ores",
       .suffix = "_base.png",
       .data = "core/material_data.json",
       .override = true,
       .name_template = "{color}_{form}",
       .exclude_forms_no_ore =
           "concentrated,crushed,crushed_purified,crushed_refined,dust_impure,"
           "dust_pure,powder,raw_ore,shard,sludge",
       .exclude_name = "crystal_base.png"},
      {.dir = "assets/item/ores",
       .name = "crystal_base.png",
       .data = "core/material_data.json",
       .override = true,
       .name_template = "{color}_crystal",
       .require_flag = true,
       .flag_column = "hasCrystal"},
      {.dir = "assets/item/dusts",
       .suffix = "_base.png",
       .data = "core/dust_data.json",
       .override = true,
       .name_template = "{color}_{form}"},
      {.dir = "assets/item/misc",
       .suffix = "_base.png",
       .data = "core/material_data.json",
       .override = true,
       .name_template = "{color}_{form}",
       .part_materials = "core/part_materials.json"},
      {.dir = "assets/item/voltage_materials",
       .suffix = "_base.png",
       .data = "core/material_data.json",
       .override = true,
       .name_template = "{color}_{form}",
       .voltage_materials_only = true},
      {.dir = "assets/fluid",
       .name = "fluid_base.png",
       .data = "core/fluid_data.json",
       .override = true,
       .name_template = "{color}"},
      {.dir = "assets/fluid",
       .name = "fluid_base.png",
       .data = "core/material_data.json",
       .override = true,
       .name_template = "molten_{color}"},
      {.dir = "assets/fluid",
       .name = "pregnant_fluid_base.png",
       .data = "core/material_data.json",
       .override = true,
       .name_template = "{color}_pregnant_leach_solution",
       .require_flag = true,
       .flag_column = "hasPLS"},
      {.dir = "assets/item/cables",
       .suffix = "_base.png",
       .data = "core/material_data.json",
       .override = true,
       .name_template = "{color}_{form}"},
      {.dir = "assets/block/ores",
       .suffix = "_base.png",
       .data = "core/material_data.json",
       .override = false,
       .variant_group = true,
       .name_template = "{color}_ore",
       .require_flag = true,
       .keep_gray = true,
       .exclude_name = "block_base.png,frame_base.png"},
      {.dir = "assets/block/ores",
       .name = "block_base.png",
       .data = "core/material_data.json",
       .override = true,
       .name_template = "{color}_block"},
      {.dir = "assets/block/ores",
       .name = "frame_base.png",
       .data = "core/material_data.json",
       .override = true,
       .name_template = "{color}_frame"},
      {.dir = "assets/block/casings",
       .suffix = "_base.png",
       .data = "core/voltage_data.json",
       .override = true,
       .name_template = "{color}_{form}",
       .lower_names = true,
       .exclude_name = "coil_base.png,fusion_base.png"},
      {.dir = "assets/item/sciences",
       .suffix = "_base.png",
       .data = "core/voltage_data.json",
       .override = true,
       .name_template = "{color}_{form}",
       .lower_names = true},
      {.dir = "assets/item/voltages",
       .suffix = "_base.png",
       .data = "core/voltage_data.json",
       .override = true,
       .name_template = "{color}_{form}",
       .lower_names = true},
      {.dir = "assets/block/buses",
       .suffix = "_base.png",
       .data = "core/voltage_data.json",
       .override = true,
       .name_template = "{color}_{form}",
       .lower_names = true},
  };
  for (size_t i = 0; i < NOB_ARRAY_LEN(steps); i++) {
    if (!gen_textures_run_step(&steps[i], force))
      return false;
  }
  Nob_Cmd cmd = {0};
  static const char *gen_skip[] = {"apply_colors.py", "common.py",
                                   "material_data.py", "gen_multiblock.py",
                                   "gen_machine.py"};
  Nob_File_Paths gen_tools = {0};
  if (!nob_read_entire_dir("tools", &gen_tools))
    return false;
  for (size_t gi = 0; gi < gen_tools.count; gi++) {
    const char *gname = gen_tools.items[gi];
    if (!nob_sv_ends_with_cstr(nob_sv_from_cstr(gname), ".py"))
      continue;
    bool skip = false;
    for (size_t k = 0; k < NOB_ARRAY_LEN(gen_skip); k++)
      if (strcmp(gname, gen_skip[k]) == 0)
        skip = true;
    if (skip)
      continue;
    cmd.count = 0;
    nob_cmd_append(&cmd, "python3", nob_temp_sprintf("tools/%s", gname));
    if (force)
      nob_cmd_append(&cmd, "--force");
    if (!nob_cmd_run(&cmd))
      return false;
  }
  return true;
}

static bool build_link_game(Nob_File_Paths *objs, bool target_windows) {
  Nob_Cmd cmd = {0};
  if (!HOST_WINDOWS && target_windows)
    nob_cmd_append(&cmd, "x86_64-w64-mingw32-gcc");
  else
    nob_cc(&cmd);
  nob_cmd_append(&cmd, "-o", BinPath(target_windows));
  for (size_t i = 0; i < objs->count; ++i)
    nob_cmd_append(&cmd, objs->items[i]);
  if (target_windows) {
    nob_cmd_append(&cmd, "external/libraylib.a");
    if (!HOST_WINDOWS) {
      nob_cmd_append(&cmd, "-Wl,--defsym=stat64i32=_stat64i32");
      nob_cmd_append(&cmd, "-lopengl32", "-lgdi32", "-lwinmm", "-lmsvcrt",
                     "-static");
    } else {
      nob_cmd_append(&cmd, "-lopengl32", "-lgdi32", "-lwinmm");
    }
  } else {
    nob_cmd_append(&cmd, "-Lexternal", "-lraylib");
    nob_cmd_append(&cmd, "-Wl,-rpath,$ORIGIN");
    nob_cmd_append(&cmd, "-pthread");
  }
  nob_cmd_append(&cmd, "-lm", "-O3", "-Wno-missing-field-initializers");
  if (!nob_cmd_run(&cmd))
    return false;
  if (!target_windows) {
    Nob_File_Paths ex = {0};
    if (nob_read_entire_dir("external", &ex)) {
      for (size_t i = 0; i < ex.count; i++) {
        const char *p = ex.items[i];
        if (strcmp(p, ".") == 0 || strcmp(p, "..") == 0)
          continue;
        if (strstr(p, "libraylib") == NULL)
          continue;
        const char *src = nob_temp_sprintf("external/%s", p);
        if (nob_get_file_type(src) == NOB_FILE_DIRECTORY)
          continue;
        nob_copy_file(src, nob_temp_sprintf("build/%s", p));
      }
    }
  } else {
    if (nob_file_exists("external/raylib.dll"))
      nob_copy_file("external/raylib.dll", "build/raylib.dll");
  }
  return true;
}

static uint64_t hashAccAtlas;
static uint64_t hashAccCook;
static bool hashAtlasActive;

static int64_t nob_file_mtime(const char *path) {
  struct stat st;
  if (stat(path, &st) != 0)
    return -1;
  return (int64_t)st.st_mtime;
}

static uint64_t hash_file_contents(uint64_t h, const char *path) {
  FILE *f = fopen(path, "rb");
  if (f == NULL)
    return h;
  uint64_t fh = 1469598103934665603ULL;
  unsigned char buf[65536];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
    for (size_t i = 0; i < n; i++) {
      fh ^= buf[i];
      fh *= 1099511628211ULL;
    }
  fclose(f);
  for (const char *p = path; *p; p++) {
    fh ^= (unsigned char)*p;
    fh *= 1099511628211ULL;
  }
  return h + fh;
}

static uint64_t atlas_hash_add(uint64_t h, const char *path) {
  return hash_file_contents(h, path);
}

static bool hash_collect_file(Nob_Walk_Entry entry) {
  if (entry.type != NOB_FILE_REGULAR)
    return true;
  if (hashAtlasActive)
    hashAccAtlas = hash_file_contents(hashAccAtlas, entry.path);
  hashAccCook = hash_file_contents(hashAccCook, entry.path);
  return true;
}

static void input_hashes(uint64_t *atlasOut, uint64_t *cookOut) {
  hashAccAtlas = 1469598103934665603ULL;
  hashAccCook = 1469598103934665603ULL;
  const char *atlasFiles[] = {"src/items.c", "src/block.c", "nob.c"};
  for (size_t i = 0; i < sizeof(atlasFiles) / sizeof(atlasFiles[0]); i++)
    hashAccAtlas = atlas_hash_add(hashAccAtlas, atlasFiles[i]);
  const char *cookFiles[] = {"include/registry_cook.h", "nob.c"};
  for (size_t i = 0; i < sizeof(cookFiles) / sizeof(cookFiles[0]); i++)
    hashAccCook = hash_file_contents(hashAccCook, cookFiles[i]);
  hashAtlasActive = true;
  nob_walk_dir("assets", hash_collect_file);
  nob_walk_dir("core", hash_collect_file);
  hashAtlasActive = false;
  nob_walk_dir("src", hash_collect_file);
  nob_walk_dir("include", hash_collect_file);
  *atlasOut = hashAccAtlas;
  *cookOut = hashAccCook;
}

static void print_usage(const char *prog) {
  printf("Usage: %s [options] \n", prog);
  printf("  -r, --run           Build and run \n");
  printf("  -R, --release       Build release (O3) and stage "
         "release/<platform>/ \n");
  printf("  -w, --windows       Target windows release folder (with -R) \n");
  printf("  -d, --dump [path]   Build and dump all registered game data to "
         "JSON\n");
  printf("      Dump filters: --kind item|fluid|both --tier <tier> --only "
         "no-recipe|no-producer|no-consumer|has-recipe|has-producer|has-"
         "consumer\n");
  printf("                    --name <substr> --tag <tag> --machine <id> "
         "--produced-by <id> --consumed-by <id>\n");
  printf("                    --uses-recipes N --producer-recipes N "
         "--consumer-recipes N --min-uses N --max-uses N --limit N --format "
         "json|txt --include-exempt --summary\n");
  printf("  --dump-multiblock <name>  Print a multiblock's pattern layers\n");
  printf("  --query <kind> <name>  Query item/fluid/machine/block/recipe \n");
  printf(
      "  -c, --check         Build and validate all registered game data \n");
  printf("                      (with -c: --loose reports without failing)\n");
  printf("                      --update-baseline refreshes the data check "
         "baseline\n");
  printf("                      --no-baseline skips baseline comparison\n");
  printf("  --check-chain <tier> <targets...>  With -c: verify each "
         "target's whole chain is <= tier (e.g. -c --check-chain Flask) \n");
  printf("  -W<cat>, -Wno-<cat>  Filter check categories (e.g. "
         "-Wno-fluid-no-consumer, -Witem-tier) \n");
  printf("  --machines/--items   Only show machine (no recipes / no "
         "producer) / item no-recipe checks; --no-machines/--no-items "
         "hide them \n");
  printf("  -error, --errors-only  Only show check errors (hide warnings); "
         "-warnings/--warnings-only does the reverse \n");
  printf("  --item-chain <name>  Build and write the production chain "
         "JSON for an item/fluid (--chain-direction, --chain-depth, "
         "--chain-out) \n");
  printf("  --chain-scan <depth>  Dump every chain that reaches <depth> to "
         "build/chain_<depth>/ (--chain-out overrides) \n");
  printf("  -t, --test [names]  Build and run tests (only the named "
         "ones, e.g. machine_bench; 'changed' selects tests related to git "
         "changes) \n");
  printf("  -g, --gen-textures  Generate textures \n");
  printf("  -f, --force         Force regenerate (with -g: delete generated "
         "textures/json) \n");
  printf("  -h, --help          Show this help \n");
}

static Nob_String_View TestNormalizedName(const char *path) {
  Nob_String_View name = nob_sv_from_cstr(nob_path_name(path));
  if (name.count > 2 && name.data[name.count - 2] == '.' &&
      name.data[name.count - 1] == 'c')
    name.count -= 2;
  if (name.count > 5 && strncmp(name.data, "test_", 5) == 0) {
    name.data += 5;
    name.count -= 5;
  }
  return name;
}

static bool TestFilterMatches(const char *src, const char *filter) {
  Nob_String_View a = TestNormalizedName(src);
  Nob_String_View b = TestNormalizedName(filter);
  return a.count == b.count && strncmp(a.data, b.data, a.count) == 0;
}

#define DATA_CHECK_BASELINE "data_check_baseline.txt"
#define DATA_CHECK_OUTPUT "build/data_check.out"

static void CheckExtractSummary(const char *text, Nob_String_Builder *out) {
  const char *p = text;
  while (*p) {
    const char *nl = strchr(p, '\n');
    size_t len = nl != NULL ? (size_t)(nl - p) : strlen(p);
    char line[512];
    size_t n = len < sizeof(line) - 1 ? len : sizeof(line) - 1;
    memcpy(line, p, n);
    line[n] = '\0';
    if (strncmp(line, "[check] ", 8) == 0 &&
        (strstr(line, " errors, ") != NULL ||
         strstr(line, "by category:") != NULL)) {
      nob_sb_append_buf(out, line, n);
      nob_sb_append_cstr(out, "\n");
    }
    if (nl == NULL)
      break;
    p = nl + 1;
  }
}

static bool CheckFiltersAffectBaseline(const Nob_File_Paths *filters) {
  for (size_t i = 0; i < filters->count; i++) {
    const char *f = filters->items[i];
    if (strcmp(f, "--loose") != 0 && strcmp(f, "-loose") != 0)
      return true;
  }
  return false;
}

static bool CollectChangedPaths(Nob_File_Paths *out) {
  const char *tmp = "build/changed_files.txt";
  Nob_Cmd cmd = {0};
  nob_cmd_append(&cmd, "git", "status", "--porcelain", "--untracked-files=all");
  if (!nob_cmd_run(&cmd, .stdout_path = tmp))
    return false;
  Nob_String_Builder sb = {0};
  if (!nob_read_entire_file(tmp, &sb))
    return false;
  nob_sb_append_null(&sb);
  char *p = sb.items;
  while (*p) {
    char *nl = strchr(p, '\n');
    if (nl != NULL)
      *nl = '\0';
    if (strlen(p) > 3) {
      char *path = p + 3;
      char *arrow = strstr(path, " -> ");
      if (arrow != NULL)
        path = arrow + 4;
      size_t len = strlen(path);
      while (len > 0 && (path[len - 1] == '\r' || path[len - 1] == ' '))
        path[--len] = '\0';
      if (len >= 2 && path[0] == '"' && path[len - 1] == '"') {
        path++;
        path[len - 2] = '\0';
      }
      if (path[0] != '\0')
        nob_da_append(out, strdup(path));
    }
    if (nl == NULL)
      break;
    p = nl + 1;
  }
  nob_sb_free(sb);
  return true;
}

static bool ChangedTokenMatchesTest(const char *token, size_t len,
                                    const char *testName) {
  if (len < 4 || len >= 64)
    return false;
  char tok[64];
  for (size_t i = 0; i < len; i++)
    tok[i] = (char)tolower((unsigned char)token[i]);
  tok[len] = '\0';
  static const char *const ignore[] = {"test",   "src",  "include", "core",
                                       "assets", "data", "main",    "json"};
  for (size_t i = 0; i < NOB_ARRAY_LEN(ignore); i++)
    if (strcmp(tok, ignore[i]) == 0)
      return false;
  if (len > 4 && tok[len - 1] == 's')
    tok[len - 1] = '\0';
  return strstr(testName, tok) != NULL || strstr(tok, testName) != NULL;
}

static bool ChangedPathMatchesTest(const char *path, const char *testSrc) {
  Nob_String_View tv = TestNormalizedName(testSrc);
  char testName[128];
  size_t n = tv.count < sizeof(testName) - 1 ? tv.count : sizeof(testName) - 1;
  for (size_t i = 0; i < n; i++)
    testName[i] = (char)tolower((unsigned char)tv.data[i]);
  testName[n] = '\0';
  const char *p = path;
  while (*p) {
    while (*p && !isalnum((unsigned char)*p))
      p++;
    const char *start = p;
    while (*p && isalnum((unsigned char)*p))
      p++;
    if (p > start &&
        ChangedTokenMatchesTest(start, (size_t)(p - start), testName))
      return true;
  }
  return false;
}

static void CollectChangedTestFilters(Nob_File_Paths *testSrcs,
                                      Nob_File_Paths *filters) {
  Nob_File_Paths changed = {0};
  if (!CollectChangedPaths(&changed) || changed.count == 0)
    return;
  for (size_t i = 0; i < testSrcs->count; i++) {
    bool match = false;
    for (size_t c = 0; c < changed.count && !match; c++)
      match = ChangedPathMatchesTest(changed.items[c], testSrcs->items[i]);
    if (!match)
      continue;
    Nob_String_View name = TestNormalizedName(testSrcs->items[i]);
    char buf[128];
    snprintf(buf, sizeof(buf), "%.*s", (int)name.count, name.data);
    bool exists = false;
    for (size_t f = 0; f < filters->count && !exists; f++)
      exists = strcmp(filters->items[f], buf) == 0;
    if (!exists)
      nob_da_append(filters, strdup(buf));
  }
}

int main(int argc, char **argv) {
  NOB_GO_REBUILD_URSELF(argc, argv);
  bool do_run = false;
  bool do_release = false;
  bool target_windows =
#ifdef _WIN32
      true;
#else
      false;
#endif
  bool do_dump = false;
  bool do_check = false;
  bool check_update_baseline = false;
  bool check_no_baseline = false;
  bool chain_check = false;
  bool chain_args_open = false;
  Nob_File_Paths check_filters = {0};
  Nob_File_Paths chain_args = {0};
  Nob_File_Paths dump_args = {0};
  const char *dump_path = "build/game_dump.json";
  const char *multiblock_dump_name = NULL;
  const char *query_kind = NULL;
  const char *query_name = NULL;
  bool do_test = false;
  bool test_names_open = false;
  Nob_File_Paths test_filters = {0};
  bool do_gen_textures = false;
  bool do_force = false;
  bool do_find = false;
  Nob_File_Paths find_args = {0};
  bool do_chain = false;
  bool do_chain_scan = false;
  const char *chain_scan_depth = NULL;
  const char *chain_name = NULL;
  const char *chain_direction = NULL;
  const char *chain_depth = NULL;
  const char *chain_out = NULL;
  for (int i = 1; i < argc; i++) {
    const char *arg = argv[i];
    if (strcmp("-r", arg) == 0 || strcmp("--run", arg) == 0)
      do_run = true;
    else if (strcmp("-R", arg) == 0 || strcmp("--release", arg) == 0)
      do_release = true;
    else if (strcmp("-w", arg) == 0 || strcmp("--windows", arg) == 0) {
      do_release = true;
      target_windows = true;
    } else if (strcmp("-d", arg) == 0 || strcmp("--dump", arg) == 0) {
      do_dump = true;
      if (i + 1 < argc && argv[i + 1][0] != '-') {
        dump_path = argv[++i];
      }
    } else if (strcmp("--dump-mode", arg) == 0 || strcmp("--kind", arg) == 0 ||
               strcmp("--tier", arg) == 0 || strcmp("--only", arg) == 0 ||
               strcmp("--name", arg) == 0 || strcmp("--tag", arg) == 0 ||
               strcmp("--machine", arg) == 0 ||
               strcmp("--produced-by", arg) == 0 ||
               strcmp("--consumed-by", arg) == 0 ||
               strcmp("--format", arg) == 0 || strcmp("--sort", arg) == 0 ||
               strcmp("--uses-recipes", arg) == 0 ||
               strcmp("--producer-recipes", arg) == 0 ||
               strcmp("--consumer-recipes", arg) == 0 ||
               strcmp("--min-uses", arg) == 0 ||
               strcmp("--max-uses", arg) == 0 || strcmp("--limit", arg) == 0) {
      if (i + 1 >= argc) {
        nob_log(NOB_ERROR, "%s requires a value", arg);
        return 1;
      }
      do_dump = true;
      nob_da_append(&dump_args, strdup(arg));
      nob_da_append(&dump_args, strdup(argv[++i]));
    } else if (strcmp("--desc", arg) == 0 || strcmp("--summary", arg) == 0 ||
               strcmp("--include-exempt", arg) == 0 ||
               strcmp("--recipe-ids", arg) == 0) {
      do_dump = true;
      nob_da_append(&dump_args, strdup(arg));
    } else if (strcmp("--find", arg) == 0 || strcmp("--find-use", arg) == 0) {
      if (i + 1 >= argc) {
        nob_log(NOB_ERROR, "%s requires an item or fluid name", arg);
        return 1;
      }
      do_find = true;
      nob_da_append(&find_args, strdup(arg));
      nob_da_append(&find_args, strdup(argv[++i]));
    } else if (strcmp("--item-chain", arg) == 0) {
      if (i + 1 >= argc) {
        nob_log(NOB_ERROR, "--item-chain requires an item or fluid name");
        return 1;
      }
      do_chain = true;
      chain_name = argv[++i];
    } else if (strcmp("--chain-scan", arg) == 0) {
      if (i + 1 >= argc) {
        nob_log(NOB_ERROR, "--chain-scan requires a depth");
        return 1;
      }
      do_chain_scan = true;
      chain_scan_depth = argv[++i];
    } else if (strcmp("--chain-direction", arg) == 0) {
      if (i + 1 >= argc) {
        nob_log(NOB_ERROR, "--chain-direction requires a value");
        return 1;
      }
      chain_direction = argv[++i];
    } else if (strcmp("--chain-depth", arg) == 0) {
      if (i + 1 >= argc) {
        nob_log(NOB_ERROR, "--chain-depth requires a value");
        return 1;
      }
      chain_depth = argv[++i];
    } else if (strcmp("--chain-out", arg) == 0) {
      if (i + 1 >= argc) {
        nob_log(NOB_ERROR, "--chain-out requires a path");
        return 1;
      }
      chain_out = argv[++i];
    } else if (strcmp("--query", arg) == 0) {
      if (i + 2 >= argc) {
        nob_log(NOB_ERROR, "--query requires a kind and a name");
        return 1;
      }
      query_kind = argv[++i];
      query_name = argv[++i];
    } else if (strcmp("--dump-multiblock", arg) == 0) {
      if (i + 1 >= argc) {
        nob_log(NOB_ERROR,
                "--dump-multiblock requires a machine or block name");
        return 1;
      }
      multiblock_dump_name = argv[++i];
    } else if (strcmp("-c", arg) == 0 || strcmp("--check", arg) == 0)
      do_check = true;
    else if (strcmp("--update-baseline", arg) == 0)
      check_update_baseline = true;
    else if (strcmp("--no-baseline", arg) == 0)
      check_no_baseline = true;
    else if (strcmp("--check-chain", arg) == 0) {
      chain_check = true;
      chain_args_open = true;
      nob_da_append(&chain_args, strdup(arg));
    } else if (chain_args_open) {
      nob_da_append(&chain_args, strdup(arg));
    } else if (strcmp("-t", arg) == 0 || strcmp("--test", arg) == 0) {
      do_test = true;
      test_names_open = true;
    } else if (strcmp("-g", arg) == 0 || strcmp("--gen-textures", arg) == 0)
      do_gen_textures = true;
    else if (strcmp("-f", arg) == 0 || strcmp("--force", arg) == 0)
      do_force = true;
    else if (strcmp("-h", arg) == 0 || strcmp("--help", arg) == 0) {
      print_usage(argv[0]);
      return 0;
    } else if (strncmp(arg, "-W", 2) == 0 ||
               (arg[0] == '-' && arg[1] != '-' &&
                strchr(arg + 1, '-') != NULL) ||
               strcmp(arg, "-error") == 0 || strcmp(arg, "-errors") == 0 ||
               strcmp(arg, "-warning") == 0 || strcmp(arg, "-warnings") == 0 ||
               strcmp(arg, "--errors-only") == 0 ||
               strcmp(arg, "--warnings-only") == 0 ||
               strcmp(arg, "--machines") == 0 ||
               strcmp(arg, "-machines") == 0 || strcmp(arg, "--items") == 0 ||
               strcmp(arg, "-items") == 0 ||
               strcmp(arg, "--no-machines") == 0 ||
               strcmp(arg, "-no-machines") == 0 ||
               strcmp(arg, "--no-items") == 0 ||
               strcmp(arg, "-no-items") == 0 || strcmp(arg, "--loose") == 0 ||
               strcmp(arg, "-loose") == 0) {
      nob_da_append(&check_filters, strdup(arg));
    } else if (test_names_open && arg[0] != '-') {
      nob_da_append(&test_filters, strdup(arg));
    } else {
      nob_log(NOB_ERROR, "Unknown argument: %s", arg);
      print_usage(argv[0]);
      return 1;
    }
  }

  const char *bin_host = BinPath(HOST_WINDOWS);
  if (!nob_mkdir_if_not_exists(BUILD_FOLDER))
    return 1;
  if (!nob_mkdir_if_not_exists(OBJ_FOLDER))
    return 1;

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

  if (!nob_file_exists("build/embedded_data.c")) {
    if (!nob_write_entire_file("build/embedded_data.c", embedded_stub_c,
                               strlen(embedded_stub_c)))
      return 1;
  }
  nob_da_append(&sources, strdup("build/embedded_data.c"));

  if (do_gen_textures) {
    if (!gen_textures(do_force))
      return 1;
  }

  uint64_t atlasHash = 0, cookHash = 0;
  input_hashes(&atlasHash, &cookHash);
  bool atlasStampOk = false;
  {
    Nob_String_Builder stamp = {0};
    if (nob_file_exists("build/atlas_stamp.txt") &&
        nob_read_entire_file("build/atlas_stamp.txt", &stamp) &&
        stamp.count > 0) {
      char stampBuf[32];
      size_t n = stamp.count < sizeof(stampBuf) - 1 ? stamp.count
                                                    : sizeof(stampBuf) - 1;
      memcpy(stampBuf, stamp.items, n);
      stampBuf[n] = '\0';
      atlasStampOk = (strtoull(stampBuf, NULL, 10) == atlasHash);
    }
    nob_sb_free(stamp);
  }
  bool cookStampOk = false;
  {
    Nob_String_Builder stamp = {0};
    if (nob_file_exists("build/registry_cook.stamp") &&
        nob_read_entire_file("build/registry_cook.stamp", &stamp) &&
        stamp.count > 0) {
      char stampBuf[64];
      size_t n = stamp.count < sizeof(stampBuf) - 1 ? stamp.count
                                                    : sizeof(stampBuf) - 1;
      memcpy(stampBuf, stamp.items, n);
      stampBuf[n] = '\0';
      cookStampOk = (strtoull(stampBuf, NULL, 16) == cookHash) &&
                    nob_file_exists("build/registry_cook.bin");
    }
    nob_sb_free(stamp);
    if (cookStampOk) {
      Nob_String_Builder cooked = {0};
      if (nob_file_exists("build/registry_cook.hash") &&
          nob_read_entire_file("build/registry_cook.hash", &cooked) &&
          cooked.count > 0) {
        char hashBuf[64];
        size_t n = cooked.count < sizeof(hashBuf) - 1 ? cooked.count
                                                      : sizeof(hashBuf) - 1;
        memcpy(hashBuf, cooked.items, n);
        hashBuf[n] = '\0';
        cookStampOk = strtoull(hashBuf, NULL, 16) == cookHash;
      } else {
        cookStampOk = false;
      }
      nob_sb_free(cooked);
    }
    if (cookStampOk) {
      int64_t binMtime = nob_file_mtime("build/registry_cook.bin");
      int64_t srcMtime = nob_file_mtime("build/embedded_data.c");
      int64_t objMtime = nob_file_mtime(OBJ_FOLDER "/embedded_data.c.o");
      if (binMtime < 0 || srcMtime < 0 || objMtime < 0 || srcMtime < binMtime ||
          objMtime < srcMtime)
        cookStampOk = false;
    }
  }
  if (!atlasStampOk || !cookStampOk) {
    if (!gen_embedded_run() &&
        !nob_write_entire_file("build/embedded_data.c", embedded_stub_c,
                               strlen(embedded_stub_c)))
      return 1;
  }

  bool cross_win = (!HOST_WINDOWS && target_windows && do_release);
  const char *obj_dir = cross_win ? OBJ_FOLDER_WIN : OBJ_FOLDER;
  if (cross_win && !nob_mkdir_if_not_exists(obj_dir))
    return 1;
  (void)obj_dir;

  bool any_compiled = false;
  Nob_Procs procs = {0};
  size_t max_procs = nob_nprocs() ? nob_nprocs() : 4;

  for (size_t i = 0; i < sources.count; ++i) {
    const char *src = sources.items[i];
    const char *obj = get_obj_path_for(src, cross_win);

    Nob_File_Paths inputs = {0};
    nob_da_append(&inputs, src);
    for (size_t h = 0; h < headers.count; h++) {
      nob_da_append(&inputs, headers.items[h]);
    }

    if (nob_needs_rebuild(obj, inputs.items, inputs.count)) {
      Nob_Cmd cmd = {0};
      if (cross_win)
        nob_cmd_append(&cmd, "x86_64-w64-mingw32-gcc");
      else
        nob_cc(&cmd);
      nob_cmd_append(&cmd, CC_COMMON_FLAGS);
      nob_cmd_append(&cmd, "-Iinclude");
      if (do_release)
        nob_cmd_append(&cmd, "-O3");
      if (!cross_win)
        nob_cmd_append(&cmd, "-pthread");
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
    nob_da_append(&objs, strdup(get_obj_path_for(sources.items[i], cross_win)));
  }

  const char *bin_out = BinPath(cross_win);
  bool needs_link =
      any_compiled || !nob_file_exists(bin_out) ||
      nob_needs_rebuild(bin_out, (const char **)objs.items, objs.count) != 0;

  if (needs_link) {
    if (!build_link_game(&objs, cross_win))
      return 1;
  }

  {
    if (!atlasStampOk) {
      if (cross_win) {
        nob_log(
            NOB_ERROR,
            "Atlas stamp missing/stale; build a host binary first (run ./nob)");
        return 1;
      }
      Nob_Cmd bake = {0};
      nob_cmd_append(&bake, bin_host, "--bake-atlas");
      if (!nob_cmd_run(&bake))
        return 1;
      if (!gen_embedded_run())
        return 1;
      Nob_Cmd cc = {0};
      nob_cc(&cc);
      nob_cmd_append(&cc, CC_COMMON_FLAGS);
      if (do_release)
        nob_cmd_append(&cc, "-O3");
      nob_cmd_append(&cc, "-Iinclude", "-pthread", "-c",
                     "build/embedded_data.c", "-o",
                     strdup(get_obj_path_for("build/embedded_data.c", false)));
      if (!nob_cmd_run(&cc))
        return 1;
      if (!build_link_game(&objs, false))
        return 1;
      char stampBuf[32];
      snprintf(stampBuf, sizeof(stampBuf), "%llu\n",
               (unsigned long long)atlasHash);
      if (!nob_write_entire_file("build/atlas_stamp.txt", stampBuf,
                                 strlen(stampBuf)))
        return 1;
    }
  }
  {
    if (!cookStampOk) {
      if (cross_win) {
        nob_log(NOB_ERROR, "Registry cook missing/stale; build a host binary "
                           "first (run ./nob)");
        return 1;
      }
      Nob_Cmd cook = {0};
      nob_cmd_append(&cook, bin_host, "--cook-registries",
                     "build/registry_cook.bin", "build/registry_cook.hash",
                     nob_temp_sprintf("%llx", (unsigned long long)cookHash));
      if (!nob_cmd_run(&cook))
        return 1;
      if (!gen_embedded_run())
        return 1;
      Nob_Cmd cc = {0};
      nob_cc(&cc);
      nob_cmd_append(&cc, CC_COMMON_FLAGS);
      if (do_release)
        nob_cmd_append(&cc, "-O3");
      nob_cmd_append(&cc, "-Iinclude", "-pthread", "-c",
                     "build/embedded_data.c", "-o",
                     strdup(get_obj_path_for("build/embedded_data.c", false)));
      if (!nob_cmd_run(&cc))
        return 1;
      if (!build_link_game(&objs, false))
        return 1;
      char stampBuf[64];
      snprintf(stampBuf, sizeof(stampBuf), "%llx\n",
               (unsigned long long)cookHash);
      if (!nob_write_entire_file("build/registry_cook.stamp", stampBuf,
                                 strlen(stampBuf)))
        return 1;
    }
  }

  if (do_test) {
    const char *game_lib = "build/libgame.a";
    Nob_File_Paths lib_objs = {0};
    for (size_t i = 0; i < objs.count; i++) {
      const char *o = objs.items[i];
      if (strstr(o, "/main.c.o") != NULL || strstr(o, "\\main.c.o") != NULL)
        continue;
      nob_da_append(&lib_objs, o);
    }
    int lib_rebuild = nob_needs_rebuild(game_lib, (const char **)lib_objs.items,
                                        lib_objs.count);
    if (lib_rebuild < 0)
      return 1;
    if (lib_rebuild > 0) {
      if (nob_file_exists(game_lib))
        nob_delete_file(game_lib);
      Nob_Cmd ar = {0};
      nob_cmd_append(&ar, "ar", "rcs", game_lib);
      for (size_t i = 0; i < lib_objs.count; i++)
        nob_cmd_append(&ar, lib_objs.items[i]);
      if (!nob_cmd_run(&ar))
        return 1;
    }
    Nob_File_Paths test_srcs = {0};
    if (!nob_mkdir_if_not_exists("build/tests"))
      return 1;
    Nob_File_Paths children = {0};
    if (nob_read_entire_dir("tests", &children)) {
      for (size_t c = 0; c < children.count; c++) {
        const char *p = children.items[c];
        if (nob_sv_ends_with_cstr(nob_sv_from_cstr(p), ".c"))
          nob_da_append(&test_srcs, strdup(nob_temp_sprintf("tests/%s", p)));
      }
    }
    {
      Nob_File_Paths expanded = {0};
      bool changedRequested = false;
      for (size_t f = 0; f < test_filters.count; f++) {
        if (strcmp(test_filters.items[f], "changed") == 0)
          changedRequested = true;
        else
          nob_da_append(&expanded, test_filters.items[f]);
      }
      if (changedRequested) {
        Nob_File_Paths changedFilters = {0};
        CollectChangedTestFilters(&test_srcs, &changedFilters);
        if (changedFilters.count == 0) {
        } else {
          for (size_t f = 0; f < changedFilters.count; f++)
            nob_da_append(&expanded, changedFilters.items[f]);
        }
      }
      test_filters = expanded;
    }
    if (test_filters.count > 0) {
      for (size_t f = 0; f < test_filters.count; f++) {
        bool matched = false;
        for (size_t i = 0; i < test_srcs.count && !matched; i++)
          matched =
              TestFilterMatches(test_srcs.items[i], test_filters.items[f]);
        if (!matched) {
          nob_log(NOB_ERROR, "Unknown test: %s", test_filters.items[f]);
          return 1;
        }
      }
      Nob_File_Paths filtered = {0};
      for (size_t i = 0; i < test_srcs.count; i++) {
        for (size_t f = 0; f < test_filters.count; f++) {
          if (TestFilterMatches(test_srcs.items[i], test_filters.items[f])) {
            nob_da_append(&filtered, test_srcs.items[i]);
            break;
          }
        }
      }
      test_srcs = filtered;
    }
    Nob_File_Paths test_deps = {0};
    for (size_t h = 0; h < headers.count; h++)
      nob_da_append(&test_deps, headers.items[h]);
    for (size_t j = 0; j < objs.count; j++)
      nob_da_append(&test_deps, objs.items[j]);
    const char *subset_deps[] = {"src/recipes.c",
                                 "src/items.c",
                                 "src/json.c",
                                 "src/energy_tier.c",
                                 "src/stb_ds_impl.c",
                                 "src/strbuf.c",
                                 "tests/stubs/world_blockstate_edit_stub.c"};
    for (size_t s = 0; s < sizeof(subset_deps) / sizeof(subset_deps[0]); s++) {
      if (nob_file_exists(subset_deps[s]))
        nob_da_append(&test_deps, strdup(subset_deps[s]));
    }
#ifdef _WIN32
    const char *test_raylib =
        "C:\\Users\\HP\\scoop\\apps\\raylib-mingw\\current\\lib\\libraylib.a";
#else
    const char *test_raylib = "external/libraylib.a";
#endif
    if (nob_file_exists(test_raylib))
      nob_da_append(&test_deps, strdup(test_raylib));
    Nob_Procs test_procs = {0};
    size_t test_max_procs = nob_nprocs() ? nob_nprocs() : 4;
    for (size_t i = 0; i < test_srcs.count; i++) {
      const char *src = test_srcs.items[i];
      Nob_String_View name = nob_sv_from_cstr(nob_path_name(src));
      name.count -= 2;
      const char *bin =
          nob_temp_sprintf("build/tests/%.*s", (int)name.count, name.data);
      {
        Nob_File_Paths deps = {0};
        for (size_t d = 0; d < test_deps.count; d++)
          nob_da_append(&deps, test_deps.items[d]);
        nob_da_append(&deps, src);
#ifdef _WIN32
        const char *checkBin = nob_temp_sprintf("%s.exe", bin);
#else
        const char *checkBin = bin;
#endif
        int rebuild = nob_needs_rebuild(checkBin, deps.items, deps.count);
        if (rebuild == 0) {
          continue;
        }
        if (rebuild < 0)
          return 1;
      }
      Nob_Cmd cmd = {0};
      nob_cc(&cmd);
      nob_cmd_append(&cmd, CC_COMMON_FLAGS);
      if (do_release)
        nob_cmd_append(&cmd, "-O3");
#ifndef _WIN32
      nob_cmd_append(&cmd, "-pthread");
#endif
      nob_cmd_append(&cmd, "-o", bin, src);
      static const char *subset_tests[] = {"test_recipes.c",
                                           "test_recipes_shaped.c"};
      bool link_game = true;
      for (size_t st = 0; st < NOB_ARRAY_LEN(subset_tests); st++)
        if (strstr(src, subset_tests[st]) != NULL)
          link_game = false;
      if (link_game) {
        nob_cmd_append(&cmd, "-Wl,--whole-archive", "build/libgame.a",
                       "-Wl,--no-whole-archive");
      } else {
        nob_cmd_append(&cmd, "src/recipes.c", "src/json.c", "src/energy_tier.c",
                       "src/stb_ds_impl.c", "src/strbuf.c");
        nob_cmd_append(&cmd, "tests/stubs/world_blockstate_edit_stub.c");
        nob_cmd_append(&cmd, "tests/stubs/item_registry_stub.c");
      }
#ifdef _WIN32
      nob_cmd_append(
          &cmd, "-LC:\\Users\\HP\\scoop\\apps\\raylib-mingw\\current\\lib");
      nob_cmd_append(&cmd, "-lraylib");
      nob_cmd_append(&cmd, "-Wl,--defsym=stat64i32=_stat64i32");
      nob_cmd_append(&cmd, "-lopengl32", "-lgdi32", "-lwinmm", "-lmsvcrt",
                     "-static");
#else
      nob_cmd_append(&cmd, "-Lexternal", "-lraylib");
      nob_cmd_append(&cmd, nob_temp_sprintf("-Wl,-rpath,%s/external",
                                            nob_get_current_dir_temp()));
      nob_cmd_append(&cmd, "-pthread");
#endif
      nob_cmd_append(&cmd, "-lm", "-O3");
      if (!nob_cmd_run(&cmd, .async = &test_procs, .max_procs = test_max_procs))
        return 1;
    }
    if (!nob_procs_wait_and_reset(&test_procs))
      return 1;
    for (size_t i = 0; i < test_srcs.count; i++) {
      const char *src = test_srcs.items[i];
      Nob_String_View name = nob_sv_from_cstr(nob_path_name(src));
      name.count -= 2;
      const char *bin =
          nob_temp_sprintf("build/tests/%.*s", (int)name.count, name.data);
      Nob_Cmd run = {0};
      nob_cmd_append(&run, bin);
      if (!nob_cmd_run(&run, .async = &test_procs, .max_procs = test_max_procs))
        return 1;
    }
    if (!nob_procs_wait_and_reset(&test_procs))
      return 1;
  }

  if (do_release) {
    const char *platform = target_windows ? "windows" : "linux";
    const char *outDir = nob_temp_sprintf("release/%s", platform);
    const char *exeName = target_windows ? "providence.exe" : "providence";
    if (!nob_mkdir_if_not_exists("release"))
      return 1;
    if (!nob_mkdir_if_not_exists(outDir))
      return 1;
    if (!nob_mkdir_if_not_exists(nob_temp_sprintf("%s/core", outDir)))
      return 1;

    if (!nob_copy_file(BinPath(cross_win),
                       nob_temp_sprintf("%s/%s", outDir, exeName)))
      return 1;
    {
      Nob_File_Paths core = {0};
      if (nob_read_entire_dir("core", &core)) {
        for (size_t i = 0; i < core.count; i++) {
          const char *p = core.items[i];
          if (strcmp(p, ".") == 0 || strcmp(p, "..") == 0)
            continue;
          const char *src = nob_temp_sprintf("core/%s", p);
          if (nob_get_file_type(src) != NOB_FILE_REGULAR)
            continue;
          if (!nob_copy_file(src, nob_temp_sprintf("%s/core/%s", outDir, p)))
            return 1;
        }
      }
    }
    if (!copy_dir_recursive("assets", nob_temp_sprintf("%s/assets", outDir)))
      return 1;
    if (nob_file_exists("build/assets.pack")) {
      if (!nob_copy_file("build/assets.pack",
                         nob_temp_sprintf("%s/assets.pack", outDir)))
        return 1;
    }
    if (!target_windows) {
      Nob_File_Paths ex = {0};
      if (nob_read_entire_dir("external", &ex)) {
        for (size_t i = 0; i < ex.count; i++) {
          const char *p = ex.items[i];
          if (strcmp(p, ".") == 0 || strcmp(p, "..") == 0)
            continue;
          if (strstr(p, "libraylib") == NULL)
            continue;
          const char *src = nob_temp_sprintf("external/%s", p);
          if (nob_get_file_type(src) == NOB_FILE_DIRECTORY)
            continue;
          if (!nob_copy_file(src, nob_temp_sprintf("%s/%s", outDir, p)))
            return 1;
        }
      }
    } else {
      if (nob_file_exists("external/raylib.dll")) {
        if (!nob_copy_file("external/raylib.dll",
                           nob_temp_sprintf("%s/raylib.dll", outDir)))
          return 1;
      }
    }
  }

  if (do_dump) {
    Nob_Cmd dump_cmd = {0};
    nob_cmd_append(&dump_cmd, bin_host, "--dump", dump_path);
    for (size_t i = 0; i < dump_args.count; i++)
      nob_cmd_append(&dump_cmd, dump_args.items[i]);
    if (!nob_cmd_run(&dump_cmd)) {
      return 1;
    }
  }

  if (multiblock_dump_name != NULL) {
    if (cross_win) {
      nob_log(NOB_ERROR,
              "Cannot run --dump-multiblock for a Windows target on this host");
      return 1;
    }
    Nob_Cmd mb_cmd = {0};
    nob_cmd_append(&mb_cmd, bin_host, "--dump-multiblock",
                   multiblock_dump_name);
    if (!nob_cmd_run(&mb_cmd))
      return 1;
  }

  if (query_kind != NULL && query_name != NULL) {
    if (cross_win) {
      nob_log(NOB_ERROR,
              "Cannot run --query for a Windows target on this host");
      return 1;
    }
    Nob_Cmd query_cmd = {0};
    nob_cmd_append(&query_cmd, bin_host, "--query", query_kind, query_name);
    if (!nob_cmd_run(&query_cmd))
      return 1;
  }

  if (do_chain) {
    if (cross_win) {
      nob_log(NOB_ERROR,
              "Cannot run --item-chain for a Windows target on this host");
      return 1;
    }
    Nob_Cmd chain_cmd = {0};
    nob_cmd_append(&chain_cmd, bin_host, "--item-chain", chain_name);
    if (chain_direction != NULL)
      nob_cmd_append(&chain_cmd, "--chain-direction", chain_direction);
    if (chain_depth != NULL)
      nob_cmd_append(&chain_cmd, "--chain-depth", chain_depth);
    if (chain_out != NULL)
      nob_cmd_append(&chain_cmd, "--chain-out", chain_out);
    if (!nob_cmd_run(&chain_cmd)) {
      return 1;
    }
  }

  if (do_chain_scan) {
    if (cross_win) {
      nob_log(NOB_ERROR,
              "Cannot run --chain-scan for a Windows target on this host");
      return 1;
    }
    Nob_Cmd scan_cmd = {0};
    nob_cmd_append(&scan_cmd, bin_host, "--chain-scan", chain_scan_depth);
    if (chain_out != NULL)
      nob_cmd_append(&scan_cmd, "--chain-out", chain_out);
    if (!nob_cmd_run(&scan_cmd))
      return 1;
  }

  if (chain_check) {
    if (cross_win) {
      nob_log(NOB_ERROR,
              "Cannot run --check-chain for a Windows target on this host");
      return 1;
    }
    Nob_Cmd check_cmd = {0};
    nob_cmd_append(&check_cmd, bin_host);
    for (size_t i = 0; i < chain_args.count; i++)
      nob_cmd_append(&check_cmd, chain_args.items[i]);
    if (!nob_cmd_run(&check_cmd)) {
      nob_log(NOB_ERROR, "Chain check reported failures");
      return 1;
    }
  } else if (do_check) {
    if (cross_win) {
      nob_log(NOB_ERROR,
              "Cannot run --check for a Windows target on this host");
      return 1;
    }
    Nob_Cmd check_cmd = {0};
    nob_cmd_append(&check_cmd, bin_host, "--check");
    for (size_t i = 0; i < check_filters.count; i++)
      nob_cmd_append(&check_cmd, check_filters.items[i]);
    bool baseline =
        !check_no_baseline &&
        (check_update_baseline || nob_file_exists(DATA_CHECK_BASELINE)) &&
        !CheckFiltersAffectBaseline(&check_filters);
    if (!baseline) {
      if (!nob_cmd_run(&check_cmd)) {
        nob_log(NOB_ERROR, "Data check reported errors");
        return 1;
      }
    } else {
      bool ok = nob_cmd_run(&check_cmd, .stdout_path = DATA_CHECK_OUTPUT);
      Nob_String_Builder output = {0};
      if (!nob_read_entire_file(DATA_CHECK_OUTPUT, &output)) {
        nob_log(NOB_ERROR, "Could not read %s", DATA_CHECK_OUTPUT);
        return 1;
      }
      nob_sb_append_null(&output);
      fwrite(output.items, 1, output.count - 1, stdout);
      fflush(stdout);
      Nob_String_Builder summary = {0};
      CheckExtractSummary(output.items, &summary);
      nob_sb_append_null(&summary);
      if (check_update_baseline) {
        if (!nob_write_entire_file(DATA_CHECK_BASELINE, summary.items,
                                   summary.count - 1)) {
          nob_log(NOB_ERROR, "Could not write %s", DATA_CHECK_BASELINE);
          return 1;
        }
      } else {
        Nob_String_Builder expected = {0};
        if (!nob_read_entire_file(DATA_CHECK_BASELINE, &expected)) {
          nob_log(NOB_ERROR, "Could not read %s", DATA_CHECK_BASELINE);
          return 1;
        }
        nob_sb_append_null(&expected);
        if (expected.count != summary.count ||
            memcmp(expected.items, summary.items, summary.count) != 0) {
          nob_log(NOB_ERROR, "Data check baseline changed");
          fprintf(stderr, "--- baseline ---\n%.*s--- current ---\n%.*s",
                  (int)(expected.count - 1), expected.items,
                  (int)(summary.count - 1), summary.items);
          return 1;
        }
        nob_sb_free(expected);
      }
      nob_sb_free(summary);
      nob_sb_free(output);
      if (!ok) {
        nob_log(NOB_ERROR, "Data check reported errors");
        return 1;
      }
    }
  }

  if (do_find) {
    if (cross_win) {
      nob_log(NOB_ERROR, "Cannot run --find for a Windows target on this host");
      return 1;
    }
    Nob_Cmd find_cmd = {0};
    nob_cmd_append(&find_cmd, bin_host);
    for (size_t i = 0; i < find_args.count; i++)
      nob_cmd_append(&find_cmd, find_args.items[i]);
    if (!nob_cmd_run(&find_cmd))
      return 1;
  }

  if (do_run) {
    if (cross_win) {
      nob_log(NOB_ERROR, "Cannot run for a Windows target on this host");
      return 1;
    }
    Nob_Cmd run_cmd = {0};
    nob_cmd_append(&run_cmd, bin_host);
    if (!nob_cmd_run(&run_cmd)) {
      return 1;
    }
  }

  return 0;
}
