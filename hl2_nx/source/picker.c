#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <switch.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>

#include "config.h"
#include "gyro.h"
#include "jcmouse.h"
#include "menu_video.h"
#include "picker.h"

#define NUM_GAMES 3   /* games with a port install: HL2, EP1, EP2 */
#define NUM_TILES 5   /* menu tiles: the three above, then Portal and TF2 (locked) */
#define BASE_W 1920
#define BASE_H 1080
#define PULSE_PERIOD 2.0f
/* Orange Box layout, in 1920x1080 units */
#define TILE_X0 112.0f
#define TILE_STEP 344.5f
#define TILE_Y 638.0f
#define TILE_W 318.0f
#define TILE_H 367.0f
#define BG_FADE_OUT 0.30f   /* seconds to fade to black when the hovered game changes */
#define BG_FADE_IN 0.40f
#define THUMB_PRELOAD 2.5f  /* start decoding the thumbnail video this long after hovering */
#define THUMB_SHOW 3.0f     /* hover time at which the title image starts to fade out */
#define THUMB_FADE 1.0f     /* seconds the title image takes to fade out */
#define STICK_THRESHOLD 16000
#define STICK_DEADZONE 8000
#define OPTIONS_INDEX NUM_TILES
#ifdef __SWITCH2__
#define NUM_OPTION_ROWS 14
#else
#define NUM_OPTION_ROWS 12
#endif
#define OPT_VISIBLE_ROWS 9

#define OPT_ROW_GYRO          4
#define OPT_ROW_GYRO_INVERT_X 5
#define OPT_ROW_GYRO_INVERT_Y 6
#define OPT_ROW_GYRO_SENS_X   7
#define OPT_ROW_GYRO_SENS_Y   8
#define OPT_ROW_GYRO_SPACE    9
#define OPT_ROW_GYRO_TIGHTEN  10
#define OPT_ROW_GYRO_ACCEL    11
#define OPT_ROW_JOYCON_MOUSE  12
#define OPT_ROW_STICK_CURSOR  13

#define GYRO_SENS_MIN  10
#define GYRO_SENS_MAX  1000
#define GYRO_SENS_STEP 25
#define MAX_LANG_OPTIONS 32
#define LANG_VISIBLE_ROWS 9

typedef enum {
  PICKER_MAIN,
  PICKER_OPTIONS,
  PICKER_LANGUAGE
} PickerView;

typedef struct {
  int playable;
  const char *status;
  const char *detail;
} GameInstall;

typedef struct {
  const char *label;
  const char *value;
} LanguageOption;

typedef struct {
  char c;
  unsigned char rows[7];
} Glyph;

static const char *const game_dirs[NUM_GAMES] = { "hl2", "episodic", "ep2" };
static const char *const tile_title_files[NUM_TILES] = {
  "menu/hl2-title.png", "menu/hl2e1-title.png", "menu/hl2e2-title.png",
  "menu/portal-title.png", "menu/tf2-title.png",
};
static const char *const tile_label_files[NUM_TILES] = {
  "menu/label_hl2.png", "menu/label_ep1.png", "menu/label_ep2.png",
  "menu/label_portal.png", "menu/label_tf2.png",
};
static const char *const bg_video_files[NUM_TILES] = {
  "menu/background_hl2.wmv", "menu/background_episodic.wmv", "menu/background_ep2.wmv",
  "menu/background_portal.wmv", "menu/background_tf.wmv",
};
static const char *const thumb_video_files[NUM_TILES] = {
  "menu/thumb_hl2.wmv", "menu/thumb_episodic.wmv", "menu/thumb_ep2.wmv",
  "menu/thumb_portal.wmv", "menu/thumb_tf.wmv",
};
static const char *const tile_fallback_names[NUM_TILES] = {
  "HALF-LIFE 2", "HL2 EPISODE ONE", "HL2 EPISODE TWO", "PORTAL", "TEAM FORTRESS 2",
};

static const LanguageOption language_options[] = {
  { "ENGLISH", "english" },
  { "GERMAN", "german" },
  { "FRENCH", "french" },
  { "ITALIAN", "italian" },
  { "KOREAN", "koreana" },
  { "SPANISH", "spanish" },
  { "S CHINESE", "schinese" },
  { "T CHINESE", "tchinese" },
  { "RUSSIAN", "russian" },
  { "THAI", "thai" },
  { "JAPANESE", "japanese" },
  { "PORTUGUESE", "portuguese" },
  { "POLISH", "polish" },
  { "DANISH", "danish" },
  { "DUTCH", "dutch" },
  { "FINNISH", "finnish" },
  { "NORWEGIAN", "norwegian" },
  { "SWEDISH", "swedish" },
  { "ROMANIAN", "romanian" },
  { "TURKISH", "turkish" },
  { "HUNGARIAN", "hungarian" },
  { "CZECH", "czech" },
  { "BRAZILIAN", "brazilian" },
  { "BULGARIAN", "bulgarian" },
  { "GREEK", "greek" },
  { "UKRAINIAN", "ukrainian" },
};

