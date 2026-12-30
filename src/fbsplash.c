// Minimal framebuffer boot splash/status renderer for BaseOS.
//
//   fbsplash <progress 0-100>              full-screen static logo
//   fbsplash <progress 0-100|-1> <message> compact status pill overlay
//   fbsplash --bmp <path>                  centered 24/32-bit uncompressed BMP on #000000
//
// The mode follows the message, not a flag: with a message the renderer
// overlays a compact status surface and preserves every pixel outside it; with
// none it draws the full-screen logo used by the bootloader image and by the
// charger wait when POWER is accepted. Other runtime calls pass a message.
// -1 suppresses the pill's progress track (an action or error state).
//
// Unknown options are a hard error — see reject_options(). Text is crisp
// anti-aliased Lexend via freetype; if the font is missing it falls back to a
// built-in bitmap so boot never blocks.
//
// Panels that are mounted turned relative to how the device is held are handled
// by present(), which rotates a finished render onto the framebuffer. Every
// drawing routine below works in upright, as-held coordinates and knows nothing
// about orientation.
#include <ctype.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#define FONT_PATH "/usr/share/baseos/boot.ttf"

typedef struct {
	uint8_t rows[7];
} Glyph;

typedef struct {
	char c;
	Glyph g;
} GlyphMap;

// 5x7 bitmap font — fallback only (used when the TTF is unavailable).
static const GlyphMap glyphs[] = {
	{' ', {{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}}},
	{'.', {{0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c}}},
	{'0', {{0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e}}},
	{'1', {{0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e}}},
	{'A', {{0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}}},
	{'B', {{0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e}}},
	{'C', {{0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e}}},
	{'D', {{0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e}}},
	{'E', {{0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f}}},
	{'F', {{0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10}}},
	{'G', {{0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f}}},
	{'H', {{0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}}},
	{'I', {{0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e}}},
	{'J', {{0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0c}}},
	{'K', {{0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}}},
	{'L', {{0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f}}},
	{'M', {{0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11}}},
	{'N', {{0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}}},
	{'O', {{0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}}},
	{'P', {{0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10}}},
	{'Q', {{0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d}}},
	{'R', {{0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11}}},
	{'S', {{0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e}}},
	{'T', {{0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}}},
	{'U', {{0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}}},
	{'V', {{0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04}}},
	{'W', {{0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0a}}},
	{'X', {{0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11}}},
	{'Y', {{0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04}}},
	{'Z', {{0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f}}},
};

static const Glyph *glyph_for(char c) {
	c = (char)toupper((unsigned char)c);
	for (size_t i = 0; i < sizeof(glyphs) / sizeof(glyphs[0]); i++) {
		if (glyphs[i].c == c)
			return &glyphs[i].g;
	}
	return &glyphs[0].g;
}

static uint32_t make_pixel(struct fb_var_screeninfo *v, uint8_t r, uint8_t g, uint8_t b) {
	uint32_t pixel = 0;
	if (v->red.length && v->red.length <= 8 && v->red.offset < 32)
		pixel |= ((uint32_t)(r >> (8 - v->red.length))) << v->red.offset;
	if (v->green.length && v->green.length <= 8 && v->green.offset < 32)
		pixel |= ((uint32_t)(g >> (8 - v->green.length))) << v->green.offset;
	if (v->blue.length && v->blue.length <= 8 && v->blue.offset < 32)
		pixel |= ((uint32_t)(b >> (8 - v->blue.length))) << v->blue.offset;
	return pixel;
}

static void put_pixel(uint8_t *fb, struct fb_var_screeninfo *v, struct fb_fix_screeninfo *f, int x, int y, uint32_t pixel) {
	if (x < 0 || y < 0 || x >= (int)v->xres || y >= (int)v->yres)
		return;
	uint8_t *dst = fb + y * f->line_length + x * (v->bits_per_pixel / 8);
	switch (v->bits_per_pixel) {
		case 16: *(uint16_t *)dst = (uint16_t)pixel; break;
		case 24: dst[0] = pixel & 0xff; dst[1] = (pixel >> 8) & 0xff; dst[2] = (pixel >> 16) & 0xff; break;
		case 32: *(uint32_t *)dst = pixel; break;
	}
}

// Copy one rectangle between two buffers that share the framebuffer's stride.
static void blit_rect(uint8_t *dst, const uint8_t *src, struct fb_var_screeninfo *v,
                      struct fb_fix_screeninfo *f, int x, int y, int w, int h) {
	int bytes = v->bits_per_pixel / 8;
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > (int)v->xres) w = (int)v->xres - x;
	if (y + h > (int)v->yres) h = (int)v->yres - y;
	if (w <= 0 || h <= 0)
		return;
	for (int i = 0; i < h; i++) {
		size_t off = (size_t)(y + i) * f->line_length + (size_t)x * bytes;
		memcpy(dst + off, src + off, (size_t)w * bytes);
	}
}

static uint32_t get_pixel(uint8_t *fb, struct fb_var_screeninfo *v,
                          struct fb_fix_screeninfo *f, int x, int y) {
	uint8_t *src = fb + y * f->line_length + x * (v->bits_per_pixel / 8);
	switch (v->bits_per_pixel) {
		case 16: return *(uint16_t *)src;
		case 24: return (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16);
		case 32: return *(uint32_t *)src;
		default: return 0;
	}
}

