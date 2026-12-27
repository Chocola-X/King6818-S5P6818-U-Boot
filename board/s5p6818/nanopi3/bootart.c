// SPDX-License-Identifier: GPL-2.0+
/* HDMI 720p/1080p XRGB console. Keep the bitmap separate from the text. */
#include <common.h>
#include <fs.h>
#include <malloc.h>
#include <linux/unaligned/le_byteshift.h>
#include <king6818_art.h>

static int width_px, height_px;
#define WIDTH width_px
#define HEIGHT height_px
#define COLS (WIDTH / 8)
#define ROWS (HEIGHT / 16)
#define MAX_BITMAP (1920 * 1080 * 4 + 4096)

static u32 *background, *screen;
static const u8 *glyphs;
static u8 cells[1080 / 16][1920 / 8];
static u32 foreground = 0xffffff;
static bool opaque, hidden;
static const char *status = "disabled";

const char *king_art_status(void)
{
	return status;
}

static int read_file(const char *path, void *buf, unsigned int limit)
{
	loff_t size, got;

	if (!path || *path != '/' || !path[1] || strchr(path + 1, '/') ||
	    strlen(path) > 80)
		return 0;
	if (fs_set_blk_dev("mmc", "0:1", FS_TYPE_EXT) ||
	    fs_size(path, &size) || size <= 0 || size > limit)
		return 0;
	if (fs_set_blk_dev("mmc", "0:1", FS_TYPE_EXT) ||
	    fs_read(path, (ulong)buf, 0, size, &got) || got != size)
		return 0;
	return size;
}

bool king_full_hd(void)
{
	char config[1025], *cursor = config, *line;

	config[read_file("/boot.ini", config, 1024)] = 0;
	while ((line = strsep(&cursor, "\r\n")))
		if (!strncmp(line, "resolution=", 11))
			return !strcmp(line + 11, "1080p");
	return false;
}

/* Only a single explicit opt-in is valid. Never pass raw boot.ini text. */
bool king_overclock(void)
{
	char config[1025], *cursor = config, *line;
	bool enabled = false;

	config[read_file("/boot.ini", config, 1024)] = 0;
	while ((line = strsep(&cursor, "\r\n"))) {
		if (strncmp(line, "overclock=", 10))
			continue;
		if (enabled || strcmp(line + 10, "1"))
			return false;
		enabled = true;
	}
	return enabled;
}

static u32 blend(u32 base, const u8 *pixel)
{
	unsigned int a = pixel[3], c, i;
	u32 rgb = 0;

	for (i = 0; i < 3; i++) {
		c = (base >> (8 * i)) & 255;
		c = (pixel[i] * a + c * (255 - a) + 127) / 255;
		rgb |= c << (8 * i);
	}
	return rgb;
}

/* BI_RGB only. Validate offsets and dimensions before any pixel access. */
static bool bitmap(const u8 *buf, unsigned int size, bool logo, bool top)
{
	u32 w, h, off, dib, step, pitch, x, y, left, first;
	bool inverted;

	if (size < 54 || buf[0] != 'B' || buf[1] != 'M' ||
	    get_unaligned_le16(buf + 26) != 1 || get_unaligned_le32(buf + 30))
		return false;
	dib = get_unaligned_le32(buf + 14);
	off = get_unaligned_le32(buf + 10);
	if (dib < 40 || dib > size - 14 || off < 14 + dib || off > size)
		return false;
	w = get_unaligned_le32(buf + 18);
	h = get_unaligned_le32(buf + 22);
	inverted = !(h & BIT(31));
	if (!inverted)
		h = 0U - h;
	if (!w || w > WIDTH || !h || h > HEIGHT)
		return false;
	if (!logo && (w != 1280 || h != 720))
		return false;
	step = get_unaligned_le16(buf + 28);
	if (step != 24 && step != 32)
		return false;
	step /= 8;
	pitch = ALIGN(w * step, 4);
	if (pitch * h > size - off)
		return false;

	/* Scale the common 720p wallpaper without another boot asset. */
	if (!logo && WIDTH == 1920) {
		for (y = 0; y < HEIGHT; y++) {
			u32 sy = y * 2 / 3;
			const u8 *row = buf + off + (inverted ? h - 1 - sy : sy) * pitch;

			for (x = 0; x < WIDTH; x++) {
				const u8 *s = row + (x * 2 / 3) * step;

				background[y * WIDTH + x] = s[0] | s[1] << 8 | s[2] << 16;
			}
		}
		return true;
	}

	left = (WIDTH - w) / 2;
	first = top ? 0 : (HEIGHT - h) / 2;
	for (y = 0; y < h; y++) {
		const u8 *src = buf + off + (inverted ? h - 1 - y : y) * pitch;
		u32 *dst = background + (first + y) * WIDTH + left;

		for (x = 0; x < w; x++, src += step) {
			if (logo && step == 4)
				dst[x] = blend(dst[x], src);
			else
				dst[x] = src[0] | src[1] << 8 | src[2] << 16;
		}
	}
	return true;
}