static const Glyph glyphs[] = {
  { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
  { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
  { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
  { 'D', { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E } },
  { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
  { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
  { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } },
  { 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
  { 'I', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1F } },
  { 'J', { 0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E } },
  { 'K', { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 } },
  { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
  { 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } },
  { 'N', { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 } },
  { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
  { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
  { 'Q', { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D } },
  { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
  { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
  { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
  { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
  { 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 } },
  { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11 } },
  { 'X', { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 } },
  { 'Y', { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 } },
  { 'Z', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F } },
  { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
  { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
  { '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } },
  { '3', { 0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E } },
  { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
  { '5', { 0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E } },
  { '6', { 0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
  { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
  { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
  { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E } },
  { '-', { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } },
  { '_', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F } },
  { '/', { 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10 } },
  { '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C } },
  { ':', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 } },
  { '+', { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 } },
};

static int file_exists(const char *path) {
  struct stat st;
  return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static int lang_equal(const char *a, const char *b) {
  while (*a && *b) {
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
      return 0;
    a++;
    b++;
  }
  return *a == *b;
}

static int language_index_for_value(const char *value) {
  for (unsigned i = 0; i < sizeof(language_options) / sizeof(*language_options); i++) {
    if (lang_equal(value, language_options[i].value))
      return (int)i;
  }
  return 0;
}

static int language_file_exists(const char *dir, const char *stem, const char *lang) {
  char path[256];
  snprintf(path, sizeof(path), "%s/resource/%s_%s.txt", dir, stem, lang);
  return file_exists(path);
}

static int language_available(const char *lang) {
  if (!strcmp(lang, "english"))
    return 1;

  return language_file_exists("hl2", "valve", lang) ||
         language_file_exists("hl2", "gameui", lang) ||
         language_file_exists("hl2", "replay", lang) ||
         language_file_exists("hl2", "closecaption", lang) ||
         language_file_exists("episodic", "episodic", lang) ||
         language_file_exists("episodic", "gameui", lang) ||
         language_file_exists("episodic", "closecaption", lang) ||
         language_file_exists("ep2", "ep2", lang) ||
         language_file_exists("ep2", "gameui", lang) ||
         language_file_exists("ep2", "closecaption", lang) ||
         language_file_exists("platform", "gameui", lang) ||
         language_file_exists("platform", "valve", lang) ||
         language_file_exists("platform", "vgui", lang);
}

static void build_language_list(int *langs, int *count) {
  int current = language_index_for_value(config.lang);
  *count = 0;

  for (unsigned i = 0; i < sizeof(language_options) / sizeof(*language_options); i++) {
    if ((int)i == current || language_available(language_options[i].value)) {
      if (*count < MAX_LANG_OPTIONS)
        langs[(*count)++] = (int)i;
    }
  }
}

static int selected_language_row(const int *langs, int count) {
  int current = language_index_for_value(config.lang);
  for (int i = 0; i < count; i++) {
    if (langs[i] == current)
      return i;
  }
  return 0;
}

static int file_contains_text(const char *path, const char *needle) {
  unsigned char buf[8192];
  size_t needle_len = strlen(needle);
  size_t keep = 0;
  FILE *f;

  if (needle_len == 0 || needle_len >= sizeof(buf))
    return 0;

  f = fopen(path, "rb");
  if (!f)
    return 0;

  for (;;) {
    size_t got = fread(buf + keep, 1, sizeof(buf) - keep, f);
    size_t total = keep + got;

    if (total >= needle_len) {
      for (size_t i = 0; i <= total - needle_len; i++) {
        if (!memcmp(buf + i, needle, needle_len)) {
          fclose(f);
          return 1;
        }
      }
    }

    if (got == 0)
      break;

    keep = total < needle_len - 1 ? total : needle_len - 1;
    memmove(buf, buf + total - keep, keep);
  }

  fclose(f);
  return 0;
}

static int has_episodic_libs(void) {
  return file_exists("lib/episodic/libclient.so") &&
         file_contains_text("lib/episodic/libserver.so", "sk_zombie_soldier_health");
}

static long file_size(const char *path) {
  struct stat st;
  if (stat(path, &st) < 0 || !S_ISREG(st.st_mode))
    return -1;
  return (long)st.st_size;
}

static int has_size(const char *path, long expected) {
  long size = file_size(path);
  return size == expected;
}

static uint16_t read_le16(const unsigned char *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_le32(const unsigned char *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static const unsigned char *skip_vpk_string(const unsigned char *p,
                                            const unsigned char *end,
                                            int *empty) {
  const unsigned char *start = p;
  while (p < end && *p)
    p++;
  if (p >= end)
    return NULL;
  *empty = p == start;
  return p + 1;
}

static int vpk_archives_complete(const char *dir_path) {
  unsigned char header[28];
  unsigned char *tree = NULL;
  FILE *f = fopen(dir_path, "rb");
  int complete = 0;
  uint16_t max_archive = 0;
  int saw_archive = 0;
  uint32_t required_size[1025] = { 0 };

  if (!f)
    return 0;

  if (fread(header, 1, sizeof(header), f) < 12)
    goto out;

  uint32_t signature = read_le32(header);
  uint32_t version = read_le32(header + 4);
  uint32_t tree_size = read_le32(header + 8);
  long tree_offset = version == 1 ? 12 : 28;

  if (signature != 0x55aa1234 || (version != 1 && version != 2) ||
      tree_size == 0 || tree_size > 8 * 1024 * 1024)
    goto out;

  tree = malloc(tree_size);
  if (!tree)
    goto out;

  if (fseek(f, tree_offset, SEEK_SET) != 0 ||
      fread(tree, 1, tree_size, f) != tree_size)
    goto out;

  const unsigned char *p = tree;
  const unsigned char *end = tree + tree_size;

  for (;;) {
    int empty = 0;
    p = skip_vpk_string(p, end, &empty);
    if (!p)
      goto out;
    if (empty)
      break;

    for (;;) {
      p = skip_vpk_string(p, end, &empty);
      if (!p)
        goto out;
      if (empty)
        break;

      for (;;) {
        p = skip_vpk_string(p, end, &empty);
        if (!p)
          goto out;
        if (empty)
          break;

        if (end - p < 18)
          goto out;

        p += 4;
        uint16_t preload = read_le16(p);
        p += 2;
        uint16_t archive = read_le16(p);
        p += 2;
        uint32_t entry_offset = read_le32(p);
        p += 4;
        uint32_t entry_length = read_le32(p);
        p += 4;
        uint16_t terminator = read_le16(p);
        p += 2;

        if (terminator != 0xffff || end - p < preload)
          goto out;

        if (archive != 0x7fff) {
          if (archive > 1024)
            goto out;
          if (!saw_archive || archive > max_archive)
            max_archive = archive;
          saw_archive = 1;

          if (entry_offset > UINT32_MAX - entry_length)
            goto out;
          uint32_t entry_end = entry_offset + entry_length;
          if (entry_end > required_size[archive])
            required_size[archive] = entry_end;
        }

        p += preload;
      }
    }
  }

  complete = 1;
  if (saw_archive) {
    char prefix[256];
    char archive_path[272];
    snprintf(prefix, sizeof(prefix), "%s", dir_path);
    char *suffix = strstr(prefix, "_dir.vpk");
    if (!suffix)
      goto out;
    *suffix = '\0';

    for (uint16_t i = 0; i <= max_archive; i++) {
      snprintf(archive_path, sizeof(archive_path), "%s_%03u.vpk", prefix, i);
      if (file_size(archive_path) < (long)required_size[i]) {
        complete = 0;
        break;
      }
    }
  }

out:
  free(tree);
  fclose(f);
  return complete;
}

static int missing_any(const char *const *paths, int count) {
  for (int i = 0; i < count; i++) {
    if (!file_exists(paths[i]))
      return 1;
  }
  return 0;
}

static int read_patch_version(void) {
  char line[128];
  FILE *f = fopen("hl2/steam.inf", "r");
  if (!f)
    return -1;

  while (fgets(line, sizeof(line), f)) {
    int version = -1;
    if (sscanf(line, "PatchVersion=%d", &version) == 1) {
      fclose(f);
      return version;
    }
  }

  fclose(f);
  return -1;
}

static void scan_installs(GameInstall install[NUM_GAMES]) {
  const long hl2_pak_dir_bad_size = 7514;
  const long hl2_textures_dir_bad_size = 224277;
  const long hl2_sound_misc_dir_bad_size = 127659;
  const long hl2_misc_dir_bad_size = 718054;
  const long platform_misc_dir_bad_size = 15065;
  const long ep1_pak_dir_anniversary_size = 237254;
  const long ep2_pak_dir_anniversary_size = 474399;
  static const char *const port_files[] = {
    "lib/liblauncher.so",
    "lib/libengine.so",
    "lib/libclient.so",
    "lib/libserver.so",
    "lib/libtogl.so",
    "assets/extras_dir.vpk",
    "files/dejavusans.ttf",
  };
  static const char *const hl2_files[] = {
    "hl2/gameinfo.txt",
    "hl2/steam.inf",
    "hl2/hl2_pak_dir.vpk",
    "hl2/hl2_textures_dir.vpk",
    "hl2/hl2_sound_misc_dir.vpk",
    "hl2/hl2_misc_dir.vpk",
    "platform/platform_misc_dir.vpk",
  };
  static const char *const ep1_files[] = {
    "episodic/gameinfo.txt",
    "episodic/ep1_pak_dir.vpk",
  };
  static const char *const ep2_files[] = {
    "ep2/gameinfo.txt",
    "ep2/ep2_pak_dir.vpk",
  };
  int episodic_libs = 0;

  for (int i = 0; i < NUM_GAMES; i++) {
    install[i].playable = 0;
    install[i].status = "NOT INSTALLED";
    install[i].detail = "MISSING DATA";
  }

  if (missing_any(port_files, sizeof(port_files) / sizeof(*port_files))) {
    for (int i = 0; i < NUM_GAMES; i++) {
      install[i].status = "PORT FILES MISSING";
      install[i].detail = "CHECK LIB ASSETS FILES";
    }
    return;
  }

  if (missing_any(hl2_files, sizeof(hl2_files) / sizeof(*hl2_files))) {
    install[0].detail = "COPY HL2 DATA";
    install[1].status = "HL2 REQUIRED";
    install[1].detail = "COPY HL2 DATA FIRST";
    install[2].status = "HL2 REQUIRED";
    install[2].detail = "COPY HL2 DATA FIRST";
    return;
  }

  if (read_patch_version() >= 9352380 ||
      has_size("hl2/hl2_pak_dir.vpk", hl2_pak_dir_bad_size) ||
      has_size("hl2/hl2_textures_dir.vpk", hl2_textures_dir_bad_size) ||
      has_size("hl2/hl2_sound_misc_dir.vpk", hl2_sound_misc_dir_bad_size) ||
      has_size("hl2/hl2_misc_dir.vpk", hl2_misc_dir_bad_size) ||
      has_size("platform/platform_misc_dir.vpk", platform_misc_dir_bad_size)) {
    install[0].status = "WRONG VERSION";
    install[0].detail = "USE STEAM_LEGACY OR ANDROID";
    install[1].status = "HL2 WRONG VERSION";
    install[1].detail = "FIX HL2 DATA FIRST";
    install[2].status = "HL2 WRONG VERSION";
    install[2].detail = "FIX HL2 DATA FIRST";
    return;
  }

  if (!vpk_archives_complete("hl2/hl2_pak_dir.vpk") ||
      !vpk_archives_complete("hl2/hl2_textures_dir.vpk") ||
      !vpk_archives_complete("hl2/hl2_sound_misc_dir.vpk") ||
      !vpk_archives_complete("hl2/hl2_misc_dir.vpk") ||
      !vpk_archives_complete("platform/platform_misc_dir.vpk")) {
    install[0].status = "INCOMPLETE DATA";
    install[0].detail = "COPY ALL VPK PARTS";
    install[1].status = "HL2 INCOMPLETE";
    install[1].detail = "FIX HL2 DATA FIRST";
    install[2].status = "HL2 INCOMPLETE";
    install[2].detail = "FIX HL2 DATA FIRST";
    return;
  }

  install[0].playable = 1;
  install[0].status = "";
  install[0].detail = "";
  episodic_libs = has_episodic_libs();

  if (!missing_any(ep1_files, sizeof(ep1_files) / sizeof(*ep1_files))) {
    int anniversary = has_size("episodic/ep1_pak_dir.vpk", ep1_pak_dir_anniversary_size);
    if (!episodic_libs) {
      install[1].status = "PORT FILES WRONG";
      install[1].detail = "NEED EPISODIC DLLS";
    } else if (!vpk_archives_complete("episodic/ep1_pak_dir.vpk")) {
      install[1].status = "INCOMPLETE DATA";
      install[1].detail = "COPY ALL EP1 VPK PARTS";
    } else {
      install[1].playable = 1;
      install[1].status = anniversary ? "20TH ANNIV" : "";
      install[1].detail = anniversary ? "WARNING 20TH ANNIVERSARY DATA" : "";
    }
  } else {
    install[1].detail = "COPY EPISODIC DATA";
  }

  if (!missing_any(ep2_files, sizeof(ep2_files) / sizeof(*ep2_files))) {
    int anniversary = has_size("ep2/ep2_pak_dir.vpk", ep2_pak_dir_anniversary_size);
    if (!episodic_libs) {
      install[2].status = "PORT FILES WRONG";
      install[2].detail = "NEED EPISODIC DLLS";
    } else if (!vpk_archives_complete("ep2/ep2_pak_dir.vpk")) {
      install[2].status = "INCOMPLETE DATA";
      install[2].detail = "COPY ALL EP2 VPK PARTS";
    } else if (!install[1].playable) {
      install[2].status = "EP1 REQUIRED";
      install[2].detail = "FIX EPISODIC DATA";
    } else {
      install[2].playable = 1;
      install[2].status = anniversary ? "20TH ANNIV" : "";
      install[2].detail = anniversary ? "WARNING 20TH ANNIVERSARY DATA" : "";
    }
  } else {
    install[2].detail = "COPY EP2 DATA";
  }
}

static int selected_from_config(void) {
  for (int i = 0; i < NUM_GAMES; i++) {
    if (!strcmp(config.gamedir, game_dirs[i]))
      return i;
  }
  return 0;
}

static int move_selection(int selected, int dir) {
  if (dir > 0) {
    if (selected == OPTIONS_INDEX)
      return 0;
    if (selected == NUM_TILES - 1)
      return OPTIONS_INDEX;
    return selected + 1;
  }

  if (selected == OPTIONS_INDEX)
    return NUM_TILES - 1;
  if (selected == 0)
    return NUM_TILES - 1;
  return selected - 1;
}

static float ui_scale(int w, int h) {
  float sx = (float)w / (float)BASE_W;
  float sy = (float)h / (float)BASE_H;
  return sx < sy ? sx : sy;
}

// A rectangle given in 1920x1080 layout units, scaled and centred on the screen.
static SDL_Rect layout_rect(float x, float y, float w, float h, int sw, int sh) {
  float s = ui_scale(sw, sh);
  float ox = ((float)sw - (float)BASE_W * s) * 0.5f;
  float oy = ((float)sh - (float)BASE_H * s) * 0.5f;
  SDL_Rect r = {
    (int)(ox + x * s + 0.5f), (int)(oy + y * s + 0.5f),
    (int)(w * s + 0.5f), (int)(h * s + 0.5f)
  };
  return r;
}

static SDL_Rect base_rect(int i, int w, int h) {
  return layout_rect(TILE_X0 + (float)i * TILE_STEP, TILE_Y, TILE_W, TILE_H, w, h);
}

// A rectangle relative to tile i's top-left corner, in layout units.
static SDL_Rect tile_part(int i, float x, float y, float pw, float ph, int sw, int sh) {
  return layout_rect(TILE_X0 + (float)i * TILE_STEP + x, TILE_Y + y, pw, ph, sw, sh);
}

static SDL_Texture *load_texture(SDL_Renderer *ren, const char *path) {
  SDL_Surface *surf = IMG_Load(path);
  if (!surf)
    return NULL;
  SDL_Texture *t = SDL_CreateTextureFromSurface(ren, surf);
  SDL_FreeSurface(surf);
  if (t)
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
  return t;
}

static const unsigned char *glyph_rows(char c) {
  static const unsigned char blank[7] = { 0 };
  c = (char)toupper((unsigned char)c);
  for (unsigned i = 0; i < sizeof(glyphs) / sizeof(*glyphs); i++) {
    if (glyphs[i].c == c)
      return glyphs[i].rows;
  }
  return blank;
}

static int text_width(const char *text, int scale) {
  int len = (int)strlen(text);
  return len > 0 ? (len * 6 - 1) * scale : 0;
}

static void draw_text(SDL_Renderer *ren, int x, int y, int scale, const char *text,
                      unsigned char cr, unsigned char cg, unsigned char cb, unsigned char ca) {
  SDL_SetRenderDrawColor(ren, cr, cg, cb, ca);
  for (const char *p = text; *p; p++, x += 6 * scale) {
    const unsigned char *rows = glyph_rows(*p);
    for (int ry = 0; ry < 7; ry++) {
      for (int rx = 0; rx < 5; rx++) {
        if (rows[ry] & (1 << (4 - rx))) {
          SDL_Rect px = { x + rx * scale, y + ry * scale, scale, scale };
          SDL_RenderFillRect(ren, &px);
        }
      }
    }
  }
}

static void draw_centered_text(SDL_Renderer *ren, int cx, int y, int scale, const char *text,
                               unsigned char cr, unsigned char cg, unsigned char cb, unsigned char ca) {
  draw_text(ren, cx - text_width(text, scale) / 2, y, scale, text, cr, cg, cb, ca);
}

static void draw_outline(SDL_Renderer *ren, const SDL_Rect *r, int thick,
                         unsigned char cr, unsigned char cg, unsigned char cb, unsigned char ca) {
  SDL_SetRenderDrawColor(ren, cr, cg, cb, ca);
  for (int i = 0; i < thick; i++) {
    SDL_Rect o = { r->x - i, r->y - i, r->w + i * 2, r->h + i * 2 };
    SDL_RenderDrawRect(ren, &o);
  }
}

static int rect_contains(const SDL_Rect *r, int x, int y) {
  return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

static SDL_Rect options_button_rect(int w, int h) {
  float s = ui_scale(w, h);
  int bw = (int)(230.0f * s + 0.5f);
  int bh = (int)(56.0f * s + 0.5f);
  int margin = (int)(38.0f * s + 0.5f);
  if (bw < 156) bw = 156;
  if (bh < 38) bh = 38;
  if (margin < 24) margin = 24;
  SDL_Rect r = { w - bw - margin, margin, bw, bh };
  return r;
}

static SDL_Rect centered_panel_rect(int w, int h, float bw, float bh) {
  float s = ui_scale(w, h);
  int pw = (int)(bw * s + 0.5f);
  int ph = (int)(bh * s + 0.5f);
  if (pw > w - 80) pw = w - 80;
  if (ph > h - 80) ph = h - 80;
  if (pw < 560) pw = 560;
  if (ph < 360) ph = 360;
  SDL_Rect r = { (w - pw) / 2, (h - ph) / 2, pw, ph };
  return r;
}

static void draw_options_button(SDL_Renderer *ren, int w, int h, int active) {
  float s = ui_scale(w, h);
  int scale = s < 0.75f ? 2 : 3;
  SDL_Rect r = options_button_rect(w, h);

  SDL_SetRenderDrawColor(ren, 20, 20, 28, 220);
  SDL_RenderFillRect(ren, &r);
  draw_outline(ren, &r, active ? 4 : 2,
               active ? 255 : 120, active ? 170 : 120, active ? 0 : 125, 235);
  draw_centered_text(ren, r.x + r.w / 2, r.y + (r.h - 7 * scale) / 2,
                     scale, "OPTIONS", 235, 235, 220, 255);
}

static const char *option_label(int row) {
  static const char *const labels[NUM_OPTION_ROWS] = {
    "LANGUAGE",
    "GAMEPAD",
    "TOUCH HUD",
    "CONSOLE",
    "GYRO",
    "GYRO INVERT X",
    "GYRO INVERT Y",
    "GYRO SENS X",
    "GYRO SENS Y",
    "GYRO SPACE",
    "GYRO TIGHTEN",
    "GYRO ACCEL",
#ifdef __SWITCH2__
    "JOY-CON MOUSE",
    "MENU STICK CURSOR",
#endif
  };
  return labels[row];
}

static int option_enabled(int row) {
  switch (row) {
  case 1: return config.gamepad;
  case 2: return config.touch_hud;
  case 3: return config.console;
  case OPT_ROW_GYRO: return config.gyro_enabled;
  case OPT_ROW_GYRO_INVERT_X: return config.gyro_invert_x;
  case OPT_ROW_GYRO_INVERT_Y: return config.gyro_invert_y;
  case OPT_ROW_GYRO_TIGHTEN: return config.gyro_tighten;
  case OPT_ROW_GYRO_ACCEL: return config.gyro_accel;
  case OPT_ROW_JOYCON_MOUSE: return config.joycon_mouse;
  case OPT_ROW_STICK_CURSOR: return config.stick_cursor;
  default: return 0;
  }
}

static void toggle_option(int row) {
  switch (row) {
  case 1: config.gamepad = !config.gamepad; break;
  case 2: config.touch_hud = !config.touch_hud; break;
  case 3: config.console = !config.console; break;
  case OPT_ROW_GYRO: config.gyro_enabled = !config.gyro_enabled; break;
  case OPT_ROW_GYRO_INVERT_X: config.gyro_invert_x = !config.gyro_invert_x; break;
  case OPT_ROW_GYRO_INVERT_Y: config.gyro_invert_y = !config.gyro_invert_y; break;
  case OPT_ROW_GYRO_TIGHTEN: config.gyro_tighten = !config.gyro_tighten; break;
  case OPT_ROW_GYRO_ACCEL: config.gyro_accel = !config.gyro_accel; break;
  case OPT_ROW_JOYCON_MOUSE: config.joycon_mouse = !config.joycon_mouse; break;
  case OPT_ROW_STICK_CURSOR: config.stick_cursor = !config.stick_cursor; break;
  default: return;
  }
  write_config(CONFIG_NAME);
}

static void step_sensitivity(int *field, int dir) {
  int v = *field + dir * GYRO_SENS_STEP;
  if (v < GYRO_SENS_MIN) v = GYRO_SENS_MIN;
  if (v > GYRO_SENS_MAX) v = GYRO_SENS_MAX;
  *field = v;
  write_config(CONFIG_NAME);
}

static const char *gyro_space_name(int sp) {
  switch (sp) {
  case GYRO_SPACE_WORLD:  return "WORLD";
  case GYRO_SPACE_PLAYER: return "PLAYER";
  default:                return "LOCAL";
  }
}

static void cycle_gyro_space(int dir) {
  config.gyro_space = (config.gyro_space + dir + GYRO_SPACE_COUNT) % GYRO_SPACE_COUNT;
  write_config(CONFIG_NAME);
}

/* Recommended-value hint shown in the options footer for the selected row. */
static const char *option_reco(int row) {
  switch (row) {
  case OPT_ROW_GYRO:         return "recommended: ON";
  case OPT_ROW_GYRO_INVERT_X: return "recommended: OFF";
  case OPT_ROW_GYRO_INVERT_Y: return "recommended: OFF";
  case OPT_ROW_GYRO_SENS_X:  return "recommended: ~200%";
  case OPT_ROW_GYRO_SENS_Y:  return "recommended: ~150%";
  case OPT_ROW_GYRO_SPACE:   return "recommended: PLAYER";
  case OPT_ROW_GYRO_TIGHTEN: return "recommended: ON";
  case OPT_ROW_GYRO_ACCEL:   return "recommended: OFF";
  case OPT_ROW_JOYCON_MOUSE: return "a Joy-Con on a surface or a USB mouse";
  case OPT_ROW_STICK_CURSOR: return "left stick + A in the game menus";
  default:                   return NULL;
  }
}

/* Scroll offset that keeps the selected row inside the visible window. */
static int option_scroll_for(int selected) {
  int max_scroll = NUM_OPTION_ROWS - OPT_VISIBLE_ROWS;
  int scroll = 0;
  if (max_scroll < 0) max_scroll = 0;
  if (selected >= OPT_VISIBLE_ROWS)
    scroll = selected - OPT_VISIBLE_ROWS + 1;
  if (scroll > max_scroll) scroll = max_scroll;
  if (scroll < 0) scroll = 0;
  return scroll;
}

static void set_language_from_row(const int *langs, int row) {
  snprintf(config.lang, sizeof(config.lang), "%s", language_options[langs[row]].value);
  write_config(CONFIG_NAME);
}

static void cycle_language(const int *langs, int count, int dir) {
  int row;
  if (count <= 0)
    return;
  row = selected_language_row(langs, count);
  row = (row + dir + count) % count;
  set_language_from_row(langs, row);
}

static void draw_toggle_box(SDL_Renderer *ren, const SDL_Rect *box, int enabled) {
  SDL_SetRenderDrawColor(ren, 14, 14, 18, 240);
  SDL_RenderFillRect(ren, box);
  draw_outline(ren, box, 2, 210, 210, 205, 230);
  if (enabled) {
    SDL_Rect fill = { box->x + box->w / 4, box->y + box->h / 4,
                      box->w / 2, box->h / 2 };
    SDL_SetRenderDrawColor(ren, 255, 170, 0, 255);
    SDL_RenderFillRect(ren, &fill);
  }
}

static SDL_Rect option_row_rect(const SDL_Rect *panel, int row, int w, int h) {
  float s = ui_scale(w, h);
  int row_h = (int)(74.0f * s + 0.5f);
  int gap_x = (int)(40.0f * s + 0.5f);
  int top = panel->y + (int)(128.0f * s + 0.5f);
  if (row_h < 48) row_h = 48;
  if (gap_x < 24) gap_x = 24;
  SDL_Rect r = { panel->x + gap_x, top + row * row_h,
                 panel->w - gap_x * 2, row_h - 8 };
  return r;
}

static void draw_options_menu(SDL_Renderer *ren, int w, int h, int selected,
                              const int *langs, int lang_count) {
  float s = ui_scale(w, h);
  int scale = s < 0.75f ? 2 : 3;
  int box = (int)(30.0f * s + 0.5f);
  SDL_Rect full = { 0, 0, w, h };
  SDL_Rect panel = centered_panel_rect(w, h, 920.0f, 900.0f);

  if (box < 22) box = 22;

  SDL_SetRenderDrawColor(ren, 0, 0, 0, 150);
  SDL_RenderFillRect(ren, &full);
  SDL_SetRenderDrawColor(ren, 14, 14, 20, 245);
  SDL_RenderFillRect(ren, &panel);
  draw_outline(ren, &panel, 3, 255, 170, 0, 235);
  draw_centered_text(ren, panel.x + panel.w / 2,
                     panel.y + (int)(42.0f * s + 0.5f),
                     scale + 1, "OPTIONS", 255, 205, 80, 255);

  const int scroll = option_scroll_for(selected);

  for (int vr = 0; vr < OPT_VISIBLE_ROWS; vr++) {
    int i = scroll + vr;
    if (i >= NUM_OPTION_ROWS)
      break;

    SDL_Rect row = option_row_rect(&panel, vr, w, h);
    int active = i == selected;

    if (active) {
      SDL_SetRenderDrawColor(ren, 52, 38, 22, 220);
      SDL_RenderFillRect(ren, &row);
      draw_outline(ren, &row, 2, 255, 170, 0, 235);
    }

    draw_text(ren, row.x + (int)(24.0f * s + 0.5f),
              row.y + (row.h - 7 * scale) / 2,
              scale, option_label(i), 230, 230, 220, 255);

    /* value-box rows (language, sensitivities, gyro space) vs toggle rows */
    const char *value = NULL;
    char valbuf[16];
    if (i == 0) {
      int lang_row = selected_language_row(langs, lang_count);
      value = language_options[langs[lang_row]].label;
    } else if (i == OPT_ROW_GYRO_SENS_X) {
      snprintf(valbuf, sizeof(valbuf), "%d%%", config.gyro_sensitivity_x);
      value = valbuf;
    } else if (i == OPT_ROW_GYRO_SENS_Y) {
      snprintf(valbuf, sizeof(valbuf), "%d%%", config.gyro_sensitivity_y);
      value = valbuf;
    } else if (i == OPT_ROW_GYRO_SPACE) {
      value = gyro_space_name(config.gyro_space);
    }

    if (value) {
      int value_w = text_width(value, scale) + (int)(42.0f * s + 0.5f);
      SDL_Rect vbox = { row.x + row.w - value_w - (int)(24.0f * s + 0.5f),
                        row.y + (row.h - box) / 2, value_w, box };
      SDL_SetRenderDrawColor(ren, 20, 20, 28, 230);
      SDL_RenderFillRect(ren, &vbox);
      draw_outline(ren, &vbox, 2, 180, 180, 175, 220);
      draw_centered_text(ren, vbox.x + vbox.w / 2,
                         vbox.y + (vbox.h - 7 * scale) / 2,
                         scale, value, 235, 235, 225, 255);
    } else {
      int enabled = option_enabled(i);
      SDL_Rect cb = { row.x + row.w - box - (int)(96.0f * s + 0.5f),
                      row.y + (row.h - box) / 2, box, box };
      draw_toggle_box(ren, &cb, enabled);
      draw_text(ren, cb.x + cb.w + (int)(18.0f * s + 0.5f),
                row.y + (row.h - 7 * scale) / 2,
                scale, enabled ? "ON" : "OFF",
                enabled ? 255 : 150, enabled ? 205 : 150, enabled ? 80 : 155, 255);
    }
  }

  /* contextual recommended-value hint at the panel bottom */
  const char *reco = option_reco(selected);
  if (reco)
    draw_centered_text(ren, panel.x + panel.w / 2,
                       panel.y + panel.h - (int)(46.0f * s + 0.5f),
                       scale, reco, 150, 200, 255, 255);
}

static void keep_language_visible(int selected, int *scroll, int count) {
  int max_scroll = count > LANG_VISIBLE_ROWS ? count - LANG_VISIBLE_ROWS : 0;
  if (selected < *scroll)
    *scroll = selected;
  if (selected >= *scroll + LANG_VISIBLE_ROWS)
    *scroll = selected - LANG_VISIBLE_ROWS + 1;
  if (*scroll > max_scroll)
    *scroll = max_scroll;
  if (*scroll < 0)
    *scroll = 0;
}

static void refresh_language_state(int *langs, int *count, int *selected, int *scroll) {
  build_language_list(langs, count);
  *selected = selected_language_row(langs, *count);
  keep_language_visible(*selected, scroll, *count);
}

/* Left/right adjust for the options view: language cycles, the sensitivity row
 * steps, everything else toggles. Centralizes the per-key handling. */
static void options_adjust(int row, int dir,
                           int *langs, int *lang_count,
                           int *lang_selected, int *lang_scroll) {
  if (row == 0) {
    cycle_language(langs, *lang_count, dir);
    refresh_language_state(langs, lang_count, lang_selected, lang_scroll);
  } else if (row == OPT_ROW_GYRO_SENS_X) {
    step_sensitivity(&config.gyro_sensitivity_x, dir);
  } else if (row == OPT_ROW_GYRO_SENS_Y) {
    step_sensitivity(&config.gyro_sensitivity_y, dir);
  } else if (row == OPT_ROW_GYRO_SPACE) {
    cycle_gyro_space(dir);
  } else {
    toggle_option(row);
  }
}

static SDL_Rect language_row_rect(const SDL_Rect *panel, int visible_row, int w, int h) {
  float s = ui_scale(w, h);
  int row_h = (int)(58.0f * s + 0.5f);
  int gap_x = (int)(42.0f * s + 0.5f);
  int top = panel->y + (int)(116.0f * s + 0.5f);
  if (row_h < 42) row_h = 42;
  if (gap_x < 24) gap_x = 24;
  SDL_Rect r = { panel->x + gap_x, top + visible_row * row_h,
                 panel->w - gap_x * 2, row_h - 6 };
  return r;
}

static void draw_language_menu(SDL_Renderer *ren, int w, int h, int selected,
                               int scroll, const int *langs, int lang_count) {
  float s = ui_scale(w, h);
  int scale = s < 0.75f ? 2 : 3;
  int box = (int)(26.0f * s + 0.5f);
  SDL_Rect full = { 0, 0, w, h };
  SDL_Rect panel = centered_panel_rect(w, h, 820.0f, 820.0f);
  int current = selected_language_row(langs, lang_count);
  int visible = lang_count < LANG_VISIBLE_ROWS ? lang_count : LANG_VISIBLE_ROWS;

  if (box < 20) box = 20;

  SDL_SetRenderDrawColor(ren, 0, 0, 0, 165);
  SDL_RenderFillRect(ren, &full);
  SDL_SetRenderDrawColor(ren, 14, 14, 20, 248);
  SDL_RenderFillRect(ren, &panel);
  draw_outline(ren, &panel, 3, 255, 170, 0, 235);
  draw_centered_text(ren, panel.x + panel.w / 2,
                     panel.y + (int)(40.0f * s + 0.5f),
                     scale + 1, "LANGUAGE", 255, 205, 80, 255);

  for (int i = 0; i < visible; i++) {
    int lang_row = scroll + i;
    SDL_Rect row = language_row_rect(&panel, i, w, h);
    int active = lang_row == selected;
    int picked = lang_row == current;

    if (active) {
      SDL_SetRenderDrawColor(ren, 52, 38, 22, 220);
      SDL_RenderFillRect(ren, &row);
      draw_outline(ren, &row, 2, 255, 170, 0, 235);
    }

    SDL_Rect cb = { row.x + (int)(20.0f * s + 0.5f),
                    row.y + (row.h - box) / 2, box, box };
    draw_toggle_box(ren, &cb, picked);
    draw_text(ren, cb.x + cb.w + (int)(28.0f * s + 0.5f),
              row.y + (row.h - 7 * scale) / 2,
              scale, language_options[langs[lang_row]].label,
              picked ? 255 : 230, picked ? 205 : 230, picked ? 80 : 220, 255);
  }
}

// Team Fortress 2 is its own homebrew (tf2_nx): picking the tile hands over to it
#define TILE_TF2 4
#ifdef __SWITCH2__
#define TF2_NRO_NAME "tf2_nx2.nro"
#else
#define TF2_NRO_NAME "tf2_nx.nro"
#endif
#define TF2_NRO_CHECK "../tf2_nx/" TF2_NRO_NAME
#define TF2_NRO_LOAD "sdmc:/switch/tf2_nx/" TF2_NRO_NAME

static void save_selection(int selected) {
  snprintf(config.gamedir, sizeof(config.gamedir), "%s", game_dirs[selected]);
  write_config(CONFIG_NAME);
}

// Runs the chosen tile. Returns the picker result: 1 = start the game in this
// app, 0 = quit (after queueing another homebrew to load, for Team Fortress 2).
static int activate_tile(int tile) {
  if (tile == TILE_TF2) {
    envSetNextLoad(TF2_NRO_LOAD, "\"" TF2_NRO_LOAD "\"");
    return 0;
  }
  save_selection(tile);
  return 1;
}

int picker_run(void) {
  int result = -1;
#ifdef __SWITCH2__
  // the menu's own layout size; docked, the console scales it to the TV
  int win_w = BASE_W;
  int win_h = BASE_H;
#else
  int win_w = appletGetOperationMode() == AppletOperationMode_Console ? 1920 : 1280;
  int win_h = appletGetOperationMode() == AppletOperationMode_Console ? 1080 : 720;
#endif
  GameInstall install[NUM_TILES];

  scan_installs(install);
  // Portal is a placeholder: shown, but never launchable
  for (int i = NUM_GAMES; i < NUM_TILES; i++) {
    install[i].playable = 0;
    install[i].status = "";
    install[i].detail = "";
  }
  // Team Fortress 2 launches the separate tf2_nx homebrew, if it is installed
  if (file_exists(TF2_NRO_CHECK)) {
    install[TILE_TF2].playable = 1;
  } else {
    install[TILE_TF2].status = "NOT INSTALLED";
    install[TILE_TF2].detail = "INSTALL TF2_NX IN SWITCH/TF2_NX";
  }

  if (R_FAILED(romfsInit()))
    return -1;

  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0)
    goto out_romfs;

  if (!IMG_Init(IMG_INIT_JPG | IMG_INIT_PNG))
    goto out_sdl;

  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");

  SDL_Window *win = SDL_CreateWindow("Half-Life 2", SDL_WINDOWPOS_UNDEFINED,
                                     SDL_WINDOWPOS_UNDEFINED, win_w, win_h,
                                     SDL_WINDOW_FULLSCREEN);
  if (!win)
    goto out_img;

  SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!ren)
    goto out_win;

  SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

  int screen_w = win_w;
  int screen_h = win_h;
  SDL_GetRendererOutputSize(ren, &screen_w, &screen_h);
  int window_w = win_w;
  int window_h = win_h;
  SDL_GetWindowSize(win, &window_w, &window_h);
  if (screen_w <= 0 || screen_h <= 0) {
    screen_w = win_w;
    screen_h = win_h;
  }

  SDL_Texture *tile_title[NUM_TILES] = { 0 };
  SDL_Texture *tile_label[NUM_TILES] = { 0 };
  for (int i = 0; i < NUM_TILES; i++) {
    tile_title[i] = load_texture(ren, tile_title_files[i]);
    tile_label[i] = load_texture(ren, tile_label_files[i]);
  }
  SDL_Texture *tex_tile_orange = load_texture(ren, "menu/tile_orange.png");
  SDL_Texture *tex_tile_gray = load_texture(ren, "menu/tile_gray.png");
  SDL_Texture *tex_logo = load_texture(ren, "menu/logo.png");
  SDL_Texture *tex_select = load_texture(ren, "menu/select_game.png");
  SDL_Texture *tex_abadge = load_texture(ren, "menu/a_badge.png");

  MenuVideo *bg_video = menu_video_create(ren);
  MenuVideo *thumb_video = menu_video_create(ren);
  int bg_current = -1;       // game whose background video is loaded (-1: none yet)
  float bg_fade = 1.0f;      // 1 = fully black
  float bg_fade_wait = 0.0f; // time spent waiting for a new video's first frame
  int thumb_game = -1;       // tile whose thumbnail video is running (-1: none)
  int hover_prev = -1;       // tile that was hovered last frame
  float hover_time = 0.0f;   // how long the current tile has been hovered

  SDL_GameController *ctrl = NULL;
  for (int i = 0; i < SDL_NumJoysticks(); i++) {
    if (SDL_IsGameController(i)) {
      ctrl = SDL_GameControllerOpen(i);
      if (ctrl) break;
    }
  }

  int selected = selected_from_config();
  int last_game_selected = selected;
  int bg_target = selected; // game whose background should play
  int option_selected = 0;
  int lang_options[MAX_LANG_OPTIONS];
  int lang_count = 0;
  int language_selected = 0;
  int language_scroll = 0;
  PickerView view = PICKER_MAIN;
  float pulse_time = 0.0f;
  Uint32 prev_ms = SDL_GetTicks();
  bool running = true;
  bool stick_moved_x = false;
  bool stick_moved_y = false;

  refresh_language_state(lang_options, &lang_count, &language_selected, &language_scroll);

  while (running) {
    Uint32 now_ms = SDL_GetTicks();
    float dt = (now_ms - prev_ms) * 0.001f;
    prev_ms = now_ms;

    pulse_time += dt;
    if (pulse_time >= PULSE_PERIOD)
      pulse_time -= PULSE_PERIOD;

#ifdef __SWITCH2__
    jcmouse_pump(win);
#endif
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
#ifdef __SWITCH2__
      jcmouse_track(&ev);
#endif
      switch (ev.type) {
      case SDL_QUIT:
        result = 0;
        running = false;
        break;

      case SDL_CONTROLLERBUTTONDOWN:
        switch (ev.cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
          if (view == PICKER_MAIN) {
            selected = move_selection(selected, -1);
            if (selected < NUM_TILES)
              last_game_selected = selected;
            pulse_time = 0.0f;
          } else if (view == PICKER_OPTIONS) {
            options_adjust(option_selected, -1,
                           lang_options, &lang_count, &language_selected, &language_scroll);
          } else if (view == PICKER_LANGUAGE) {
            language_selected -= LANG_VISIBLE_ROWS;
            if (language_selected < 0) language_selected = 0;
            keep_language_visible(language_selected, &language_scroll, lang_count);
          }
          break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
          if (view == PICKER_MAIN) {
            selected = move_selection(selected, 1);
            if (selected < NUM_TILES)
              last_game_selected = selected;
            pulse_time = 0.0f;
          } else if (view == PICKER_OPTIONS) {
            options_adjust(option_selected, 1,
                           lang_options, &lang_count, &language_selected, &language_scroll);
          } else if (view == PICKER_LANGUAGE) {
            language_selected += LANG_VISIBLE_ROWS;
            if (language_selected >= lang_count) language_selected = lang_count - 1;
            keep_language_visible(language_selected, &language_scroll, lang_count);
          }
          break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
          if (view == PICKER_MAIN) {
            if (selected < NUM_TILES)
              last_game_selected = selected;
            selected = OPTIONS_INDEX;
            pulse_time = 0.0f;
          } else if (view == PICKER_OPTIONS) {
            option_selected = (option_selected + NUM_OPTION_ROWS - 1) % NUM_OPTION_ROWS;
          } else if (view == PICKER_LANGUAGE) {
            language_selected = (language_selected + lang_count - 1) % lang_count;
            keep_language_visible(language_selected, &language_scroll, lang_count);
          }
          break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
          if (view == PICKER_MAIN) {
            if (selected == OPTIONS_INDEX) {
              selected = last_game_selected;
              pulse_time = 0.0f;
            }
          } else if (view == PICKER_OPTIONS) {
            option_selected = (option_selected + 1) % NUM_OPTION_ROWS;
          } else if (view == PICKER_LANGUAGE) {
            language_selected = (language_selected + 1) % lang_count;
            keep_language_visible(language_selected, &language_scroll, lang_count);
          }
          break;
        case SDL_CONTROLLER_BUTTON_B:
          if (view == PICKER_MAIN && selected == OPTIONS_INDEX) {
            view = PICKER_OPTIONS;
            option_selected = 0;
          } else if (view == PICKER_MAIN && install[selected].playable) {
            result = activate_tile(selected);
            running = false;
          } else if (view == PICKER_OPTIONS) {
            if (option_selected == 0) {
              refresh_language_state(lang_options, &lang_count, &language_selected, &language_scroll);
              view = PICKER_LANGUAGE;
            } else if (option_selected == OPT_ROW_GYRO_SENS_X) {
              step_sensitivity(&config.gyro_sensitivity_x, 1);
            } else if (option_selected == OPT_ROW_GYRO_SENS_Y) {
              step_sensitivity(&config.gyro_sensitivity_y, 1);
            } else if (option_selected == OPT_ROW_GYRO_SPACE) {
              cycle_gyro_space(1);
            } else {
              toggle_option(option_selected);
            }
          } else if (view == PICKER_LANGUAGE) {
            set_language_from_row(lang_options, language_selected);
            refresh_language_state(lang_options, &lang_count, &language_selected, &language_scroll);
            view = PICKER_OPTIONS;
          }
          break;
        case SDL_CONTROLLER_BUTTON_START:
          if (view != PICKER_MAIN) {
            view = PICKER_MAIN;
            break;
          }
          result = 0;
          running = false;
          break;
        case SDL_CONTROLLER_BUTTON_A:
          if (view == PICKER_LANGUAGE) {
            view = PICKER_OPTIONS;
          } else if (view == PICKER_OPTIONS) {
            view = PICKER_MAIN;
          } else {
            result = 0;
            running = false;
          }
          break;
        }
        break;

      case SDL_CONTROLLERAXISMOTION:
        if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) {
          if (!stick_moved_x && ev.caxis.value < -STICK_THRESHOLD) {
            stick_moved_x = true;
            if (view == PICKER_MAIN) {
              selected = move_selection(selected, -1);
              if (selected < NUM_TILES)
                last_game_selected = selected;
              pulse_time = 0.0f;
            } else if (view == PICKER_OPTIONS) {
              options_adjust(option_selected, -1,
                             lang_options, &lang_count, &language_selected, &language_scroll);
            } else if (view == PICKER_LANGUAGE) {
              language_selected -= LANG_VISIBLE_ROWS;
              if (language_selected < 0) language_selected = 0;
              keep_language_visible(language_selected, &language_scroll, lang_count);
            }
          } else if (!stick_moved_x && ev.caxis.value > STICK_THRESHOLD) {
            stick_moved_x = true;
            if (view == PICKER_MAIN) {
              selected = move_selection(selected, 1);
              if (selected < NUM_TILES)
                last_game_selected = selected;
              pulse_time = 0.0f;
            } else if (view == PICKER_OPTIONS) {
              options_adjust(option_selected, 1,
                             lang_options, &lang_count, &language_selected, &language_scroll);
            } else if (view == PICKER_LANGUAGE) {
              language_selected += LANG_VISIBLE_ROWS;
              if (language_selected >= lang_count) language_selected = lang_count - 1;
              keep_language_visible(language_selected, &language_scroll, lang_count);
            }
          } else if (ev.caxis.value > -STICK_DEADZONE && ev.caxis.value < STICK_DEADZONE) {
            stick_moved_x = false;
          }
        } else if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
          if (!stick_moved_y && ev.caxis.value < -STICK_THRESHOLD) {
            stick_moved_y = true;
            if (view == PICKER_MAIN) {
              if (selected < NUM_TILES)
                last_game_selected = selected;
              selected = OPTIONS_INDEX;
              pulse_time = 0.0f;
            } else if (view == PICKER_OPTIONS) {
              option_selected = (option_selected + NUM_OPTION_ROWS - 1) % NUM_OPTION_ROWS;
            } else if (view == PICKER_LANGUAGE) {
              language_selected = (language_selected + lang_count - 1) % lang_count;
              keep_language_visible(language_selected, &language_scroll, lang_count);
            }
          } else if (!stick_moved_y && ev.caxis.value > STICK_THRESHOLD) {
            stick_moved_y = true;
            if (view == PICKER_MAIN) {
              if (selected == OPTIONS_INDEX) {
                selected = last_game_selected;
                pulse_time = 0.0f;
              }
            } else if (view == PICKER_OPTIONS) {
              option_selected = (option_selected + 1) % NUM_OPTION_ROWS;
            } else if (view == PICKER_LANGUAGE) {
              language_selected = (language_selected + 1) % lang_count;
              keep_language_visible(language_selected, &language_scroll, lang_count);
            }
          } else if (ev.caxis.value > -STICK_DEADZONE && ev.caxis.value < STICK_DEADZONE) {
            stick_moved_y = false;
          }
        }
        break;

      case SDL_MOUSEBUTTONDOWN:
        if (ev.button.which == SDL_TOUCH_MOUSEID || ev.button.button != SDL_BUTTON_LEFT ||
            window_w <= 0 || window_h <= 0)
          break;
        // fall through
      case SDL_FINGERDOWN: {
        int tx, ty;
        if (ev.type == SDL_FINGERDOWN) {
          tx = (int)(ev.tfinger.x * (float)screen_w);
          ty = (int)(ev.tfinger.y * (float)screen_h);
        } else {
          tx = ev.button.x * screen_w / window_w;
          ty = ev.button.y * screen_h / window_h;
        }
        if (view == PICKER_MAIN) {
          SDL_Rect opt = options_button_rect(screen_w, screen_h);
          if (rect_contains(&opt, tx, ty)) {
            if (selected < NUM_TILES)
              last_game_selected = selected;
            selected = OPTIONS_INDEX;
            view = PICKER_OPTIONS;
            option_selected = 0;
            break;
          }

          for (int i = 0; i < NUM_TILES; i++) {
            SDL_Rect hit = base_rect(i, screen_w, screen_h);
            if (rect_contains(&hit, tx, ty)) {
              selected = i;
              last_game_selected = i;
              pulse_time = 0.0f;
              if (install[i].playable) {
                result = activate_tile(selected);
                running = false;
              }
              break;
            }
          }
        } else if (view == PICKER_OPTIONS) {
          SDL_Rect panel = centered_panel_rect(screen_w, screen_h, 920.0f, 900.0f);
          int handled = 0;
          int scroll = option_scroll_for(option_selected);
          for (int vr = 0; vr < OPT_VISIBLE_ROWS; vr++) {
            int i = scroll + vr;
            if (i >= NUM_OPTION_ROWS)
              break;
            SDL_Rect row = option_row_rect(&panel, vr, screen_w, screen_h);
            if (rect_contains(&row, tx, ty)) {
              option_selected = i;
              if (i == 0) {
                refresh_language_state(lang_options, &lang_count, &language_selected, &language_scroll);
                view = PICKER_LANGUAGE;
              } else if (i == OPT_ROW_GYRO_SENS_X) {
                step_sensitivity(&config.gyro_sensitivity_x, 1);
              } else if (i == OPT_ROW_GYRO_SENS_Y) {
                step_sensitivity(&config.gyro_sensitivity_y, 1);
              } else if (i == OPT_ROW_GYRO_SPACE) {
                cycle_gyro_space(1);
              } else {
                toggle_option(i);
              }
              handled = 1;
              break;
            }
          }
          if (!handled && !rect_contains(&panel, tx, ty))
            view = PICKER_MAIN;
        } else if (view == PICKER_LANGUAGE) {
          SDL_Rect panel = centered_panel_rect(screen_w, screen_h, 820.0f, 820.0f);
          int visible = lang_count < LANG_VISIBLE_ROWS ? lang_count : LANG_VISIBLE_ROWS;
          int handled = 0;
          for (int i = 0; i < visible; i++) {
            int row_index = language_scroll + i;
            SDL_Rect row = language_row_rect(&panel, i, screen_w, screen_h);
            if (row_index < lang_count && rect_contains(&row, tx, ty)) {
              language_selected = row_index;
              set_language_from_row(lang_options, language_selected);
              refresh_language_state(lang_options, &lang_count, &language_selected, &language_scroll);
              view = PICKER_OPTIONS;
              handled = 1;
              break;
            }
          }
          if (!handled && !rect_contains(&panel, tx, ty))
            view = PICKER_OPTIONS;
        }
        break;
      }
      }
    }

    float s = ui_scale(screen_w, screen_h);
    int status_scale = s < 0.9f ? 1 : 2;
    int detail_scale = s < 0.75f ? 2 : 3;
    int detail_y = (int)(28.0f * s + 0.5f);
    if (detail_y < 18) detail_y = 18;

    // ---- which tile is hovered, and which game's video is behind the menu ----
    int hover_game = (view == PICKER_MAIN && selected < NUM_TILES) ? selected : -1;

    if (hover_game != hover_prev) {
      // hovering something new: back to the title image, restart the timer
      menu_video_stop(thumb_video);
      thumb_game = -1;
      hover_prev = hover_game;
      hover_time = 0.0f;
    } else if (hover_game >= 0) {
      hover_time += dt;
    }
    if (hover_game >= 0 && thumb_game < 0 && hover_time >= THUMB_PRELOAD) {
      menu_video_play(thumb_video, thumb_video_files[hover_game]);
      thumb_game = hover_game;
    }
    // the old background keeps playing until the new thumbnail comes up, then it
    // fades through black to the new game's background
    if (hover_game >= 0 && hover_time >= THUMB_SHOW)
      bg_target = hover_game;
    int bg_game = bg_target;

    // fade to black, swap the background video, fade back in
    if (bg_current != bg_game) {
      bg_fade += dt / BG_FADE_OUT;
      if (bg_fade >= 1.0f) {
        bg_fade = 1.0f;
        bg_current = bg_game;
        bg_fade_wait = 0.0f;
        menu_video_play(bg_video, bg_video_files[bg_current]);
      }
    } else if (bg_fade > 0.0f) {
      bg_fade_wait += dt;
      if (bg_fade_wait > 0.75f || menu_video_texture(bg_video)) {
        bg_fade -= dt / BG_FADE_IN;
        if (bg_fade < 0.0f)
          bg_fade = 0.0f;
      }
    }

    // sound follows the picture: the background fades with the screen and ducks
    // while the thumbnail's own audio comes up
    float thumb_vis = 0.0f;
    if (thumb_game >= 0 && thumb_game == hover_game && hover_time >= THUMB_SHOW) {
      thumb_vis = (hover_time - THUMB_SHOW) / THUMB_FADE;
      if (thumb_vis > 1.0f)
        thumb_vis = 1.0f;
    }
    menu_video_set_volume(thumb_video, thumb_vis);
    menu_video_set_volume(bg_video, (1.0f - bg_fade) * (1.0f - 0.7f * thumb_vis));

    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);

    SDL_Texture *bg_tex = bg_current >= 0 ? menu_video_texture(bg_video) : NULL;
    if (bg_tex)
      SDL_RenderCopy(ren, bg_tex, NULL, NULL);

    // gentle darkening toward the bottom so the tiles read well
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 55);
    SDL_Rect shade = { 0, screen_h * 11 / 20, screen_w, screen_h - screen_h * 11 / 20 };
    SDL_RenderFillRect(ren, &shade);

    if (bg_fade > 0.0f) {
      SDL_SetRenderDrawColor(ren, 0, 0, 0, (Uint8)(bg_fade * 255.0f));
      SDL_RenderFillRect(ren, NULL);
    }

    if (tex_logo) {
      SDL_Rect r = layout_rect(506.0f, 178.0f, 880.0f, 165.0f, screen_w, screen_h);
      SDL_RenderCopy(ren, tex_logo, NULL, &r);
    }
    if (tex_select) {
      SDL_Rect r = layout_rect(750.0f, 528.0f, 420.0f, 48.0f, screen_w, screen_h);
      SDL_RenderCopy(ren, tex_select, NULL, &r);
    }

    for (int i = 0; i < NUM_TILES; i++) {
      SDL_Rect base = base_rect(i, screen_w, screen_h);
      int active = i == selected;
      SDL_Texture *panel = active ? tex_tile_orange : tex_tile_gray;
      if (panel) {
        SDL_RenderCopy(ren, panel, NULL, &base);
      } else {
        SDL_SetRenderDrawColor(ren, active ? 232 : 200, active ? 142 : 200, active ? 30 : 200,
                               active ? 190 : 78);
        SDL_RenderFillRect(ren, &base);
      }

      // picture box: the title image, with the thumbnail video fading in behind it
      SDL_Rect box = tile_part(i, 19.0f, 19.0f, 280.0f, 157.0f, screen_w, screen_h);
      float title_alpha = 1.0f;
      if (i == thumb_game && i == hover_game) {
        SDL_Texture *thumb = menu_video_texture(thumb_video);
        if (thumb) {
          SDL_RenderCopy(ren, thumb, NULL, &box);
          if (hover_time >= THUMB_SHOW) {
            title_alpha = 1.0f - (hover_time - THUMB_SHOW) / THUMB_FADE;
            if (title_alpha < 0.0f)
              title_alpha = 0.0f;
          }
        }
      }
      if (tile_title[i] && title_alpha > 0.0f) {
        Uint8 dim = install[i].playable ? 255 : 170;
        SDL_SetTextureColorMod(tile_title[i], dim, dim, dim);
        SDL_SetTextureAlphaMod(tile_title[i], (Uint8)(title_alpha * 255.0f));
        SDL_RenderCopy(ren, tile_title[i], NULL, &box);
      } else if (!tile_title[i]) {
        draw_centered_text(ren, box.x + box.w / 2, box.y + box.h / 2 - 7, 2,
                           tile_fallback_names[i], 235, 235, 235, 255);
      }

      if (tile_label[i]) {
        SDL_Rect lr = tile_part(i, 0.0f, 190.0f, TILE_W, 110.0f, screen_w, screen_h);
        Uint8 tint = active ? 255 : 205;
        SDL_SetTextureColorMod(tile_label[i], tint, tint, tint);
        SDL_RenderCopy(ren, tile_label[i], NULL, &lr);
      }

      if (active && install[i].playable && tex_abadge) {
        SDL_Rect ar = tile_part(i, 133.0f, 296.0f, 52.0f, 52.0f, screen_w, screen_h);
        SDL_RenderCopy(ren, tex_abadge, NULL, &ar);
      }

      if (install[i].status[0]) {
        draw_centered_text(ren, base.x + base.w / 2,
                           tile_part(i, 0.0f, 312.0f, 1.0f, 1.0f, screen_w, screen_h).y,
                           status_scale, install[i].status,
                           install[i].playable ? 255 : 235,
                           install[i].playable ? 185 : 95,
                           install[i].playable ? 80 : 75, 255);
      }
    }

    if (selected < NUM_TILES && install[selected].detail[0]) {
      draw_centered_text(ren, screen_w / 2, detail_y, detail_scale,
                         install[selected].detail, 255, 185, 80, 255);
    }

    draw_options_button(ren, screen_w, screen_h,
                        selected == OPTIONS_INDEX && view == PICKER_MAIN);

    if (view == PICKER_OPTIONS)
      draw_options_menu(ren, screen_w, screen_h, option_selected, lang_options, lang_count);
    else if (view == PICKER_LANGUAGE)
      draw_language_menu(ren, screen_w, screen_h, language_selected, language_scroll,
                         lang_options, lang_count);

#ifdef __SWITCH2__
    jcmouse_draw_sdl(win, ren);
#endif
    SDL_RenderPresent(ren);
  }

  if (ctrl)
    SDL_GameControllerClose(ctrl);
  menu_video_destroy(thumb_video);
  menu_video_destroy(bg_video);
  for (int i = 0; i < NUM_TILES; i++) {
    if (tile_title[i])
      SDL_DestroyTexture(tile_title[i]);
    if (tile_label[i])
      SDL_DestroyTexture(tile_label[i]);
  }
  SDL_Texture *misc[] = { tex_tile_orange, tex_tile_gray, tex_logo, tex_select, tex_abadge };
  for (unsigned i = 0; i < sizeof(misc) / sizeof(*misc); i++) {
    if (misc[i])
      SDL_DestroyTexture(misc[i]);
  }
  SDL_DestroyRenderer(ren);
out_win:
  SDL_DestroyWindow(win);
out_img:
  IMG_Quit();
out_sdl:
  SDL_Quit();
out_romfs:
  romfsExit();
  return result;
}
