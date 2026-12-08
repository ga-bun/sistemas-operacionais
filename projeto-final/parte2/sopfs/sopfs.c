/*
 * sopfs - sistema de arquivos didatico com ALOCACAO CONTIGUA (Maziero, cap. 24)
 *
 * Disco (blocos de 512 bytes):
 *   0       superbloco
 *   1..2    tabela de diretorio (32 entradas de 32 bytes)
 *   3       mapa de bits dos blocos de dados (0 = livre, 1 = ocupado)
 *   4..259  blocos de dados
 */
#include <linux/module.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/blkdev.h>
#include <linux/bio.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include "sopfs_ioctl.h"

#define BLOCK_SIZE_SOP 512
#define MAGIC          0x50465331
#define DIR_START      1
#define DIR_BLOCKS     2
#define BITMAP_BLOCK   3
#define DATA_START     4
#define DATA_BLOCKS    256
#define FILE_BLOCKS    8	/* reserva fixa: arquivo de ate 4 KB */
#define ENTRIES_BLOCK  (BLOCK_SIZE_SOP / sizeof(struct dir_entry))
#define MAX_FILES      (DIR_BLOCKS * ENTRIES_BLOCK)

// File Control Block
struct dir_entry {		/* 32 bytes: nome, inicio, bytes, blocos */
	char name[SOP_NAME_MAX];	/* name[0] == 0: entrada livre */
	u32  start;
	u32  size;
	u32  nblocks;
};

struct handle {			/* um por arquivo aberto */
	int idx;
	int mode;
};

static char *disk;
module_param(disk, charp, 0444);
MODULE_PARM_DESC(disk, "disco exclusivo do sopfs, ex.: /dev/sdb");

static struct block_device *bdev;
static DEFINE_MUTEX(fs_lock);
static int open_count[MAX_FILES];

/* ---------------- abertura do disco (muda conforme o kernel) -------- */
static int holder;
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 9, 0)
static struct file *bfile;
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(6, 7, 0)
static struct bdev_handle *bhandle;
#endif

static int disk_open(void)
{
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 9, 0)
	bfile = bdev_file_open_by_path(disk, BLK_OPEN_READ | BLK_OPEN_WRITE,
				       &holder, NULL);
	if (IS_ERR(bfile))
		return PTR_ERR(bfile);
	bdev = file_bdev(bfile);
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(6, 7, 0)
	bhandle = bdev_open_by_path(disk, BLK_OPEN_READ | BLK_OPEN_WRITE,
				    &holder, NULL);
	if (IS_ERR(bhandle))
		return PTR_ERR(bhandle);
	bdev = bhandle->bdev;
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(6, 5, 0)
	bdev = blkdev_get_by_path(disk, BLK_OPEN_READ | BLK_OPEN_WRITE,
				  &holder, NULL);
	if (IS_ERR(bdev))
		return PTR_ERR(bdev);
#else
	bdev = blkdev_get_by_path(disk, FMODE_READ | FMODE_WRITE | FMODE_EXCL,
				  &holder);
	if (IS_ERR(bdev))
		return PTR_ERR(bdev);
#endif
	return 0;
}

static void disk_close(void)
{
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 9, 0)
	bdev_fput(bfile);
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(6, 7, 0)
	bdev_release(bhandle);
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(6, 5, 0)
	blkdev_put(bdev, &holder);
#else
	blkdev_put(bdev, FMODE_READ | FMODE_WRITE | FMODE_EXCL);
#endif
}

/* ---------------- primitivas de acesso ao disco --------------------- */
static int block_io(unsigned long block, void *buffer, int write)
{
	unsigned int op = write ? (REQ_OP_WRITE | REQ_SYNC | REQ_PREFLUSH | REQ_FUA)
				: REQ_OP_READ;
	struct page *page = alloc_page(GFP_KERNEL);
	struct bio *bio;
	int ret;

	if (!page)
		return -ENOMEM;
	if (write)
		memcpy(page_address(page), buffer, BLOCK_SIZE_SOP);
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 18, 0)
	bio = bio_alloc(bdev, 1, op, GFP_KERNEL);
