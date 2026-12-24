/*
 * hashtable.c
 * really simple hash table implementation
 *
 * Copyright (c) 2011-2016 Nikias Bassen, All Rights Reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */
#include "hashtable.h"
#include <string.h>
#include <time.h>
#if defined(__linux__)
#include <sys/random.h>
#endif

#define HASH_TABLE_INITIAL_BUCKETS 4096

/* splitmix32-style finalizer: spreads entropy over all bits so that the
 * low bits used for bucket selection are not predictable from the raw
 * hash alone. */
static uint32_t hash_mix(uint32_t x)
{
	x ^= x >> 16;
	x *= 0x7feb352du;
	x ^= x >> 15;
	x *= 0x846ca68bu;
	x ^= x >> 16;
	return x;
}

/* Per-table seed, mixed into every hash before bucket selection. This
 * keeps keys that were precomputed to collide in one bucket (the raw
 * hash functions used here are deterministic and public) from landing
 * in a single chain. It is an anti-precomputation measure, not a
 * cryptographic key. */
static uint32_t hash_table_seed(const hashtable_t *ht)
{
	uint32_t seed = 0;
#if defined(__linux__)
	if (getrandom(&seed, sizeof(seed), 0) == (ssize_t)sizeof(seed) && seed != 0) {
		return seed;
	}
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__)
	arc4random_buf(&seed, sizeof(seed));
	if (seed != 0) {
		return seed;
	}
#endif
	seed = (uint32_t)time(NULL);
	seed ^= (uint32_t)(uintptr_t)ht;
	seed ^= (uint32_t)((uintptr_t)ht >> 16);
	seed ^= (uint32_t)clock();
	return hash_mix(seed);
}

static size_t hash_table_bucket(const hashtable_t *ht, const void *key)
{
	uint32_t hash = (uint32_t)ht->hash_func(key);
	return (size_t)hash_mix(hash ^ ht->seed) & (ht->nbuckets - 1);
}

/* Double the bucket array and rehash. Failure is not fatal: the table
 * keeps working with longer chains. */
static void hash_table_grow(hashtable_t *ht)
{
	size_t new_nbuckets;
	hashentry_t **new_entries;
	size_t i;

	if (ht->nbuckets > SIZE_MAX / (2 * sizeof(hashentry_t*))) {
		return;
	}
	new_nbuckets = ht->nbuckets * 2;
	new_entries = (hashentry_t**)calloc(new_nbuckets, sizeof(hashentry_t*));
	if (!new_entries) {
		return;
	}
	for (i = 0; i < ht->nbuckets; i++) {
		hashentry_t *e = ht->entries[i];
		while (e) {
			hashentry_t *next = e->next;
			size_t idx = (size_t)hash_mix((uint32_t)ht->hash_func(e->key) ^ ht->seed)
				& (new_nbuckets - 1);
			e->next = new_entries[idx];
			new_entries[idx] = e;
			e = next;
		}
	}
	free(ht->entries);
	ht->entries = new_entries;
	ht->nbuckets = new_nbuckets;
}

hashtable_t* hash_table_new(hash_func_t hash_func, compare_func_t compare_func, free_func_t free_func)
{
	hashtable_t* ht = (hashtable_t*)malloc(sizeof(hashtable_t));
	if (!ht) {
		return NULL;
	}
	ht->entries = (hashentry_t**)calloc(HASH_TABLE_INITIAL_BUCKETS, sizeof(hashentry_t*));
	if (!ht->entries) {
		free(ht);
		return NULL;
	}
	ht->nbuckets = HASH_TABLE_INITIAL_BUCKETS;
	ht->seed = hash_table_seed(ht);
	ht->count = 0;
	ht->hash_func = hash_func;
	ht->compare_func = compare_func;
	ht->free_func = free_func;
	return ht;
}

void hash_table_destroy(hashtable_t *ht)
{
	size_t i;
	if (!ht) return;

	for (i = 0; i < ht->nbuckets; i++) {
		hashentry_t* e = ht->entries[i];
		while (e) {
			hashentry_t* old = e;
			e = e->next;
			if (ht->free_func) {
				ht->free_func(old->value);
			}
			free(old);
		}
	}
	free(ht->entries);
	free(ht);
}

int hash_table_insert(hashtable_t* ht, void *key, void *value)
{
	size_t idx0;
	hashentry_t* e;
	hashentry_t* entry;

	if (!ht || !key) return -1;

	idx0 = hash_table_bucket(ht, key);

	// get the idx0 list
	e = ht->entries[idx0];
	while (e) {
		if (ht->compare_func(e->key, key)) {
			// element already present. replace value.
			e->value = value;
			return 0;
		}
		e = e->next;
	}

	// if we get here, the element is not yet in the list.

	/* Keep the load factor at or below 1 so chain lengths stay short
	 * even for very large tables; without this, inserting into a
	 * fixed-size table degrades quadratically as it fills up. */
	if (ht->count + 1 > ht->nbuckets) {
		hash_table_grow(ht);
		idx0 = hash_table_bucket(ht, key);
	}

	// make a new entry.
	entry = (hashentry_t*)malloc(sizeof(hashentry_t));
	if (!entry) {
		return -1;
	}
	entry->key = key;
	entry->value = value;
	entry->next = ht->entries[idx0];
	ht->entries[idx0] = entry;
	ht->count++;
	return 0;
}

void* hash_table_lookup(hashtable_t* ht, void *key)
{
	size_t idx0;
	hashentry_t* e;

	if (!ht || !key) return NULL;

	idx0 = hash_table_bucket(ht, key);

	e = ht->entries[idx0];
	while (e) {
		if (ht->compare_func(e->key, key)) {
			return e->value;
		}
		e = e->next;
	}
	return NULL;
}

void hash_table_remove(hashtable_t* ht, void *key)
{
	size_t idx0;
	hashentry_t* e;
	hashentry_t* last;

	if (!ht || !key) return;

	idx0 = hash_table_bucket(ht, key);

	// get the idx0 list
	e = ht->entries[idx0];
	last = e;
	while (e) {
		if (ht->compare_func(e->key, key)) {
			// found element, remove it from the list
			hashentry_t* old = e;
			if (e == ht->entries[idx0]) {
				ht->entries[idx0] = e->next;
			} else {
				last->next = e->next;
			}
			if (ht->free_func) {
				ht->free_func(old->value);
			}
			free(old);
			if (ht->count > 0) {
				ht->count--;
			}
			return;
		}
		last = e;
		e = e->next;
	}
}
