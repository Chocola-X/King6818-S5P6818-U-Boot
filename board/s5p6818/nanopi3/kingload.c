// SPDX-License-Identifier: GPL-2.0+
/* KING6818 uses the same mmc 0:1 alias for both firmware variants. */
#include <common.h>
#include <command.h>
#include <fs.h>
#include <king6818_art.h>
#include <u-boot/zlib.h>

#define IMAGE_ADDR 0x40080000UL
#define IMAGE_LIMIT (32U << 20)
/* Staging ends at the DTB. Output ends below U-Boot at 0x43c00000. */
#define GZIP_LIMIT (CONFIG_KERNEL_DTB_ADDR - CONFIG_SYS_LOAD_ADDR)

static int inflate_image(void *src, unsigned int len, void *dst)
{
	z_stream s = { 0 };
	int ret;

	s.zalloc = gzalloc;
	s.zfree = gzfree;
	/* Gzip mode also checks the trailer CRC32 and uncompressed length. */
	if (inflateInit2(&s, MAX_WBITS + 16) != Z_OK)
		return -1;
	s.next_in = src;
	s.avail_in = len;
	s.next_out = dst;
	s.avail_out = IMAGE_LIMIT;
	ret = inflate(&s, Z_FINISH);
	inflateEnd(&s);
	if (ret != Z_STREAM_END || s.avail_in || s.total_out < 64)
		return -1;
	return s.total_out;
}

static int do_kingload(cmd_tbl_t *cmdtp, int flag, int argc, char *const argv[])
{
	const char *path = "/Image.gz";
	ulong addr = CONFIG_SYS_LOAD_ADDR;
	loff_t size, got;
	int len;

	if (fs_set_blk_dev("mmc", "0:1", FS_TYPE_EXT))
		goto fail;
	if (fs_size(path, &size)) {
		/* Existing cards store a plain arm64 Image. */
		path = "/Image";
		addr = IMAGE_ADDR;
		if (fs_set_blk_dev("mmc", "0:1", FS_TYPE_EXT) ||
		    fs_size(path, &size))
			goto fail;
	}
	if (size < 1 || size > (addr == IMAGE_ADDR ? IMAGE_LIMIT : GZIP_LIMIT) ||
	    fs_set_blk_dev("mmc", "0:1", FS_TYPE_EXT) ||
	    fs_read(path, addr, 0, size, &got) || got != size) {
		printf("KING6818: invalid size or read error on %s\n", path);
		goto fail;
	}
	len = size;
	if (addr != IMAGE_ADDR)
		len = inflate_image((void *)addr, size, (void *)IMAGE_ADDR);
	if (len < 64 || memcmp((void *)(IMAGE_ADDR + 56), "ARM\x64", 4)) {
		printf("KING6818: invalid arm64 kernel %s\n", path);
		goto fail;
	}
	printf("KING6818: %s loaded, %d bytes unpacked\n", path, len);
	path = "/king6818.dtb";
	if (fs_set_blk_dev("mmc", "0:1", FS_TYPE_EXT) ||
	    fs_size(path, &size) || size <= 0 || size > (1 << 20) ||
	    fs_set_blk_dev("mmc", "0:1", FS_TYPE_EXT) ||
	    fs_read(path, CONFIG_KERNEL_DTB_ADDR, 0, size, &got) || got != size)
		goto fail;
	printf("KING6818: %s loaded, %lu bytes\n", path, (ulong)size);
	/* Start from the medium-specific command line on every boot attempt. */
	if (setenv("bootargs", king_overclock() ?
		   CONFIG_BOOTARGS " king6818_cpufreq.overclock=1" :
		   CONFIG_BOOTARGS " king6818_cpufreq.overclock=0")) {
		eputs("Cannot configure kernel command line\n");
		return CMD_RET_FAILURE;
	}
	eputs("Starting Linux\n");
	return CMD_RET_SUCCESS;

fail:
	eprintf("Failed to load %s\n", path);
	return CMD_RET_FAILURE;
}

U_BOOT_CMD(kingload, 1, 0, do_kingload,
	   "load KING6818 kernel and DTB from mmc 0:1", "");
