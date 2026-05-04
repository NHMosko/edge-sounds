#define CC "clang"

#define CWARNINGS "-Werror", "-Wall", "-Wextra", "-Wpedantic", \
			"-Wno-unused-parameter", "-Wno-deprecated-declarations", \
			"-Wno-unused-variable", "-Wno-sign-compare", "-Wno-unused-function", \
			"-Wno-unused-but-set-variable", "-Wno-language-extension-token", "-Wno-c23-extensions", \
			"-Wno-overlength-strings", "-Wno-unused-value", "-Wno-gnu-empty-struct"

#define NOB_REBUILD_URSELF(binary_path, source_path) CC, CWARNINGS, "-o", binary_path, source_path
#define NOB_IMPLEMENTATION
#define NOB_STRIP_PREFIX
#define NOBDEF static
#include "nob.h"
#include "./src/msk/defines.h"

#ifndef __clang__
#error "This project requires building with clang (because of matrix and vector extensions)"
#endif

#define NAME "edge-sounds"

#define BUILD_FOLDER "./out"
#define SRC_FOLDER "./src"
#define ASSETS_FOLDER "./assets"

#define DEFAULT_TARGET "debug.sdl"

static char *available_targets[] = {
	"release.web",
	"release.sdl",
	"debug.sdl",
	"fuzzer",
};

typedef struct {
    char **items;
    size_t count;
    size_t capacity;
} Strings;

// Pre-pass
static bool build_pack_shaders(bool force, File_Paths *dependencies);
static bool build_bake_fonts(bool force, File_Paths *dependencies);
static bool build_bake_image(bool force, File_Paths *dependencies);

// Targets
static bool build_web(bool force, File_Paths *dependencies);
static bool build_sdl(bool force, bool debug, File_Paths *dependencies);

// Tests
static bool build_fuzzer(bool force, File_Paths *dependencies);

// Utils
static bool read_recursive_dir(const char *root, File_Paths *paths);
static bool read_nonrecursive_dir(const char *root, File_Paths *paths);
static bool wait_watch(bool watch, File_Paths paths, int argc, char **argv);
static bool starts_with(const char *s1, const char *s2, const char **out_after); 
static bool clean_recursive_cwd(void);
static bool remove_dir(const char *dir_path);
static bool same_folder(const char *file, const char *folder);

#ifdef _WIN32
#define EXE(path) path ".exe"
#else
#define EXE(path) path
#endif

int main(int argc, char **argv)
{
#ifndef _WIN32
	set_log_handler(cancer_log_handler);
#endif
	NOB_GO_REBUILD_URSELF(argc, argv);

	File_Paths dependencies = {0};

	bool watch = false;
	bool force = false;
	bool index_only = false;
	Strings targets = {0};

	// Parse options
	for (int i = 1; i < argc; i++) {
		char *current = argv[i];

		if (strcmp(current, "-w") == 0 || strcmp(current, "--watch") == 0) {
			// rebuild when needed
			watch = true;
			nob_log(INFO, "watching...");

		} else if (strcmp(current, "-f") == 0 || strcmp(current, "--force") == 0) {
			// rebuild everything
			force = true;

		} else if (strcmp(current, "-c") == 0 || strcmp(current, "--clean") == 0) {
			if (!remove_dir("out")) {nob_log(NOB_ERROR, "Failed to remove out"); return 1;};
			if (!clean_recursive_cwd()) {nob_log(NOB_ERROR, "Failed to clean"); return 1;};
			return 0;

		} else {
			bool found = false;
			for (int i = 0; i < ARRAY_LEN(available_targets); i++) {
				if (strcmp(current, available_targets[i]) == 0) {
					da_append(&targets, current);
					found = true;
					break;
				}
			}
			if (!found) {
				nob_log(NOB_ERROR, "unknown target: %s", current);
				return 1;
			}
		}
	}

	if (!targets.count) {
		da_append(&targets, DEFAULT_TARGET);
	}


	size_t mark = temp_save();
	int result = 0;

	do {
		temp_rewind(mark);
		result = 0;

		if (!nob_file_exists(BUILD_FOLDER) && !mkdir_if_not_exists(BUILD_FOLDER)) {
			result++;
			continue;
		}

		dependencies.count = 0;

		// pre-pass
		if (!build_pack_shaders(force, &dependencies)) {
			nob_log(NOB_ERROR, "Failed to pack shaders");
			result++;
			continue;
		}

		if (!build_bake_fonts(force, &dependencies)) {
			nob_log(NOB_ERROR, "Failed to bake the fonts");
			result++;
			continue;
		}

		if (!build_bake_image(force, &dependencies)) {
			nob_log(NOB_ERROR, "Failed to bake the images");
			result++;
			continue;
		}

		for (int i = 0; i < targets.count; i++) {
			char *target = targets.items[i];

			if (strstr(target, "web")) {
				if (!build_web(force, &dependencies)) {
					nob_log(NOB_ERROR, "Failed to build target '%s'", target);
					result++;
				}
			}

			if (strstr(target, "sdl")) {
				bool debug = false;

				if (strstr(target, "debug")) {
					debug = true;
				}

				if (!build_sdl(force, debug, &dependencies)) {
					nob_log(NOB_ERROR, "Failed to build target '%s'", target);
					result++;
				}
			}

			if (strstr(target, "fuzzer")) {
				if (!build_fuzzer(force, &dependencies)) {
					nob_log(NOB_ERROR, "Failed to build target '%s'", target);
					result++;
				}
			}
		}
	} while (wait_watch(watch, dependencies, argc, argv));

	return result;
}

