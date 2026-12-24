// OpenEXR pictures, read with tinyexr (vendor/tinyexr). Gives RGBA pixels of
// 16-bit or 32-bit floats. Unlike LÖVE this also reads tiled files, files whose
// channels have different types, and grey ones.
#define TINYEXR_IMPLEMENTATION
#include "tinyexr/tinyexr.h"
#include <cstring>

namespace {

/// Which of R, G, B, A a channel is; 4 for grey, -1 for anything else.
int place(const char *name) {
	const char *found = strchr("RGBAY", name[0]);
	return name[0] && !name[1] && found ? int(found - "RGBAY") : -1;
}

template <typename T> struct Out {
	T *to;
	int w, h;
	void put(int x, int y, int c, T v) {
		if (x < 0 || y < 0 || x >= w || y >= h) return;
		T *p = to + (size_t(y) * w + x) * 4;
		if (c == 4) p[0] = p[1] = p[2] = v; else p[c] = v;
	}
	void fill(T one) { for (size_t i = 0; i < size_t(w) * h; i++) to[i * 4 + 3] = one; }
	void channel(const EXRHeader &head, const EXRImage &im, int k, int c) {
		if (im.images) {
			const T *from = reinterpret_cast<const T *>(im.images[k]);
			for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) put(x, y, c, from[size_t(y) * w + x]);
			return;
		}
		for (int t = 0; t < im.num_tiles; t++) {
			const EXRTile &tile = im.tiles[t];
			if (tile.level_x || tile.level_y) continue;
			const T *from = reinterpret_cast<const T *>(tile.images[k]);
			for (int y = 0; y < tile.height; y++) for (int x = 0; x < tile.width; x++)
				put(tile.offset_x * head.tile_size_x + x, tile.offset_y * head.tile_size_y + y, c, from[size_t(y) * head.tile_size_x + x]);
		}
	}
};

}

/// Decode `n` bytes. Returns pixels to free(), or null. `wide` is the bytes of one number.
extern "C" void *b2d_exr_read(const unsigned char *p, size_t n, int *w, int *h, int *wide) {
	EXRVersion version;
	if (ParseEXRVersionFromMemory(&version, p, n) != TINYEXR_SUCCESS || version.multipart || version.non_image) return nullptr;
	EXRHeader head;
	InitEXRHeader(&head);
	const char *err = nullptr;
	if (ParseEXRHeaderFromMemory(&head, &version, p, n, &err) != TINYEXR_SUCCESS) {
		FreeEXRErrorMessage(err);
		return nullptr;
	}
	bool half = true, any = false;
	for (int i = 0; i < head.num_channels; i++) if (place(head.channels[i].name) >= 0) {
		any = true;
		half = half && head.pixel_types[i] == TINYEXR_PIXELTYPE_HALF;
	}
	// tinyexr can only turn halves into floats.
	for (int i = 0; i < head.num_channels; i++)
		head.requested_pixel_types[i] = !half && head.pixel_types[i] == TINYEXR_PIXELTYPE_HALF ? TINYEXR_PIXELTYPE_FLOAT : head.pixel_types[i];
	for (int i = 0; i < head.num_channels; i++) if (place(head.channels[i].name) >= 0 && head.pixel_types[i] == TINYEXR_PIXELTYPE_UINT) any = false;
	EXRImage im;
	InitEXRImage(&im);
	void *out = nullptr;
	if (any && LoadEXRImageFromMemory(&im, &head, p, n, &err) == TINYEXR_SUCCESS) {
		*w = im.width, *h = im.height, *wide = half ? 2 : 4;
		if (im.width > 0 && im.height > 0 && im.width <= 32768 && im.height <= 32768)
			out = calloc(size_t(im.width) * im.height, 4 * *wide);
		if (out) {
			Out<unsigned short> small { static_cast<unsigned short *>(out), im.width, im.height };
			Out<float> large { static_cast<float *>(out), im.width, im.height };
			if (half) small.fill(0x3C00); else large.fill(1.0f);
			for (int i = 0; i < head.num_channels; i++) {
				int c = place(head.channels[i].name);
				if (c < 0) continue;
				if (half) small.channel(head, im, i, c); else large.channel(head, im, i, c);
			}
		}
		FreeEXRImage(&im);
	} else FreeEXRErrorMessage(err);
	FreeEXRHeader(&head);
	return out;
}
