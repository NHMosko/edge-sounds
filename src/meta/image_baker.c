#include "../msk/defines.h"
#include "../msk/math.h"
#include <stdio.h>

#ifdef __linux__
#include "../sdl/linux_impl.h"
#else
#include "../sdl/windows_impl.h"
#endif

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define STB_IMAGE_RESIZE_STATIC
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize.h"

#define NOB_IMPLEMENTATION
#define NOBDEF static
#include "../../nob.h"

#define MAX_EXPECTED_SIZE 4096

#define ASSETS_FOLDER "./assets"
#define IMAGE_GAP 4//px

typedef struct {
	int width;
	int height;
	int channels;
	u8 *data;
} Image;

i32 closest_power_of_two(i32 target) {
	i32 current = 32;
	while (current < target) {
		current *= 2;
	}
	return current;
}

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "No files provided :(\n");
		return 1;
	}
	nob_shift(argv, argc);
	char *out_path = nob_shift(argv, argc);
	char *spritesheet = nob_shift(argv, argc);

	const u32 image_count = argc;
	Image *images = calloc(image_count, sizeof(*images));
	Image out_img = {
		.channels = 4,
	};

	Nob_String_Builder sb_s = {0};
	nob_sb_appendf(&sb_s, "#ifndef _DATA_%s_GEN_H\n#define _DATA_%s_GEN_H\n\n", spritesheet, spritesheet);
	nob_sb_appendf(&sb_s, "#include \"msk/sprite.h\"\n\n"); 
	nob_sb_appendf(&sb_s, "#include \"msk/assets.h\"\n\n"); 

	for (i32 i = 0; i < argc ; i++) {
		printf("- Image: %s\n", argv[i]);
		Image img = {0};
		img.data = stbi_load(argv[i], &img.width, &img.height, &img.channels, 0);
		Assert(img.channels == 3 || img.channels == 4);
		if (img.data == NULL) {
			printf("Error in loading the image\n");
			exit(1);
		}
		if (img.height > out_img.height) {
			out_img.height = img.height;
		}
		out_img.width += img.width + IMAGE_GAP;
		images[i] = img;
	}

	out_img.width -= IMAGE_GAP;

	out_img.width = closest_power_of_two(out_img.width);
	out_img.height = closest_power_of_two(out_img.height);
	if (out_img.width > MAX_EXPECTED_SIZE || out_img.height > MAX_EXPECTED_SIZE) {
		printf("WARNING: image bigger than MAX_EXPECTED_SIZE (%dx%d)\n", out_img.width, out_img.height);
	}
	out_img.data = calloc(out_img.width * out_img.height * out_img.channels, sizeof(*out_img.data));

	vec2 out_size = vec2_n(out_img.width, out_img.height);

	// Go again through array of images and write them to final texture
	i32 current_byte = 0;
	for (i32 i = 0; i < image_count; i++) {
		Image img = images[i];
		u32 pixel_count = img.height * img.width;
		bool pixels[pixel_count];
		u32 next_pixel = 0;
		if (img.data) {
			for (i32 y = 0; y < img.height; y++) {
				i32 alpha_offset = 0;
				for (i32 src_byte = 0; src_byte < img.width * img.channels; src_byte++) {
					// RGBARGBA
					i32 out_byte = src_byte + current_byte + alpha_offset;
					out_img.data[y*out_img.width*out_img.channels + out_byte] = img.data[y * img.width*img.channels + src_byte];
					if (img.channels == 3 && src_byte % 3 == 2) {
						out_byte++;
						out_img.data[y*out_img.width*out_img.channels + out_byte] = 255;
						alpha_offset++;
					}
					if (img.channels == 4 && src_byte % 4 == 3) {
						pixels[next_pixel] = img.data[y * img.width*img.channels + src_byte] > 120 ? true : false;  
						next_pixel++;
					}
				}
			}

			char *sprite_name = nob_temp_file_name(argv[i]);
			*strrchr(sprite_name, '.') = 0;

			vec2 coords = vec2_n((u32)(current_byte/out_img.channels), 0) / out_size;
			vec2 size = vec2_n(img.width, img.height) / out_size;
			vec2 pix_size = vec2_n(img.width, img.height) / img.height;

			nob_sb_appendf(&sb_s, 
				"static const bool sprite_%s_pixels[] = {",
				sprite_name
			);
			for (u32 i = 0; i < pixel_count; i++) {
				nob_sb_appendf(&sb_s, "%d,", pixels[i]);
			}
			nob_sb_appendf(&sb_s, "};\n");


			nob_sb_appendf(&sb_s, 
				"static const RenderSprite sprite_%s = {.spritesheet = A_SS_%s, \
.coords = (vec2){%.12f, %.12f}, \
.size = (vec2){%.12f, %.12f}, \
.pix_size = (vec2){%.12f, %.12f}, \
.pixels = sprite_%s_pixels, \
.pixel_count = %d, \
};\n", 
				sprite_name, spritesheet,
				coords.x, coords.y, 
				size.x, size.y,
				pix_size.x, pix_size.y,
				sprite_name, pixel_count
			);


			current_byte += img.width * out_img.channels + IMAGE_GAP * out_img.channels;
		}
	}

	nob_sb_appendf(&sb_s, "\n#endif\n");
	nob_write_entire_file(nob_temp_sprintf("src/_data_spritesheet_%s.gen.h", spritesheet), sb_s.items, sb_s.count);
	stbi_write_png(out_path, out_img.width, out_img.height, out_img.channels, out_img.data, out_img.width * out_img.channels);
	printf("Output %s W: %dpx H: %dpx\n", out_path, out_img.width, out_img.height);
	return 0;
}
