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
/* _CRT_RAND_S must be defined before stdlib.h is included */
#if defined(_WIN32) && !defined(_CRT_RAND_S)
#define _CRT_RAND_S
#endif
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif
#include "hashtable.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif
#ifdef HAVE_GETRANDOM
#include <sys/random.h>
#endif

#define HASH_TABLE_INITIAL_CAPACITY 512

/* Per-table random seed so hash-flooding key sets cannot be precomputed.
 * Falls back to mixing time/address/counter where no OS RNG is available;
 * that is weaker, but still defeats offline precomputation for a given run. */
static uint64_t hash_table_random_seed(void)
{
	uint64_t seed = 0;
#ifdef _WIN32
	unsigned int lo = 0, hi = 0;
	if (rand_s(&lo) == 0 && rand_s(&hi) == 0) {
		seed = ((uint64_t)hi << 32) | lo;
		if (seed != 0) {
			return seed;
		}
	}
#else
#if defined(HAVE_GETRANDOM)
	if (getrandom(&seed, sizeof(seed), 0) == (ssize_t)sizeof(seed) && seed != 0) {
		return seed;
	}
#elif defined(HAVE_ARC4RANDOM_BUF)
	arc4random_buf(&seed, sizeof(seed));
	if (seed != 0) {
		return seed;
	}
#endif
	FILE* f = fopen("/dev/urandom", "rb");
	if (f) {
		size_t n = fread(&seed, 1, sizeof(seed), f);
		fclose(f);
		if (n == sizeof(seed) && seed != 0) {
			return seed;
		}
	}
#endif
	static uint64_t counter = 0;
	uint64_t now;
#ifdef _WIN32
	LARGE_INTEGER qpc;
	if (QueryPerformanceCounter(&qpc)) {
		now = (uint64_t)qpc.QuadPart;
	} else {
		now = (uint64_t)time(NULL);
	}
#else
	struct timespec ts;
	if (clock_gettime(CLOCK_REALTIME, &ts) == 0) {
		now = ((uint64_t)ts.tv_sec << 32) ^ (uint64_t)ts.tv_nsec;
	} else {
		now = (uint64_t)time(NULL);
	}
#endif
	counter += 0x9e3779b97f4a7c15ULL;
	seed = counter ^ ((uint64_t)(uintptr_t)&seed << 16) ^ now;
	seed ^= seed >> 33;
	seed *= 0xff51afd7ed558ccdULL;
	seed ^= seed >> 33;
	return seed ? seed : 0x9e3779b97f4a7c15ULL;
}

#define SIPROUND do { \
	v0 += v1; v1 = (v1 << 13) | (v1 >> 51); v1 ^= v0; \
	v0 = (v0 << 32) | (v0 >> 32); \
	v2 += v3; v3 = (v3 << 16) | (v3 >> 48); v3 ^= v2; \
	v0 += v3; v3 = (v3 << 21) | (v3 >> 43); v3 ^= v0; \
	v2 += v1; v1 = (v1 << 17) | (v1 >> 47); v1 ^= v2; \
	v2 = (v2 << 32) | (v2 >> 32); \
} while (0)

uint64_t hash_table_keyed_hash(const void *data, size_t len, uint64_t seed)
{
	/* SipHash-2-4 with a 128-bit key derived from the per-table seed. */
	uint64_t k0 = seed;
	uint64_t k1 = seed ^ 0x9e3779b97f4a7c15ULL;
	k1 ^= k1 >> 33; k1 *= 0xff51afd7ed558ccdULL; k1 ^= k1 >> 33;
	uint64_t v0 = k0 ^ 0x736f6d6570736575ULL;
	uint64_t v1 = k1 ^ 0x646f72616e646f6dULL;
	uint64_t v2 = k0 ^ 0x6c7967656e657261ULL;
	uint64_t v3 = k1 ^ 0x7465646279746573ULL;
	const unsigned char *p = (const unsigned char*)data;
	size_t remaining = len;
	while (remaining >= 8) {
		uint64_t m;
		memcpy(&m, p, 8);
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
		m = __builtin_bswap64(m);
#endif
		v3 ^= m;
		SIPROUND; SIPROUND;
		v0 ^= m;
		p += 8;
		remaining -= 8;
	}
	uint64_t last = (uint64_t)(len & 0xff) << 56;
	for (size_t i = 0; i < remaining; i++) {
		last |= (uint64_t)p[i] << (8 * i);
	}
	v3 ^= last;
	SIPROUND; SIPROUND;
	v0 ^= last;
	v2 ^= 0xff;
	SIPROUND; SIPROUND; SIPROUND; SIPROUND;
	return v0 ^ v1 ^ v2 ^ v3;
}