void king_art_init(void *fb, const u8 *font, int width, int height)
{
	const char *wall = "/background.bmp", *logo = "/logo.bmp";
	char *line, *value, *cursor;
	/* The legacy ext4 reader may zero a complete sparse block. */
	static char config[4096] __aligned(ARCH_DMA_MINALIGN);
	bool top = false, have_wall, have_logo;
	u8 *buf;
	int size;

	if (screen)
		return;
	width_px = width;
	height_px = height;
	config[read_file("/boot.ini", config, 1024)] = 0;
	cursor = config;
	while ((line = strsep(&cursor, "\r\n"))) {
		value = strchr(line, '=');
		if (!value)
			continue;
		*value++ = 0;
		if (!strcmp(line, "background"))
			wall = value;
		else if (!strcmp(line, "logo"))
			logo = value;
		else if (!strcmp(line, "logo_position"))
			top = !strcmp(value, "top");
		else if (!strcmp(line, "console")) {
			opaque = !strcmp(value, "opaque");
			hidden = !strcmp(value, "off");
		} else if (!strcmp(line, "console_color") && strlen(value) == 6) {
			char *end;
			u32 rgb = simple_strtoul(value, &end, 16);

			if (end == value + 6)
				foreground = rgb;
		}
	}

	buf = memalign(ARCH_DMA_MINALIGN, MAX_BITMAP);
	if (!buf)
		return;
	background = calloc(WIDTH * HEIGHT, sizeof(*background));
	if (!background) {
		free(buf);
		return;
	}
	size = read_file(wall, buf, MAX_BITMAP);
	have_wall = bitmap(buf, size, false, false);
	size = read_file(logo, buf, MAX_BITMAP);
	have_logo = bitmap(buf, size, true, top);
	free(buf);
	if (!have_wall && !have_logo) {
		free(background);
		background = NULL;
		return;
	}

	status = have_wall ? (have_logo ? "background+logo" : "background") :
		 "logo";
	glyphs = font;
	screen = fb;
	memcpy(screen, background, WIDTH * HEIGHT * sizeof(*screen));
}

static void cell(int col, int row, u8 ch)
{
	int x, y, pos = row * 16 * WIDTH + col * 8;

	cells[row][col] = ch;
	for (y = 0; y < 16; y++, pos += WIDTH) {
		u8 bits = ch ? glyphs[ch * 16 + y] : 0;

		for (x = 0; x < 8; x++) {
			u32 bg = opaque && ch ? 0 : background[pos + x];

			screen[pos + x] = (bits & (0x80 >> x)) ? foreground : bg;
		}
	}
}

bool king_art_draw(int x, int y, const u8 *s, int count)
{
	if (!screen)
		return false;
	if (!hidden && x >= 0 && y >= 0 && y / 16 < ROWS)
		while (count-- > 0 && x <= WIDTH - 8) {
			cell(x / 8, y / 16, *s++);
			x += 8;
		}
	return true;
}

bool king_art_clear(int row, int first, int last)
{
	int x;

	if (!screen)
		return false;
	if (row < 0) {
		memset(cells, 0, sizeof(cells));
		memcpy(screen, background, WIDTH * HEIGHT * sizeof(*screen));
	} else if (row < ROWS) {
		for (x = max(first, 0); x <= last && x < COLS; x++)
			cell(x, row, 0);
	}
	return true;
}

bool king_art_scroll(int rows)
{
	int x, y;

	if (!screen)
		return false;
	for (y = 0; y < ROWS; y++)
		for (x = 0; x < COLS; x++) {
			u8 next = y + rows < ROWS ? cells[y + rows][x] : 0;

			if (cells[y][x] != next)
				cell(x, y, next);
		}
	return true;
}