static bool walk_func_remove(Nob_Walk_Entry entry) {
	if (strstr(entry.path, entry.data) && !(entry.level == 0)) {
		if (entry.type == NOB_FILE_DIRECTORY) {
			nob_log(NOB_INFO, "skipping %s", entry.path);
			*entry.action = NOB_WALK_SKIP;
			return remove_dir(entry.path);
		} else {
			nob_log(NOB_INFO, "removing %s", entry.path);
			remove(entry.path);
		}
	}
	return true;
}

static bool remove_dir(const char *dir_path) {
	if (!nob_file_exists(dir_path)) { 
		nob_log(NOB_INFO, "What do you mean? There is no \"%s\"...", dir_path);
		return true;
	};
	if (!walk_dir(dir_path, walk_func_remove, .data = "")) {
		return false;
	}
	nob_log(NOB_INFO, "removing %s", dir_path);
	return !rmdir(dir_path);
}

static bool clean_recursive_cwd(void) {
	return walk_dir(".", walk_func_remove, .data = ".gen");
}

static bool walk_func_read_recursive_dir(Nob_Walk_Entry entry) {
	File_Paths *paths = (File_Paths*)entry.data;
	if (entry.type == FILE_REGULAR) {
		da_append(paths, temp_strdup(entry.path));
	}
	return true;
}

static bool read_recursive_dir(const char *root, File_Paths *paths) {
	return walk_dir(root, walk_func_read_recursive_dir, .data = paths);
}

static bool walk_func_read_nonrecursive_dir(Nob_Walk_Entry entry) {
	File_Paths *paths = (File_Paths*)entry.data;
	if (entry.type == FILE_REGULAR) {
		da_append(paths, temp_strdup(entry.path));
	}
	*entry.action = NOB_WALK_SKIP;
	return true;
}

static bool read_nonrecursive_dir(const char *root, File_Paths *paths) {
	return walk_dir(root, walk_func_read_recursive_dir, .data = paths);
}

static bool wait_watch(bool watch, File_Paths paths, int argc, char **argv) {
	if (!watch) return false;

#ifdef _WIN32
	Sleep(1000);
#else
	// TODO: maybe use inotify?
	sleep(1);
#endif

	NOB_GO_REBUILD_URSELF(argc, argv);
	return true;
}


