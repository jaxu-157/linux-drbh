/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _LINUX_DCACHE_REFCACHE_H
#define _LINUX_DCACHE_REFCACHE_H

#include <linux/dcache.h>

#define DENTRY_REFCACHE_BITS  7
#define DENTRY_REFCACHE_SIZE  (1 << DENTRY_REFCACHE_BITS)

struct dentry_refcache_entry {
	struct dentry *dentry;
	long delta;
};

struct dentry_refcache_cpu {
	struct dentry_refcache_entry entries[DENTRY_REFCACHE_SIZE];
};

DECLARE_PER_CPU(struct dentry_refcache_cpu, dentry_refcache);

extern atomic_t dentry_refcache_disabled;

bool refcache_tryget(struct dentry *dentry);
void refcache_put(struct dentry *dentry);
void dentry_refcache_flush_all(void);

/* stat_mrpm helpers */
struct filename;
struct path;
void stat_path_put(const struct path *path);
int stat_filename_lookup(int dfd, struct filename *name, unsigned int flags,
			 struct path *path, struct path *root);

#endif /* _LINUX_DCACHE_REFCACHE_H */