hashtable_t* hash_table_new(hash_func_t hash_func, compare_func_t compare_func, free_func_t free_func)
{
	hashtable_t* ht = (hashtable_t*)malloc(sizeof(hashtable_t));
	if (!ht) {
		return NULL;
	}
	ht->capacity = HASH_TABLE_INITIAL_CAPACITY;
	ht->entries = (hashentry_t**)calloc(ht->capacity, sizeof(hashentry_t*));
	if (!ht->entries) {
		free(ht);
		return NULL;
	}
	ht->count = 0;
	ht->seed = hash_table_random_seed();
	ht->hash_func = hash_func;
	ht->compare_func = compare_func;
	ht->free_func = free_func;
	return ht;
}

void hash_table_destroy(hashtable_t *ht)
{
	if (!ht) return;

	for (size_t i = 0; i < ht->capacity; i++) {
		hashentry_t* e = ht->entries[i];
		while (e) {
			if (ht->free_func) {
				ht->free_func(e->value);
			}
			hashentry_t* old = e;
			e = e->next;
			free(old);
		}
	}
	free(ht->entries);
	free(ht);
}

/* Grow (rehash) when the load factor would exceed 1, so bucket chains stay
 * short even for very large dictionaries. Failure keeps the old table. */
static void hash_table_maybe_grow(hashtable_t* ht)
{
	if (ht->count + 1 <= ht->capacity) {
		return;
	}
	size_t new_capacity = ht->capacity * 2;
	if (new_capacity < ht->capacity || new_capacity > SIZE_MAX / sizeof(hashentry_t*)) {
		return;
	}
	hashentry_t** new_entries = (hashentry_t**)calloc(new_capacity, sizeof(hashentry_t*));
	if (!new_entries) {
		return;
	}
	for (size_t i = 0; i < ht->capacity; i++) {
		hashentry_t* e = ht->entries[i];
		while (e) {
			hashentry_t* next = e->next;
			size_t idx = ht->hash_func(e->key, ht->seed) & (new_capacity - 1);
			e->next = new_entries[idx];
			new_entries[idx] = e;
			e = next;
		}
	}
	free(ht->entries);
	ht->entries = new_entries;
	ht->capacity = new_capacity;
}

int hash_table_insert(hashtable_t* ht, void *key, void *value)
{
	if (!ht || !key) return -1;

	size_t idx0 = ht->hash_func(key, ht->seed) & (ht->capacity - 1);

	hashentry_t* e = ht->entries[idx0];
	while (e) {
		if (ht->compare_func(e->key, key)) {
			e->value = value;
			return 0;
		}
		e = e->next;
	}

	hashentry_t* entry = (hashentry_t*)malloc(sizeof(hashentry_t));
	if (!entry) {
		return -1;
	}
	entry->key = key;
	entry->value = value;
	entry->next = ht->entries[idx0];
	ht->entries[idx0] = entry;
	ht->count++;
	hash_table_maybe_grow(ht);
	return 0;
}

void* hash_table_lookup(hashtable_t* ht, void *key)
{
	if (!ht || !key) return NULL;
	size_t idx0 = ht->hash_func(key, ht->seed) & (ht->capacity - 1);

	hashentry_t* e = ht->entries[idx0];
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
	if (!ht || !key) return;

	size_t idx0 = ht->hash_func(key, ht->seed) & (ht->capacity - 1);

	hashentry_t* e = ht->entries[idx0];
	hashentry_t* last = e;
	while (e) {
		if (ht->compare_func(e->key, key)) {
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
			if (ht->count > 0) ht->count--;
			return;
		}
		last = e;
		e = e->next;
	}
}