#else
	bio = bio_alloc(GFP_KERNEL, 1);
	bio_set_dev(bio, bdev);
	bio->bi_opf = op;
#endif
	bio->bi_iter.bi_sector = block;	/* 1 bloco = 1 setor */
	__bio_add_page(bio, page, BLOCK_SIZE_SOP, 0);
	ret = submit_bio_wait(bio);	/* espera o disco terminar */
	if (!ret && !write)
		memcpy(buffer, page_address(page), BLOCK_SIZE_SOP);
	bio_put(bio);
	__free_page(page);
	return ret;
}

static int read_block(unsigned long block, void *buffer)
{
	return block_io(block, buffer, 0);
}

static int write_block(unsigned long block, const void *buffer)
{
	return block_io(block, (void *)buffer, 1);
}

/* ---------------- diretorio ----------------------------------------- */
static int dir_io(int idx, struct dir_entry *e, int write)
{
	unsigned long block = DIR_START + idx / ENTRIES_BLOCK;
	struct dir_entry *buf = kmalloc(BLOCK_SIZE_SOP, GFP_KERNEL);
	int ret;

	if (!buf)
		return -ENOMEM;
	ret = read_block(block, buf);
	if (!ret && write) {
		buf[idx % ENTRIES_BLOCK] = *e;
		ret = write_block(block, buf);
	} else if (!ret) {
		*e = buf[idx % ENTRIES_BLOCK];
	}
	kfree(buf);
	return ret;
}

/* retorna o indice da entrada; name == "" procura uma entrada livre */
static int dir_find(const char *name, struct dir_entry *e)
{
	int i, ret;

	for (i = 0; i < MAX_FILES; i++) {
		ret = dir_io(i, e, 0);
		if (ret)
			return ret;
		if (!strncmp(e->name, name, SOP_NAME_MAX))
			return i;
	}
	return -ENOENT;
}

/* ---------------- espaco livre (mapa de bits) ----------------------- */
static int bit_get(const u8 *map, int i)
{
	return map[i / 8] & (1 << (i % 8));
}

/* first-fit: primeira sequencia de n blocos livres consecutivos */
static int alloc_blocks(int n, u32 *start)
{
	u8 *map = kmalloc(BLOCK_SIZE_SOP, GFP_KERNEL);
	int i, j, run = 0, ret;

	if (!map)
		return -ENOMEM;
	ret = read_block(BITMAP_BLOCK, map);
	if (ret)
		goto out;
	ret = -ENOSPC;
	for (i = 0; i < DATA_BLOCKS; i++) {
		run = bit_get(map, i) ? 0 : run + 1;
		if (run == n) {
			for (j = i - n + 1; j <= i; j++)
				map[j / 8] |= 1 << (j % 8);
			*start = DATA_START + i - n + 1;
			ret = write_block(BITMAP_BLOCK, map);
			break;
		}
	}
out:
	kfree(map);
	return ret;
}

static int free_blocks(u32 start, int n)
{
	u8 *map = kmalloc(BLOCK_SIZE_SOP, GFP_KERNEL);
	int i, ret;

	if (!map)
		return -ENOMEM;
	ret = read_block(BITMAP_BLOCK, map);
	if (!ret) {
		for (i = start - DATA_START; i < start - DATA_START + n; i++)
			map[i / 8] &= ~(1 << (i % 8));
		ret = write_block(BITMAP_BLOCK, map);
	}
	kfree(map);
	return ret;
}

/* ---------------- operacoes sobre o sistema de arquivos ------------- */
static int check_formatted(void)
{
	u32 *buf = kmalloc(BLOCK_SIZE_SOP, GFP_KERNEL);
	int ret;

	if (!buf)
		return -ENOMEM;
	ret = read_block(0, buf);
	if (!ret && buf[0] != MAGIC)
		ret = -EINVAL;	/* disco nao formatado */
	kfree(buf);
	return ret;
}