static bool build_pack_shaders(bool force, File_Paths *dependencies) {
	bool result = true;
	Cmd cmd = {0};

	const char *executable = EXE(BUILD_FOLDER"/shader-packer");
	bool rebuilt = false;
	
	{ // Build
		const char *target = executable;
		const char *source = SRC_FOLDER"/meta/shader_packer.c";

		da_append(dependencies, source);

		if (force || needs_rebuild1(target, source)) {
			cmd_append(&cmd, CC, CWARNINGS, "-std=c99", "-o", target, source);
			if (!cmd_run(&cmd, 0)) return_defer(false);
			rebuilt = true;
		}
	}

	{ // Run
		const char *target = SRC_FOLDER"/msk/gl/_data_shader_pack.gen.h";

		size_t shaders_deps_start = dependencies->count;
		if (!read_recursive_dir(SRC_FOLDER"/msk/gl/shaders", dependencies)) return_defer(false);

		const char **shaders_deps = dependencies->items + shaders_deps_start;
		size_t shaders_deps_count = dependencies->count - shaders_deps_start;

		if (force || rebuilt || needs_rebuild(target, shaders_deps, shaders_deps_count)) {
			cmd_append(&cmd, executable);
			for (int i = 0; i < shaders_deps_count; i++) {
				cmd_append(&cmd, shaders_deps[i]);
			}

			if (!cmd_run(&cmd, .stdout_path = target)) return_defer(false);
		}
	}

defer:
	cmd_free(cmd);
	return result;
}


typedef struct {
	const char *source;
	const char *name;
	const char *target;
	const char *texture_target;
	u32 texture_size;
	bool skip_include;
} FontToBake;

static const FontToBake fonts_to_bake[] = {
	{
		.name = "debug",
		.source = ASSETS_FOLDER"/UbuntuMono-Regular.ttf",
		.target = "msk/_data_font_debug.gen.h",
		.texture_size = 256,
		.skip_include = true,
	},
};

static bool build_bake_fonts(bool force, File_Paths *dependencies) {
	bool result = true;
	Cmd cmd = {0};

	const char *executable = EXE(BUILD_FOLDER"/font-baker");
	bool rebuilt = false;
	
	{ // Build
		const char *target = executable;
		const char *source = SRC_FOLDER"/meta/font_baker.c";

		da_append(dependencies, source);

		if (force || needs_rebuild1(target, source)) {
			cmd_append(&cmd, CC, CWARNINGS, "-I./third_party/include", "-fenable-matrix", "-g" ,"-std=gnu99", "-o", target, source);
			#ifdef __linux__
			{
				cmd_append(&cmd, "-lm");
			}
			#elif defined(_WIN32)
			{
				cmd_append(&cmd, "-lUser32");
			}
			#endif
			if (!cmd_run(&cmd, 0)) return_defer(false);
			rebuilt = true;
		}
	}

	{
		Nob_String_Builder sb_inc = {0};
		Nob_String_Builder sb_list = {0};
		nob_sb_appendf(&sb_inc,
			"#ifndef _DATA_FONTS_GEN_H\n"
			"#define _DATA_FONTS_GEN_H\n"
			"\n"
			"// WARNING: this file was generated by nob.c"
			"\n\n"
		 );

		nob_sb_appendf(&sb_list, "#define FontAssets \\\n");

		bool rebuilt_anything = false;

		for (u32 i = 0; i < ArrayLen(fonts_to_bake); i++) {
			FontToBake f = fonts_to_bake[i];

			if (!f.name) {
				nob_log(NOB_ERROR, "skip font without name");
				continue;
			}
			if (!f.source) {
				nob_log(NOB_ERROR, "skip font without source: %s", f.name);
				continue;
			}
			if (!f.target) {
				nob_log(NOB_ERROR, "skip font without target: %s", f.name);
				continue;
			}
			if (!f.texture_size) {
				f.texture_size = 512;
			}

			da_append(dependencies, f.source);
			if (!f.skip_include) {
				nob_sb_appendf(&sb_inc, "#include \"%s\"\n", f.target);
				nob_sb_appendf(&sb_list, "\tAsset(%s, \"%s\") \\\n", f.name, f.texture_target ? f.texture_target : "");
			}

			const char *target = temp_sprintf("%s/%s", SRC_FOLDER, f.target);
			if (force || rebuilt || needs_rebuild1(target, f.source)) {
				cmd_append(&cmd, executable, temp_sprintf("%u", f.texture_size), f.name, f.source, target);
				if (f.texture_target) {
					cmd_append(&cmd, f.texture_target);
				}
				cmd_run(&cmd, 0);
				rebuilt_anything = true;
			}
		}

		if (rebuilt_anything) {
			nob_sb_appendf(&sb_inc, "\n");
			nob_da_append_many(&sb_inc, sb_list.items, sb_list.count);
			nob_sb_appendf(&sb_inc, "\n\n");
			nob_sb_appendf(&sb_inc, "#endif // _DATA_FONTS_GEN_H\n");
			nob_write_entire_file(SRC_FOLDER"/_data_fonts.gen.h", sb_inc.items, sb_inc.count);
		}
	}

defer:
	cmd_free(cmd);
	return result;
}

