// SPDX-License-Identifier: GPL-2.0
/*
 * Dentry refcache for fxmark MRPM benchmark.
 * Per-CPU deferred dentry refcount deltas, inspired by RadixVM refcache.
 */

#include <linux/percpu.h>
#include <linux/preempt.h>
#include <linux/rcupdate.h>
#include <linux/spinlock.h>
#include <linux/hash.h>
#include <linux/lockref.h>
#include <linux/dcache_refcache.h>

DEFINE_PER_CPU(struct dentry_refcache_cpu, dentry_refcache);
EXPORT_PER_CPU_SYMBOL(dentry_refcache);

atomic_t dentry_refcache_disabled = ATOMIC_INIT(0);
EXPORT_SYMBOL(dentry_refcache_disabled);

static inline u32 dentry_refcache_hash(struct dentry *dentry)
{
	return hash_long((unsigned long)dentry, DENTRY_REFCACHE_BITS);
}

static void refcache_evict(struct dentry_refcache_entry *entry)
{
	long delta = entry->delta;
	struct dentry *dentry = entry->dentry;

	entry->dentry = NULL;
	entry->delta = 0;

	if (delta == 0)
		return;

	spin_lock(&dentry->d_lockref.lock);
	dentry->d_lockref.count += (int)delta;
	spin_unlock(&dentry->d_lockref.lock);
}

bool refcache_tryget(struct dentry *dentry)
{
	struct dentry_refcache_cpu *cpu;
	struct dentry_refcache_entry *slot;

	if (atomic_read(&dentry_refcache_disabled))
		return lockref_get_not_dead(&dentry->d_lockref);

	rcu_read_lock();
	preempt_disable();

	cpu = this_cpu_ptr(&dentry_refcache);
	slot = &cpu->entries[dentry_refcache_hash(dentry)];

	if (slot->dentry == dentry) {
		slot->delta++;
	} else {
		if (slot->dentry)
			refcache_evict(slot);
		slot->dentry = dentry;
		slot->delta = 1;
	}

	preempt_enable();
	rcu_read_unlock();
	return true;
}
EXPORT_SYMBOL(refcache_tryget);

void refcache_put(struct dentry *dentry)
{
	struct dentry_refcache_cpu *cpu;
	struct dentry_refcache_entry *slot;

	if (atomic_read(&dentry_refcache_disabled)) {
		dput(dentry);
		return;
	}

	rcu_read_lock();
	preempt_disable();

	cpu = this_cpu_ptr(&dentry_refcache);
	slot = &cpu->entries[dentry_refcache_hash(dentry)];

	slot->delta--;

	preempt_enable();
	rcu_read_unlock();
}
EXPORT_SYMBOL(refcache_put);

void dentry_refcache_flush_all(void)
{
	int cpu;

	for_each_possible_cpu(cpu) {
		struct dentry_refcache_cpu *cpu_cache;
		int i;

		cpu_cache = per_cpu_ptr(&dentry_refcache, cpu);
		for (i = 0; i < DENTRY_REFCACHE_SIZE; i++) {
			if (cpu_cache->entries[i].dentry)
				refcache_evict(&cpu_cache->entries[i]);
		}
	}
}
EXPORT_SYMBOL(dentry_refcache_flush_all);