static int fs_format(void)
{
	u32 *buf;
	int i, ret = 0;

	for (i = 0; i < MAX_FILES; i++)
		if (open_count[i])
			return -EBUSY;
	buf = kzalloc(BLOCK_SIZE_SOP, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	for (i = DIR_START; i <= BITMAP_BLOCK && !ret; i++)
		ret = write_block(i, buf);	/* diretorio e mapa zerados */
	if (!ret) {
		buf[0] = MAGIC;
		ret = write_block(0, buf);
	}
	kfree(buf);
	if (!ret)
		pr_info("sopfs: disco formatado\n");
	return ret;
}

static int fs_create(const char *name)
{
	struct dir_entry e;
	int idx, ret;
	u32 start;

	idx = dir_find("", &e);
	if (idx < 0)
		return idx == -ENOENT ? -ENOSPC : idx;
	ret = alloc_blocks(FILE_BLOCKS, &start);
	if (ret)
		return ret;
	memset(&e, 0, sizeof(e));
	strscpy(e.name, name, SOP_NAME_MAX);
	e.start = start;
	e.nblocks = FILE_BLOCKS;
	ret = dir_io(idx, &e, 1);
	if (ret)
		return ret;
	pr_info("sopfs: criado %s, blocos %u a %u\n", name, start,
		start + FILE_BLOCKS - 1);
	return idx;
}

static int fs_remove(const char *name)
{
	struct dir_entry e, empty = { };
	int idx, ret;

	idx = dir_find(name, &e);
	if (idx < 0)
		return idx;
	if (open_count[idx])
		return -EBUSY;
	ret = dir_io(idx, &empty, 1);
	if (!ret)
		ret = free_blocks(e.start, e.nblocks);
	if (!ret)
		pr_info("sopfs: removido %s, liberados blocos %u a %u\n", name,
			e.start, e.start + e.nblocks - 1);
	return ret;
}

/* le ou escreve a partir de *pos (Maziero, algoritmo 3) */
static ssize_t file_rw(struct file *f, char __user *ubuf, size_t len,
		       loff_t *pos, int write)
{
	struct handle *h = f->private_data;
	struct dir_entry e;
	size_t done = 0, limit;
	u8 *buf;
	int ret;

	if (!h)
		return -EBADF;
	if (h->mode == (write ? SOP_RDONLY : SOP_WRONLY))
		return -EBADF;

	buf = kmalloc(BLOCK_SIZE_SOP, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	mutex_lock(&fs_lock);
	ret = dir_io(h->idx, &e, 0);
	if (ret)
		goto out;

	/* escrita vai ate o fim da reserva; leitura, ate o fim do arquivo */
	limit = write ? e.nblocks * BLOCK_SIZE_SOP : e.size;
	if (*pos >= limit) {
		ret = (write && len) ? -ENOSPC : 0;
		goto out;
	}
	len = min_t(size_t, len, limit - *pos);

	while (done < len) {
		u32 i = *pos;
		u32 bi = e.start + i / BLOCK_SIZE_SOP;	/* bi = b0 + i div B */
		u32 oi = i % BLOCK_SIZE_SOP;		/* oi = i mod B     */
		size_t n = min_t(size_t, len - done, BLOCK_SIZE_SOP - oi);

		ret = read_block(bi, buf);
		if (ret)
			break;
		if (write) {
			if (copy_from_user(buf + oi, ubuf + done, n)) {
				ret = -EFAULT;
				break;
			}
			ret = write_block(bi, buf);
			if (ret)
				break;
		} else if (copy_to_user(ubuf + done, buf + oi, n)) {
			ret = -EFAULT;
			break;
		}
		done += n;
		*pos += n;
	}

	if (write && done && *pos > e.size) {
		e.size = *pos;
		ret = dir_io(h->idx, &e, 1);
	}
out:
	mutex_unlock(&fs_lock);
	kfree(buf);
	if (ret)
		return (done && !write) ? done : ret;
	return done;
}

/* ---------------- interface com a aplicacao ------------------------- */
static ssize_t sopfs_read(struct file *f, char __user *u, size_t len, loff_t *pos)
{
	return file_rw(f, u, len, pos, 0);
}

static ssize_t sopfs_write(struct file *f, const char __user *u, size_t len,
			   loff_t *pos)
{
	return file_rw(f, (char __user *)u, len, pos, 1);
}

static int sopfs_open_file(struct file *f, struct sop_args *a)
{
	struct dir_entry e;
	struct handle *h;
	int idx;

	if (f->private_data)
		return -EBUSY;
	h = kmalloc(sizeof(*h), GFP_KERNEL);
	if (!h)
		return -ENOMEM;
	idx = dir_find(a->name, &e);
	if (idx == -ENOENT && (a->flags & SOP_CREATE))
		idx = fs_create(a->name);
	if (idx < 0) {
		kfree(h);
		return idx;
	}
	h->idx = idx;
	h->mode = a->flags & 3;
	open_count[idx]++;
	f->private_data = h;
	return 0;
}

static long sopfs_ioctl(struct file *f, unsigned int cmd, unsigned long arg)
{
	struct sop_args a;
	long ret;

	if (cmd == SOPFS_OPEN || cmd == SOPFS_REMOVE) {
		if (copy_from_user(&a, (void __user *)arg, sizeof(a)))
			return -EFAULT;
		if (!a.name[0] || strnlen(a.name, SOP_NAME_MAX) == SOP_NAME_MAX)
			return -EINVAL;
	}

	mutex_lock(&fs_lock);
	if (cmd == SOPFS_FORMAT) {
		ret = fs_format();
	} else if (cmd == SOPFS_OPEN || cmd == SOPFS_REMOVE) {
		ret = check_formatted();
		if (!ret)
			ret = cmd == SOPFS_OPEN ? sopfs_open_file(f, &a)
						: fs_remove(a.name);
	} else {
		ret = -ENOTTY;
	}
	mutex_unlock(&fs_lock);
	return ret;
}

static int sopfs_dev_open(struct inode *inode, struct file *f)
{
	f->private_data = NULL;	/* nenhum arquivo escolhido ainda */
	return 0;
}

static int sopfs_release(struct inode *inode, struct file *f)
{
	struct handle *h = f->private_data;

	if (h) {
		mutex_lock(&fs_lock);
		open_count[h->idx]--;
		mutex_unlock(&fs_lock);
		kfree(h);
	}
	return 0;
}

static const struct file_operations sopfs_fops = {
	.owner          = THIS_MODULE,
	.open           = sopfs_dev_open,
	.release        = sopfs_release,
	.read           = sopfs_read,
	.write          = sopfs_write,
	.unlocked_ioctl = sopfs_ioctl,
};

static struct miscdevice sopfs_dev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name  = "sopfs",
	.fops  = &sopfs_fops,
	.mode  = 0666,
};

static int __init sopfs_init(void)
{
	int ret;

	BUILD_BUG_ON(sizeof(struct dir_entry) != 32);
	if (!disk) {
		pr_err("sopfs: informe o disco, ex.: disk=/dev/sdb\n");
		return -EINVAL;
	}
	ret = disk_open();
	if (ret) {
		pr_err("sopfs: nao abriu %s (%d)\n", disk, ret);
		return ret;
	}
	if (bdev_logical_block_size(bdev) != BLOCK_SIZE_SOP)
		ret = -EINVAL;
	else
		ret = misc_register(&sopfs_dev);
	if (ret)
		disk_close();
	return ret;
}

static void __exit sopfs_exit(void)
{
	misc_deregister(&sopfs_dev);
	disk_close();
}

module_init(sopfs_init);
module_exit(sopfs_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Sistema de arquivos didatico com alocacao contigua");