static uint8_t pixel_channel(uint32_t pixel, struct fb_bitfield field) {
	if (!field.length || field.length >= 32 || field.offset >= 32)
		return 0;
	uint32_t mask = (1u << field.length) - 1u;
	uint32_t value = (pixel >> field.offset) & mask;
	return (uint8_t)((value * 255u + mask / 2u) / mask);
}

static void blend_pixel(uint8_t *fb, struct fb_var_screeninfo *v,
                        struct fb_fix_screeninfo *f, int x, int y,
                        int r, int g, int b, int alpha) {
	if (x < 0 || y < 0 || x >= (int)v->xres || y >= (int)v->yres || alpha <= 0)
		return;
	uint32_t under = get_pixel(fb, v, f, x, y);
	int ur = pixel_channel(under, v->red);
	int ug = pixel_channel(under, v->green);
	int ub = pixel_channel(under, v->blue);
	r = (r * alpha + ur * (255 - alpha)) / 255;
	g = (g * alpha + ug * (255 - alpha)) / 255;
	b = (b * alpha + ub * (255 - alpha)) / 255;
	put_pixel(fb, v, f, x, y, make_pixel(v, r, g, b));
}

static int inside_round_rect(double px, double py, int x, int y, int w, int h, int radius) {
	double cx = px < x + radius ? x + radius :
	            px > x + w - radius ? x + w - radius : px;
	double cy = py < y + radius ? y + radius :
	            py > y + h - radius ? y + h - radius : py;
	double dx = px - cx, dy = py - cy;
	return dx * dx + dy * dy <= (double)radius * radius;
}

static void round_rect(uint8_t *fb, struct fb_var_screeninfo *v,
                       struct fb_fix_screeninfo *f, int x, int y, int w, int h,
                       int radius, const int colour[3], int opacity) {
	for (int py = y; py < y + h; py++) {
		for (int px = x; px < x + w; px++) {
			int covered = 0;
			for (int sy = 0; sy < 2; sy++)
				for (int sx = 0; sx < 2; sx++)
					covered += inside_round_rect(
						px + (sx + 0.5) / 2.0,
						py + (sy + 0.5) / 2.0,
						x, y, w, h, radius);
			if (covered)
				blend_pixel(fb, v, f, px, py, colour[0], colour[1], colour[2],
				            opacity * covered / 4);
		}
	}
}