static bool build_bake_image(bool force, File_Paths *dependencies) {
	bool result = true;
	Cmd cmd = {0};

	const char *executable = EXE(BUILD_FOLDER"/image-baker");
	bool rebuilt = false;

	{ // Build image baker
		const char *target = executable;
		const char *source = SRC_FOLDER"/meta/image_baker.c";

		da_append(dependencies, source);

		if (force || needs_rebuild1(target, source)) {
			cmd_append(&cmd, CC, CWARNINGS, "-I./third_party/include", "-fenable-matrix", "-O3" ,"-std=gnu99", "-o", target, source);
			#ifdef __linux__
			{
				cmd_append(&cmd, "-lm");
			}
			#elif defined(_WIN32)
			{
				cmd_append(&cmd, "-lUser32");
			}
			#endif
			if (!cmd_run(&cmd, 0)) return_defer(false);
			rebuilt = true;
			nob_log(NOB_INFO, "aaa");
		}
	}

	{ // Index the images
		Nob_String_Builder sb_ss = {0};
		nob_sb_appendf(&sb_ss, "#ifndef _DATA_SPRITESHEET_GEN_H\n"
							"#define _DATA_SPRITESHEET_GEN_H\n\n");
		nob_sb_appendf(&sb_ss, "#define SpritesheetAssets \\\n");
		Nob_String_Builder sb_inc = {0};

		bool rebuilt_anything = false;

	  	const char *src_folder = ASSETS_FOLDER"/images";
		if (!nob_file_exists(src_folder)) return_defer(true);

		size_t assets_deps_start = dependencies->count;
		if (!read_recursive_dir(src_folder, dependencies)) return_defer(false);
		const char **assets_deps = dependencies->items + assets_deps_start;
		size_t assets_deps_count = dependencies->count - assets_deps_start;

		u32 file_start = 0;

		const char *current_folder = NULL;
		const char *target = NULL;
		for (i32 i = 0; i < assets_deps_count; i++) {
			const char *image_src = assets_deps[i];
			const char *image = 0;
			starts_with(image_src, src_folder, &image);
			image++; // skip first slash

			if (!current_folder || !same_folder(image, current_folder)) {
				if (cmd.count != file_start) {
					nob_sb_appendf(&sb_ss, "Asset(%s, \"%s\") \\\n", current_folder, target);
					if (force || rebuilt || needs_rebuild(target, &cmd.items[file_start], cmd.count-file_start)) {
						cmd_run(&cmd, 0);
						rebuilt_anything = true;
					}
					cmd.count = 0;
					file_start = 0;
				}

				const char *f_slash = strchr(image, '/');
				const char *b_slash = strchr(image, '\\');
				const char *slash = b_slash != 0 ? b_slash : f_slash;
				uintptr_t size_till_slash = (uintptr_t)slash - (uintptr_t)image;
				current_folder = temp_sprintf("%.*s", (i32)size_till_slash, image);
				target = temp_sprintf("%s/%s_spritesheet.gen.png", ASSETS_FOLDER, current_folder);
				nob_sb_appendf(&sb_inc, "#include \"_data_spritesheet_%s.gen.h\"\n", current_folder);

				cmd_append(&cmd, executable, target, current_folder);
				file_start = cmd.count;
			}

			cmd_append(&cmd, image_src);
		}
		if (cmd.count != file_start) {
			nob_sb_appendf(&sb_ss, "Asset(%s, \"%s\")\n\n#endif\n", current_folder, target);
			if (force || rebuilt || needs_rebuild(target, &cmd.items[file_start], cmd.count-file_start)) {
				cmd_run(&cmd, 0);
				rebuilt_anything = true;
			}
		}
		if (rebuilt_anything) {
			nob_write_entire_file(SRC_FOLDER"/_data_spritesheets.gen.h", sb_ss.items, sb_ss.count);
			nob_write_entire_file(SRC_FOLDER"/_data_sprite_includer.gen.h", sb_inc.items, sb_inc.count);
		}
	}

defer:
	cmd_free(cmd);
	return result;
} 