// Subtle vertical ground gradient (top slightly lighter than bottom).
static void bg_rgb(int y, int yres, uint8_t *r, uint8_t *g, uint8_t *b) {
	double t = yres > 1 ? (double)y / (yres - 1) : 0.0;
	*r = (uint8_t)(0x0C + t * (0x09 - 0x0C));
	*g = (uint8_t)(0x0F + t * (0x0B - 0x0F));
	*b = (uint8_t)(0x12 + t * (0x0D - 0x12));
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static double segment_dist2(double px, double py, double ax, double ay, double bx, double by) {
	double dx = bx - ax, dy = by - ay;
	double denom = dx * dx + dy * dy;
	double t = denom > 0 ? ((px - ax) * dx + (py - ay) * dy) / denom : 0;
	if (t < 0) t = 0;
	if (t > 1) t = 1;
	double ex = px - (ax + t * dx), ey = py - (ay + t * dy);
	return ex * ex + ey * ey;
}

// The bundled Lexend font does not contain U+2713. Draw that one status glyph
// ourselves so the frontend-ready state remains crisp and font-independent.
static void draw_check(uint8_t *fb, struct fb_var_screeninfo *v, struct fb_fix_screeninfo *f,
                       const int colour[3]) {
	int H = (int)v->yres, W = (int)v->xres;
	int size = clampi((int)(H * 0.065), 24, 80);
	double cx = W * 0.5, cy = H * 0.625;
	double ax = cx - size * 0.55, ay = cy - size * 0.02;
	double bx = cx - size * 0.13, by = cy + size * 0.38;
	double dx = cx + size * 0.62, dy = cy - size * 0.40;
	double radius = clampi((int)(size * 0.105), 3, 10);
	int minx = (int)(cx - size * 0.72), maxx = (int)(cx + size * 0.78);
	int miny = (int)(cy - size * 0.58), maxy = (int)(cy + size * 0.56);
	double r2 = radius * radius;

	// 3x3 supersampling keeps the diagonals smooth without another dependency.
	for (int y = miny; y <= maxy; y++) {
		for (int x = minx; x <= maxx; x++) {
			int covered = 0;
			for (int sy = 0; sy < 3; sy++) {
				for (int sx = 0; sx < 3; sx++) {
					double px = x + (sx + 0.5) / 3.0;
					double py = y + (sy + 0.5) / 3.0;
					if (segment_dist2(px, py, ax, ay, bx, by) <= r2 ||
					    segment_dist2(px, py, bx, by, dx, dy) <= r2)
						covered++;
				}
			}
			if (!covered)
				continue;
			int alpha = covered * 255 / 9;
			uint8_t br, bg, bb;
			bg_rgb(y, H, &br, &bg, &bb);
			int r = (colour[0] * alpha + br * (255 - alpha)) / 255;
			int g = (colour[1] * alpha + bg * (255 - alpha)) / 255;
			int b = (colour[2] * alpha + bb * (255 - alpha)) / 255;
			put_pixel(fb, v, f, x, y, make_pixel(v, r, g, b));
		}
	}
}

// --- freetype path ---------------------------------------------------------

static int ft_measure(FT_Face face, const char *s, int tracking) {
	int w = 0;
	for (; *s; s++) {
		if (FT_Load_Char(face, (unsigned char)*s, FT_LOAD_DEFAULT))
			continue;
		w += face->glyph->advance.x >> 6;
		if (s[1])
			w += tracking;
	}
	return w;
}

static void ft_draw(uint8_t *fb, struct fb_var_screeninfo *v, struct fb_fix_screeninfo *f,
                    FT_Face face, const char *s, int x, int baseline, int tracking,
                    int reveal_x, int ramp, const int dim[3], const int bright[3]) {
	int pen = x;
	for (; *s; s++) {
		if (FT_Load_Char(face, (unsigned char)*s, FT_LOAD_RENDER))
			continue;
		FT_Bitmap *bm = &face->glyph->bitmap;
		if (bm->pixel_mode == FT_PIXEL_MODE_GRAY && bm->buffer) {
			int gx = pen + face->glyph->bitmap_left;
			int gy = baseline - face->glyph->bitmap_top;
			unsigned stride = (unsigned)(bm->pitch < 0 ? -bm->pitch : bm->pitch);
			for (unsigned row = 0; row < bm->rows; row++) {
				unsigned src_row = bm->pitch < 0 ? (bm->rows - 1u - row) : row;
				for (unsigned col = 0; col < bm->width; col++) {
					unsigned a = bm->buffer[src_row * stride + col];
					if (!a)
						continue;
					int ax = gx + (int)col, ay = gy + (int)row;
					double t = ramp > 0 ? ((double)(reveal_x - ax)) / ramp + 0.5 : (ax <= reveal_x);
					if (t < 0) t = 0;
					if (t > 1) t = 1;
					int tr = dim[0] + (int)(t * (bright[0] - dim[0]));
					int tg = dim[1] + (int)(t * (bright[1] - dim[1]));
					int tb = dim[2] + (int)(t * (bright[2] - dim[2]));
					uint8_t br, bgc, bb;
					bg_rgb(ay, v->yres, &br, &bgc, &bb);
					int orr = (tr * a + br * (255 - a)) / 255;
					int org = (tg * a + bgc * (255 - a)) / 255;
					int orb = (tb * a + bb * (255 - a)) / 255;
					put_pixel(fb, v, f, ax, ay, make_pixel(v, orr, org, orb));
				}
			}
		}
		pen += face->glyph->advance.x >> 6;
		if (s[1])
			pen += tracking;
	}
}

static void ft_draw_overlay(uint8_t *fb, struct fb_var_screeninfo *v,
                            struct fb_fix_screeninfo *f, FT_Face face,
                            const char *s, int x, int baseline, int tracking,
                            const int colour[3]) {
	int pen = x;
	for (; *s; s++) {
		if (FT_Load_Char(face, (unsigned char)*s, FT_LOAD_RENDER))
			continue;
		FT_Bitmap *bm = &face->glyph->bitmap;
		if (bm->pixel_mode == FT_PIXEL_MODE_GRAY && bm->buffer) {
			int gx = pen + face->glyph->bitmap_left;
			int gy = baseline - face->glyph->bitmap_top;
			unsigned stride = (unsigned)(bm->pitch < 0 ? -bm->pitch : bm->pitch);
			for (unsigned row = 0; row < bm->rows; row++) {
				unsigned src_row = bm->pitch < 0 ? (bm->rows - 1u - row) : row;
				for (unsigned col = 0; col < bm->width; col++) {
					unsigned alpha = bm->buffer[src_row * stride + col];
					if (alpha)
						blend_pixel(fb, v, f, gx + (int)col, gy + (int)row,
						            colour[0], colour[1], colour[2], alpha);
				}
			}
		}
		pen += face->glyph->advance.x >> 6;
		if (s[1])
			pen += tracking;
	}
}

// --- bitmap fallback -------------------------------------------------------

static void bmp_text(uint8_t *fb, struct fb_var_screeninfo *v, struct fb_fix_screeninfo *f,
                     int x, int y, const char *text, int scale, uint32_t pixel) {
	for (const char *p = text; *p; p++, x += 6 * scale) {
		const Glyph *g = glyph_for(*p);
		for (int row = 0; row < 7; row++)
			for (int col = 0; col < 5; col++)
				if (g->rows[row] & (1 << (4 - col)))
					for (int sy = 0; sy < scale; sy++)
						for (int sx = 0; sx < scale; sx++)
							put_pixel(fb, v, f, x + col * scale + sx, y + row * scale + sy, pixel);
	}
}

// --- what lies under the pill ------------------------------------------------

static const char *under_path;

#define UNDER_MAGIC "BOSPILL1"

typedef struct {
	char magic[8];
	uint32_t xres, yres, bpp;
	int32_t x, y, w, h;
} UnderHeader;

static void pack_rect(uint8_t *packed, uint8_t *buf, const struct fb_var_screeninfo *v,
                      const struct fb_fix_screeninfo *f, int x, int y, int w, int h, int to_packed) {
	size_t bytes = v->bits_per_pixel / 8, row = (size_t)w * bytes;
	for (int i = 0; i < h; i++) {
		size_t off = (size_t)(y + i) * f->line_length + (size_t)x * bytes;
		if (to_packed)
			memcpy(packed + i * row, buf + off, row);
		else
			memcpy(buf + off, packed + i * row, row);
	}
}

static int rect_equals(const uint8_t *buf, const struct fb_var_screeninfo *v,
                       const struct fb_fix_screeninfo *f, int x, int y, int w, int h,
                       const uint8_t *packed) {
	size_t bytes = v->bits_per_pixel / 8, row = (size_t)w * bytes;
	for (int i = 0; i < h; i++)
		if (memcmp(buf + (size_t)(y + i) * f->line_length + (size_t)x * bytes,
		           packed + i * row, row))
			return 0;
	return 1;
}

static uint8_t *under_load(const struct fb_var_screeninfo *v, UnderHeader *hdr) {
	if (!under_path)
		return NULL;
	FILE *fp = fopen(under_path, "rb");
	if (!fp)
		return NULL;
	uint8_t *pixels = NULL;
	if (fread(hdr, sizeof(*hdr), 1, fp) == 1 &&
	    !memcmp(hdr->magic, UNDER_MAGIC, sizeof(hdr->magic)) &&
	    hdr->xres == v->xres && hdr->yres == v->yres && hdr->bpp == v->bits_per_pixel &&
	    hdr->x >= 0 && hdr->y >= 0 && hdr->w > 0 && hdr->h > 0 &&
	    hdr->w <= (int)v->xres - hdr->x && hdr->h <= (int)v->yres - hdr->y) {
		size_t len = (size_t)hdr->w * hdr->h * (v->bits_per_pixel / 8) * 2;
		pixels = malloc(len);
		if (pixels && fread(pixels, 1, len, fp) != len) {
			free(pixels);
			pixels = NULL;
		}
	}
	fclose(fp);
	return pixels;
}

static void under_save(const struct fb_var_screeninfo *v, int x, int y, int w, int h,
                       const uint8_t *under, const uint8_t *drawn) {
	if (!under_path)
		return;
	unlink(under_path);
	if (!under || !drawn)
		return;
	char tmp[256];
	if (snprintf(tmp, sizeof(tmp), "%s.tmp", under_path) >= (int)sizeof(tmp))
		return;
	FILE *fp = fopen(tmp, "wb");
	if (!fp)
		return;
	UnderHeader hdr;
	memset(&hdr, 0, sizeof(hdr));
	memcpy(hdr.magic, UNDER_MAGIC, sizeof(hdr.magic));
	hdr.xres = v->xres;
	hdr.yres = v->yres;
	hdr.bpp = v->bits_per_pixel;
	hdr.x = x; hdr.y = y; hdr.w = w; hdr.h = h;
	size_t len = (size_t)w * h * (v->bits_per_pixel / 8);
	int ok = fwrite(&hdr, sizeof(hdr), 1, fp) == 1 &&
	         fwrite(under, 1, len, fp) == len && fwrite(drawn, 1, len, fp) == len;
	ok = fclose(fp) == 0 && ok;
	if (!ok || rename(tmp, under_path) != 0)
		unlink(tmp);
}

static void render_pill(uint8_t *fb, struct fb_var_screeninfo *vp,
                        struct fb_fix_screeninfo *fp, int prog, const char *msg) {
	struct fb_var_screeninfo v = *vp;
	struct fb_fix_screeninfo f = *fp;
	int W = (int)v.xres, H = (int)v.yres;
	if (!msg || !msg[0])
		msg = "WORKING";

	const int border[3] = {0x5D, 0x68, 0x6D};
	const int panel[3] = {0x13, 0x18, 0x1B};
	const int track[3] = {0x32, 0x3B, 0x40};
	const int text[3] = {0xEA, 0xF0, 0xF0};
	const int accent[3] = {0xB9, 0xC8, 0xC8};
	int show_progress = prog >= 0;

	FT_Library lib;
	FT_Face face;
	int have_ft = 0;
	int font_size = clampi((int)(H * 0.038), 15, 26);
	int tracking = clampi(font_size / 14, 1, 2);
	int text_width = 0;
	if (!FT_Init_FreeType(&lib)) {
		if (!FT_New_Face(lib, FONT_PATH, 0, &face)) {
			have_ft = 1;
			while (font_size > 12) {
				FT_Set_Pixel_Sizes(face, 0, font_size);
				text_width = ft_measure(face, msg, tracking);
				if (text_width <= W - 72)
					break;
				font_size--;
			}
		} else {
			FT_Done_FreeType(lib);
		}
	}
	if (!have_ft) {
		font_size = W < 600 ? 2 : 3;
		tracking = 0;
		text_width = (int)strlen(msg) * 6 * font_size - font_size;
	}

	int pad_x = clampi((int)(font_size * 1.05), 18, 30);
	int pill_width = clampi(text_width + pad_x * 2, W * 2 / 5, W - 32);
	int pill_height = clampi(have_ft ? font_size * 3 : font_size * 18, 48, 74);
	int pill_x = (W - pill_width) / 2;
	int pill_y = H - pill_height - clampi(H / 12, 34, 64);
	int radius = pill_height / 2;

	int box_x = clampi(pill_x - 1, 0, W - 1), box_y = clampi(pill_y - 1, 0, H - 1);
	int box_w = clampi(pill_width + 2, 1, W - box_x);
	int box_h = clampi(pill_height + 2, 1, H - box_y);
	size_t map_len = f.smem_len ? f.smem_len : (size_t)f.line_length * v.yres;
	UnderHeader old;
	uint8_t *old_pixels = under_load(&v, &old);
	uint8_t *canvas = malloc(map_len);
	if (canvas) {
		blit_rect(canvas, fb, &v, &f, box_x, box_y, box_w, box_h);
		if (old_pixels)
			blit_rect(canvas, fb, &v, &f, old.x, old.y, old.w, old.h);
	} else {
		canvas = fb;
	}

	size_t old_len = old_pixels ? (size_t)old.w * old.h * (v.bits_per_pixel / 8) : 0;
	if (old_pixels && rect_equals(canvas, &v, &f, old.x, old.y, old.w, old.h,
	                              old_pixels + old_len))
		pack_rect(old_pixels, canvas, &v, &f, old.x, old.y, old.w, old.h, 0);
	else if (old_pixels) {
		free(old_pixels);
		old_pixels = NULL;
	}

	size_t box_len = (size_t)box_w * box_h * (v.bits_per_pixel / 8);
	uint8_t *under = under_path ? malloc(box_len * 2) : NULL;
	if (under)
		pack_rect(under, canvas, &v, &f, box_x, box_y, box_w, box_h, 1);

	round_rect(canvas, &v, &f, pill_x, pill_y, pill_width, pill_height,
	           radius, border, 245);
	round_rect(canvas, &v, &f, pill_x + 1, pill_y + 1,
	           pill_width - 2, pill_height - 2, radius - 1, panel, 246);

	int progress_height = clampi(pill_height / 18, 3, 4);
	int progress_x = pill_x + pad_x;
	int progress_width = pill_width - pad_x * 2;
	int progress_y = pill_y + pill_height - clampi(pill_height / 5, 9, 13);
	if (show_progress) {
		int progress_radius = progress_height / 2;
		round_rect(canvas, &v, &f, progress_x, progress_y,
		           progress_width, progress_height, progress_radius, track, 255);
		int fill_width = progress_width * clampi(prog, 0, 100) / 100;
		if (fill_width > 0)
			round_rect(canvas, &v, &f, progress_x, progress_y,
			           fill_width, progress_height, progress_radius, accent, 255);
	}

	if (have_ft) {
		FT_Set_Pixel_Sizes(face, 0, font_size);
		int tx = pill_x + (pill_width - text_width) / 2;
		int content_bottom = show_progress ? progress_y - 2 : pill_y + pill_height;
		int baseline = pill_y + (content_bottom - pill_y) / 2 + font_size * 3 / 8;
		ft_draw_overlay(canvas, &v, &f, face, msg, tx, baseline, tracking, text);
		FT_Done_Face(face);
		FT_Done_FreeType(lib);
	} else {
		int tx = pill_x + (pill_width - text_width) / 2;
		int content_bottom = show_progress ? progress_y - 2 : pill_y + pill_height;
		int ty = pill_y + (content_bottom - pill_y - 7 * font_size) / 2;
		bmp_text(canvas, &v, &f, tx, ty, msg, font_size,
		         make_pixel(&v, text[0], text[1], text[2]));
	}

	if (under)
		pack_rect(under + box_len, canvas, &v, &f, box_x, box_y, box_w, box_h, 1);
	under_save(&v, box_x, box_y, box_w, box_h, under, under ? under + box_len : NULL);
	free(under);

	if (canvas != fb) {
		if (old_pixels)
			blit_rect(fb, canvas, &v, &f, old.x, old.y, old.w, old.h);
		blit_rect(fb, canvas, &v, &f, box_x, box_y, box_w, box_h);
		free(canvas);
	}
	free(old_pixels);
}

static void render(uint8_t *fb, struct fb_var_screeninfo *vp, struct fb_fix_screeninfo *fp, int prog, const char *msg) {
	struct fb_var_screeninfo v = *vp;
	struct fb_fix_screeninfo f = *fp;
	int W = (int)v.xres, H = (int)v.yres;

	for (int y = 0; y < H; y++) {
		uint8_t r, g, b;
		bg_rgb(y, H, &r, &g, &b);
		uint32_t px = make_pixel(&v, r, g, b);
		for (int x = 0; x < W; x++)
			put_pixel(fb, &v, &f, x, y, px);
	}

	const int dim[3] = {0x33, 0x3B, 0x40};
	const int bright[3] = {0xEA, 0xF0, 0xF0};
	const int msgcol[3] = {0x7C, 0x8A, 0x8A};

	FT_Library lib;
	FT_Face face;
	int have_ft = 0;
	if (!FT_Init_FreeType(&lib)) {
		if (!FT_New_Face(lib, FONT_PATH, 0, &face))
			have_ft = 1;
		else
			FT_Done_FreeType(lib);
	}

	if (have_ft) {
		int size = clampi((int)(H * 0.085), 18, 200);
		FT_Set_Pixel_Sizes(face, 0, size);
		int tracking = (int)(size * 0.34);
		int wordw = ft_measure(face, "BASE OS", tracking);
		int wx = (W - wordw) / 2;
		int baseline = (int)(H * 0.44 + size * 0.35);
		int ramp = clampi((int)(size * 0.55), 1, 400);
		int firstw = ft_measure(face, "B", 0);
		int reveal_start = wx + firstw + ramp / 2;
		int reveal_end = wx + wordw + ramp / 2;
		int reveal_x = reveal_start + (int)((double)prog / 100.0 * (reveal_end - reveal_start));
		ft_draw(fb, &v, &f, face, "BASE OS", wx, baseline, tracking, reveal_x, ramp, dim, bright);

		if (msg && strcmp(msg, "\xE2\x9C\x93") == 0) {
			draw_check(fb, &v, &f, msgcol);
		} else if (msg) {
			int ms = clampi((int)(H * 0.045), 12, 80);
			FT_Set_Pixel_Sizes(face, 0, ms);
			int mt = (int)(ms * 0.12);
			int mw = ft_measure(face, msg, mt);
			int mx = (W - mw) / 2;
			int mb = (int)(H * 0.63 + ms * 0.35);
			ft_draw(fb, &v, &f, face, msg, mx, mb, mt, W + 999, 1, msgcol, msgcol);
		}
	} else {
		int scale = W < 600 ? 4 : 5;
		int tw = (int)strlen("BASE OS") * 6 * scale - scale;
		bmp_text(fb, &v, &f, (W - tw) / 2, (int)(H * 0.42), "BASE OS", scale, make_pixel(&v, 0xEA, 0xF0, 0xF0));
		if (msg && strcmp(msg, "\xE2\x9C\x93") == 0) {
			draw_check(fb, &v, &f, msgcol);
		} else if (msg) {
			int ms = W < 600 ? 2 : 3;
			int mw = (int)strlen(msg) * 6 * ms - ms;
			bmp_text(fb, &v, &f, (W - mw) / 2, (int)(H * 0.60), msg, ms, make_pixel(&v, 0x7C, 0x8A, 0x8A));
		}
	}

	if (have_ft) {
		FT_Done_Face(face);
		FT_Done_FreeType(lib);
	}
}

// --- panel rotation --------------------------------------------------------

static int rotation_swaps_axes(int rot) { return rot == 90 || rot == 270; }

static int normalise_rotation(int rot) {
	rot %= 360;
	if (rot < 0)
		rot += 360;
	return rot == 90 || rot == 180 || rot == 270 ? rot : 0;
}

static void logical_geometry(const struct fb_var_screeninfo *pv,
                             const struct fb_fix_screeninfo *pf, int rot,
                             struct fb_var_screeninfo *lv,
                             struct fb_fix_screeninfo *lf) {
	*lv = *pv;
	*lf = *pf;
	if (rotation_swaps_axes(rot)) {
		lv->xres = pv->yres;
		lv->yres = pv->xres;
	}
	lv->xres_virtual = lv->xres;
	lv->yres_virtual = lv->yres;
	lf->line_length = lv->xres * (pv->bits_per_pixel / 8);
	lf->smem_len = lf->line_length * lv->yres;
}

static void rotate_point(int rot, int lw, int lh, int lx, int ly, int *px, int *py) {
	switch (rot) {
		case 90:  *px = ly;              *py = lw - 1 - lx; break;
		case 180: *px = lw - 1 - lx;     *py = lh - 1 - ly; break;
		case 270: *px = lh - 1 - ly;     *py = lx;          break;
		default:  *px = lx;              *py = ly;          break;
	}
}

static void rotate_blit(uint8_t *fb, const struct fb_var_screeninfo *pv,
                        const struct fb_fix_screeninfo *pf, uint8_t *lbuf,
                        const struct fb_var_screeninfo *lv,
                        const struct fb_fix_screeninfo *lf, int rot, int to_fb) {
	size_t bytes = pv->bits_per_pixel / 8;
	int lw = (int)lv->xres, lh = (int)lv->yres;
	for (int ly = 0; ly < lh; ly++) {
		uint8_t *lrow = lbuf + (size_t)ly * lf->line_length;
		for (int lx = 0; lx < lw; lx++) {
			int px, py;
			rotate_point(rot, lw, lh, lx, ly, &px, &py);
			if (px < 0 || py < 0 || px >= (int)pv->xres || py >= (int)pv->yres)
				continue;
			uint8_t *p = fb + (size_t)py * pf->line_length + (size_t)px * bytes;
			uint8_t *l = lrow + (size_t)lx * bytes;
			if (to_fb)
				memcpy(p, l, bytes);
			else
				memcpy(l, p, bytes);
		}
	}
}

// --- uncompressed 24/32-bit BMP renderer -----------------------------------

static uint16_t bmp_u16_le(const uint8_t *p) {
	return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t bmp_u32_le(const uint8_t *p) {
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int present_bmp(uint8_t *fb, struct fb_var_screeninfo *v,
                       struct fb_fix_screeninfo *f, int rot, const char *path) {
	FILE *fp = fopen(path, "rb");
	if (!fp)
		return 1;
	uint8_t hdr[54];
	if (fread(hdr, 1, sizeof(hdr), fp) != sizeof(hdr) || hdr[0] != 'B' || hdr[1] != 'M') {
		fclose(fp);
		return 1;
	}
	uint32_t data_off = bmp_u32_le(hdr + 10);
	uint32_t dib_size = bmp_u32_le(hdr + 14);
	int32_t bw = (int32_t)bmp_u32_le(hdr + 18);
	int32_t bh_signed = (int32_t)bmp_u32_le(hdr + 22);
	uint16_t planes = bmp_u16_le(hdr + 26);
	uint16_t bpp = bmp_u16_le(hdr + 28);
	uint32_t comp = bmp_u32_le(hdr + 30);
	if (dib_size < 40 || planes != 1 || comp != 0 || (bpp != 24 && bpp != 32) ||
	    bw <= 0 || bw > 4096 || bh_signed == 0 || bh_signed < -4096 || bh_signed > 4096 ||
	    data_off < 54) {
		fclose(fp);
		return 1;
	}
	int top_down = bh_signed < 0;
	int32_t bh = top_down ? -bh_signed : bh_signed;
	if (fseek(fp, (long)data_off, SEEK_SET) != 0) {
		fclose(fp);
		return 1;
	}

	struct fb_var_screeninfo lv = *v;
	struct fb_fix_screeninfo lf = *f;
	uint8_t *canvas = fb;
	if (rot) {
		logical_geometry(v, f, rot, &lv, &lf);
		canvas = malloc(lf.smem_len);
		if (!canvas) {
			canvas = fb;
			lv = *v;
			lf = *f;
			rot = 0;
		}
	}

	if (under_path)
		unlink(under_path);

	int W = (int)lv.xres, H = (int)lv.yres;
	uint32_t black = make_pixel(&lv, 0, 0, 0);
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
			put_pixel(canvas, &lv, &lf, x, y, black);

	size_t src_bpp = (size_t)(bpp / 8);
	size_t row_stride = ((size_t)bw * src_bpp + 3u) & ~3u;
	uint8_t *row_buf = malloc(row_stride);
	if (!row_buf) {
		if (canvas != fb)
			free(canvas);
		fclose(fp);
		return 1;
	}

	int ox = (W - (int)bw) / 2;
	int oy = (H - (int)bh) / 2;
	for (int32_t r = 0; r < bh; r++) {
		if (fread(row_buf, 1, row_stride, fp) != row_stride)
			break;
		int dy = oy + (top_down ? (int)r : (int)(bh - 1 - r));
		if (dy < 0 || dy >= H)
			continue;
		for (int32_t c = 0; c < bw; c++) {
			int dx = ox + (int)c;
			if (dx < 0 || dx >= W)
				continue;
			const uint8_t *p = row_buf + (size_t)c * src_bpp;
			put_pixel(canvas, &lv, &lf, dx, dy, make_pixel(&lv, p[2], p[1], p[0]));
		}
	}

	free(row_buf);
	fclose(fp);

	if (canvas != fb) {
		rotate_blit(fb, v, f, canvas, &lv, &lf, rot, 1);
		free(canvas);
	}
	return 0;
}

static void present(uint8_t *fb, struct fb_var_screeninfo *v,
                    struct fb_fix_screeninfo *f, int rot, int prog,
                    const char *msg, int pill) {
	struct fb_var_screeninfo lv;
	struct fb_fix_screeninfo lf;
	uint8_t *canvas = fb;

	if (rot) {
		logical_geometry(v, f, rot, &lv, &lf);
		canvas = malloc(lf.smem_len);
		if (canvas) {
			if (pill)
				rotate_blit(fb, v, f, canvas, &lv, &lf, rot, 0);
		} else {
			canvas = fb;
			rot = 0;
		}
	}

	if (pill) {
		render_pill(canvas, rot ? &lv : v, rot ? &lf : f, prog, msg);
	} else {
		if (under_path)
			unlink(under_path);
		render(canvas, rot ? &lv : v, rot ? &lf : f, prog, msg);
	}

	if (canvas != fb) {
		rotate_blit(fb, v, f, canvas, &lv, &lf, rot, 1);
		free(canvas);
	}
}

static int reject_options(int argc, char **argv) {
	for (int i = 1; i < argc; i++)
		if (argv[i][0] == '-' && argv[i][1] == '-')
			return 1;
	return 0;
}

#ifdef FBSPLASH_TEST
#include <arpa/inet.h>
int main(int argc, char **argv) {
	int bmp_mode = (argc >= 3 && strcmp(argv[1], "--bmp") == 0 && argv[2][0] != '\0');
	if (!bmp_mode && reject_options(argc, argv)) {
		fprintf(stderr, "fbsplash: no options are accepted\n");
		return 2;
	}
	int prog = (!bmp_mode && argc > 1) ? atoi(argv[1]) : 0;
	const char *msg = (!bmp_mode && argc > 2 && argv[2][0]) ? argv[2] : NULL;
	int pill = msg != NULL;
	prog = pill && prog < 0 ? -1 : clampi(prog, 0, 100);
	const char *out = argc > 3 ? argv[3] : "/out/render.ppm";
	int W = argc > 4 ? atoi(argv[4]) : 640;
	int H = argc > 5 ? atoi(argv[5]) : 480;
	int rot = normalise_rotation(argc > 6 ? atoi(argv[6]) : 0);
	W = clampi(W, 64, 4096);
	H = clampi(H, 64, 4096);

	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	memset(&v, 0, sizeof(v));
	memset(&f, 0, sizeof(f));
	v.xres = W; v.yres = H; v.bits_per_pixel = 32;
	v.red.offset = 16; v.red.length = 8;
	v.green.offset = 8; v.green.length = 8;
	v.blue.offset = 0; v.blue.length = 8;
	f.line_length = W * 4;
	f.smem_len = f.line_length * H;

	char under[4096];
	snprintf(under, sizeof(under), "%s.under", out);
	if (!getenv("FBSPLASH_TEST_NO_UNDER"))
		under_path = under;

	uint8_t *fb = calloc(1, f.smem_len);
	if (bmp_mode) {
		if (present_bmp(fb, &v, &f, rot, argv[2]) != 0) {
			free(fb);
			return 1;
		}
	} else {
		if (pill)
			present(fb, &v, &f, rot, 100, NULL, 0);
		present(fb, &v, &f, rot, prog, msg, pill);
	}
	for (int i = 7; i + 1 < argc; i += 2) {
		int next = atoi(argv[i]);
		const char *next_msg = argv[i + 1];
		present(fb, &v, &f, rot, next < 0 ? -1 : clampi(next, 0, 100),
		        next_msg[0] ? next_msg : NULL, next_msg[0] != 0);
	}
	unlink(under);

	FILE *fp = fopen(out, "wb");
	fprintf(fp, "P6\n%d %d\n255\n", W, H);
	for (int y = 0; y < H; y++) {
		for (int x = 0; x < W; x++) {
			uint32_t px = *(uint32_t *)(fb + y * f.line_length + x * 4);
			uint8_t rgb[3] = {(px >> 16) & 0xff, (px >> 8) & 0xff, px & 0xff};
			fwrite(rgb, 1, 3, fp);
		}
	}
	fclose(fp);
	free(fb);
	return 0;
}
#else
#include <linux/magic.h>
#include <sys/vfs.h>

static int panel_rotation(void) {
	static const char key[] = "BASEOS_PANEL_ROTATION_CCW=";
	FILE *fp = fopen("/etc/baseos-release", "r");
	if (!fp)
		return 0;
	char line[160];
	int rot = 0;
	while (fgets(line, sizeof(line), fp)) {
		if (strncmp(line, key, sizeof(key) - 1) == 0) {
			rot = atoi(line + sizeof(key) - 1);
			break;
		}
	}
	fclose(fp);
	return normalise_rotation(rot);
}

int main(int argc, char **argv) {
	int bmp_mode = (argc == 3 && strcmp(argv[1], "--bmp") == 0 && argv[2][0] != '\0');
	if (!bmp_mode && reject_options(argc, argv)) {
		fprintf(stderr, "fbsplash: no options are accepted\n");
		return 2;
	}
	int prog = (!bmp_mode && argc > 1) ? atoi(argv[1]) : 0;
	const char *msg = (!bmp_mode && argc > 2 && argv[2][0]) ? argv[2] : NULL;
	int pill = msg != NULL;
	prog = pill && prog < 0 ? -1 : clampi(prog, 0, 100);

	struct statfs run;
	if (statfs("/run", &run) == 0 && run.f_type == TMPFS_MAGIC)
		under_path = "/run/baseos-splash-under";

	int fd = open("/dev/fb0", O_RDWR);
	if (fd < 0)
		return 1;
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	if (ioctl(fd, FBIOGET_VSCREENINFO, &v) < 0 || ioctl(fd, FBIOGET_FSCREENINFO, &f) < 0) {
		close(fd);
		return 1;
	}
	if (v.bits_per_pixel != 16 && v.bits_per_pixel != 24 && v.bits_per_pixel != 32) {
		close(fd);
		return 1;
	}
	if (v.xres == 0 || v.yres == 0 ||
	    f.line_length < (uint32_t)v.xres * (uint32_t)(v.bits_per_pixel / 8)) {
		close(fd);
		return 1;
	}
	size_t min_map = (size_t)f.line_length * (size_t)v.yres;
	size_t map_len = f.smem_len ? f.smem_len : min_map;
	if (map_len < min_map) {
		close(fd);
		return 1;
	}
	uint8_t *fb = mmap(NULL, map_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (fb == MAP_FAILED) {
		close(fd);
		return 1;
	}

	if (bmp_mode) {
		if (present_bmp(fb, &v, &f, panel_rotation(), argv[2]) != 0) {
			munmap(fb, map_len);
			close(fd);
			return 1;
		}
	} else {
		present(fb, &v, &f, panel_rotation(), prog, msg, pill);
	}
	msync(fb, map_len, MS_SYNC);

	ioctl(fd, FBIOBLANK, FB_BLANK_UNBLANK);
	v.xoffset = 0;
	v.yoffset = 0;
	if (ioctl(fd, FBIOPAN_DISPLAY, &v) < 0) {
		v.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
		ioctl(fd, FBIOPUT_VSCREENINFO, &v);
	}

	munmap(fb, map_len);
	close(fd);
	return 0;
}
#endif