static bool build_web(bool force, File_Paths *dependencies) {
	bool result = true;
	Cmd cmd = {0};

    size_t web_deps_start = dependencies->count;
	if (!read_recursive_dir(SRC_FOLDER"/web", dependencies)) return_defer(false);
	if (!read_nonrecursive_dir(SRC_FOLDER, dependencies)) return_defer(false);
	if (!read_recursive_dir(SRC_FOLDER"/msk", dependencies)) return_defer(false);
	if (!read_recursive_dir("./assets", dependencies)) return_defer(false);

	const char **web_deps = dependencies->items + web_deps_start;
	size_t web_deps_count = dependencies->count - web_deps_start;

	char *target = BUILD_FOLDER"/web/game.wasm";
	const char *source = SRC_FOLDER"/web/build_entrypoint.c";

	if (force || needs_rebuild(target, web_deps, web_deps_count)) {
		if (!mkdir_if_not_exists(BUILD_FOLDER"/web")) return_defer(false);

		if (!nob_copy_file(SRC_FOLDER"/web/index.html", BUILD_FOLDER"/web/index.html")) return_defer(false);
		if (!nob_copy_file(SRC_FOLDER"/web/index.js", BUILD_FOLDER"/web/index.js")) return_defer(false);
		if (!nob_copy_directory_recursively("./assets", BUILD_FOLDER"/web/assets")) return_defer(false);

		cmd_append(&cmd, CC, CWARNINGS, "-std=c99", "-fenable-matrix", "--target=wasm32", "-nostdlib", "-I./third_party/include");
		cmd_append(&cmd, "-ffile-prefix-map=./src/web/..=src");
		cmd_append(&cmd, "-Wl,--no-entry", "-Wl,--export-all", "-Wl,--allow-undefined", "-Wl,--strip-all", "-Wl,--lto-O3");
		cmd_append(&cmd, "-O3", "-DRELEASE", "-mbulk-memory");
		cmd_append(&cmd, "-o", target, source);

		if (!cmd_run(&cmd, 0)) return_defer(false);
	}

defer:
	cmd_free(cmd);
	return result;
}

static bool build_sdl(bool force, bool debug, File_Paths *dependencies) {
	bool result = true;
	Cmd cmd = {0};

    size_t game_deps_start = dependencies->count;
	if (!read_recursive_dir(SRC_FOLDER"/sdl", dependencies)) return_defer(false);
	if (!read_nonrecursive_dir(SRC_FOLDER, dependencies)) return_defer(false);
	if (!read_recursive_dir(SRC_FOLDER"/msk", dependencies)) return_defer(false);
	const char **game_deps = dependencies->items + game_deps_start;
	size_t game_deps_count = dependencies->count - game_deps_start;

	cmd_append(&cmd, CC, CWARNINGS, "-fenable-matrix", "-I./third_party/include");
	cmd_append(&cmd, "-ffile-prefix-map=./src/sdl/..=src");

	const char *extension = "";
	const char *dlib_extension = "";

	#if defined(_WIN32)
	{
		extension = ".exe";
		dlib_extension = ".dll";
		cmd_append(&cmd, "./third_party/lib/x64/SDL3.lib", "-lUser32", "-Wl,/SUBSYSTEM:WINDOWS", "-Wl,/INCREMENTAL:NO");

		const char *sdl_dll_src = "./third_party/lib/x64/SDL3.dll";
		const char *sdl_dll_target = BUILD_FOLDER"/SDL3.dll";
		if (nob_needs_rebuild1(sdl_dll_target, sdl_dll_src)) {
			if (!nob_copy_file(sdl_dll_src, sdl_dll_target)) return_defer(false);
		}
	}
	#elif defined(__linux__)
	{
		dlib_extension = ".so";
		cmd_append(&cmd, "-lc", "-lm", "-lSDL3");
	}
	#endif

	bool sanitize_address = false;
	if (sanitize_address && debug) {
		cmd_append(&cmd, "-fsanitize=address");
	} else {
		cmd_append(&cmd, "-nodefaultlibs");
	}

	if (debug) {
		cmd_append(&cmd, "-g", "-DDEBUG");
	} else {
		cmd_append(&cmd, "-O3", "-DRELEASE");
	}

	if (debug) {
		// Compile game lib
		size_t cmd_checkpoint = cmd.count;

		const char *source = SRC_FOLDER"/sdl/build_game_dlib.c";
		char *target = temp_sprintf(BUILD_FOLDER"/dlib-%s.sdl%s", NAME, dlib_extension);
		char *target_tmp = temp_sprintf(BUILD_FOLDER"/dlib-tmp-%s.sdl%s", NAME, dlib_extension);

		cmd_append(&cmd, "-std=c99", "-shared", "-o", target_tmp, source);

		#if defined(__linux__)
		{
			cmd_append(&cmd, "-fPIC");
		}
		#endif

		if (force || needs_rebuild(target, game_deps, game_deps_count) || needs_rebuild1(target, source)) {
			if (!cmd_run(&cmd, .dont_reset = true)) return_defer(false);
			remove(target);
			rename(target_tmp, target);
		}

		cmd.count = cmd_checkpoint;
		cmd_append(&cmd, temp_sprintf("-DGAME_DLIB_PATH=\"%s\"", target));
	}

	const char *mode = debug ? "debug" : "release";
	char *target = temp_sprintf(BUILD_FOLDER"/%s.%s.sdl%s", NAME, mode, extension);
	const char *source = SRC_FOLDER"/sdl/build_entrypoint.c";

	cmd_append(&cmd, "-std=c99", "-o", target, source);

	if (force || needs_rebuild(target, game_deps, game_deps_count)) {
		cmd_run(&cmd, 0);
	}

defer:
	cmd_free(cmd);
	return result;
}

static bool build_fuzzer(bool force, File_Paths *dependencies) {
	bool result = true;
	Cmd cmd = {0};

    size_t game_deps_start = dependencies->count;
	if (!read_recursive_dir(SRC_FOLDER"/fuzz", dependencies)) return_defer(false);
	if (!read_nonrecursive_dir(SRC_FOLDER, dependencies)) return_defer(false);
	if (!read_recursive_dir(SRC_FOLDER"/msk", dependencies)) return_defer(false);
	const char **game_deps = dependencies->items + game_deps_start;
	size_t game_deps_count = dependencies->count - game_deps_start;

	cmd_append(&cmd, CC, CWARNINGS, "-fenable-matrix", "-I./third_party/include");

	const char *extension = "";

	#if defined(_WIN32)
	{
		extension = ".exe";
		cmd_append(&cmd, "-lUser32", "-Wl,/INCREMENTAL:NO");
	}
	#elif defined(__linux__)
	{
		cmd_append(&cmd, "-lc", "-lm");
	}
	#endif

	char *target = temp_sprintf(BUILD_FOLDER"/fuzzer%s", extension);
	const char *source = SRC_FOLDER"/fuzz/fuzz_game.c";

	cmd_append(&cmd, "-fsanitize=fuzzer,address", "-std=c99", "-o", target, source);

	if (force || needs_rebuild(target, game_deps, game_deps_count)) {
		cmd_run(&cmd, 0);
	}

defer:
	cmd_free(cmd);
	return result;
}

static bool starts_with(const char *s1, const char *s2, const char **out_after) {
	size_t len = strlen(s2);

	if (strncmp(s1, s2, len) == 0) {
		if (out_after) {
			*out_after = s1 + len;
		}
		return true;
	}
	return false;
}

static bool same_folder(const char *file, const char *folder) {
	const char *file_name = 0;
	if (!starts_with(file, folder, &file_name)) {	
		return false;
	}
	if (strchr(file_name, '/') != 0 || strchr(file_name, '\\') != 0) {
		return false;
	}
	return true;
}
