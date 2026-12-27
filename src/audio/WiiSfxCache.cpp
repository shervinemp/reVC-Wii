#ifdef AUDIO_WII

#include <gccore.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#include "WiiSfxCache.h"

namespace {

static uint32_t
align32(uint32_t size)
{
	return (size + 31u) & ~31u;
}

}

WiiSfxCache::WiiSfxCache()
 : m_file(NULL), m_entries(NULL), m_sampleCount(0), m_budget(0),
	m_residentBytes(0), m_lruHead(NoEntry), m_lruTail(NoEntry), m_hits(0),
	m_misses(0), m_evictions(0)
{
}

WiiSfxCache::~WiiSfxCache()
{
	Shutdown();
}

bool
WiiSfxCache::Initialise(FILE *file, uint32_t sampleCount, uint32_t budget)
{
	Shutdown();
	if(file == NULL || sampleCount == 0 || budget < 32)
		return false;

	m_entries = (Entry*)calloc(sampleCount, sizeof(Entry));
	if(m_entries == NULL)
		return false;

	m_file = file;
	m_sampleCount = sampleCount;
	m_budget = budget & ~31u;
	return true;
}

void
WiiSfxCache::Shutdown()
{
	if(m_entries != NULL){
		for(uint32_t i = 0; i < m_sampleCount; i++)
			free(m_entries[i].data);
		free(m_entries);
	}
	m_file = NULL;
	m_entries = NULL;
	m_sampleCount = 0;
	m_budget = 0;
	m_residentBytes = 0;
	m_lruHead = NoEntry;
	m_lruTail = NoEntry;
	m_hits = 0;
	m_misses = 0;
	m_evictions = 0;
}

/* Intrusive LRU list: m_lruHead is the oldest resident entry and m_lruTail
 * the newest.  Acquisitions update order in O(1); eviction walks only past
 * pinned entries instead of scanning the whole sample table on every miss. */
void
WiiSfxCache::LinkMostRecent(uint32_t index)
{
	Entry &entry = m_entries[index];
	entry.prev = m_lruTail;
	entry.next = NoEntry;
	if(m_lruTail != NoEntry)
		m_entries[m_lruTail].next = index;
	else
		m_lruHead = index;
	m_lruTail = index;
}

void
WiiSfxCache::Unlink(uint32_t index)
{
	Entry &entry = m_entries[index];
	if(entry.prev != NoEntry)
		m_entries[entry.prev].next = entry.next;
	else
		m_lruHead = entry.next;
	if(entry.next != NoEntry)
		m_entries[entry.next].prev = entry.prev;
	else
		m_lruTail = entry.prev;
	entry.prev = NoEntry;
	entry.next = NoEntry;
}

void
WiiSfxCache::Touch(uint32_t index)
{
	if(m_lruTail == index)
		return;
	Unlink(index);
	LinkMostRecent(index);
}

const uint8_t*
WiiSfxCache::Acquire(uint32_t sample, uint32_t offset, uint32_t size)
{
	if(m_entries == NULL || sample >= m_sampleCount || size == 0)
		return NULL;

	Entry &entry = m_entries[sample];
	if(entry.data != NULL){
		Touch(sample);
		if(entry.dataSize != size)
			return NULL;
		entry.pins++;
		m_hits++;
		return entry.data;
	}

	uint32_t allocationSize = align32(size);
	if(allocationSize > m_budget || !MakeRoom(allocationSize))
		return NULL;

	uint8_t *data = (uint8_t*)memalign(32, allocationSize);
	if(data == NULL)
		return NULL;
	if(fseek(m_file, (long)offset, SEEK_SET) != 0 ||
	   fread(data, 1, size, m_file) != size){
		free(data);
		return NULL;
	}
	if(allocationSize > size)
		memset(data + size, 0, allocationSize - size);
	DCFlushRange(data, allocationSize);

	entry.data = data;
	entry.allocationSize = allocationSize;
	entry.dataSize = size;
	entry.pins = 1;
	LinkMostRecent(sample);
	m_residentBytes += allocationSize;
	m_misses++;
	return entry.data;
}

void
WiiSfxCache::Release(uint32_t sample)
{
	if(m_entries == NULL || sample >= m_sampleCount)
		return;
	Entry &entry = m_entries[sample];
	if(entry.pins > 0)
		entry.pins--;
}

bool
WiiSfxCache::MakeRoom(uint32_t required)
{
	while(m_residentBytes > m_budget - required)
		if(!EvictLeastRecentlyUsed())
			return false;
	return true;
}

bool
WiiSfxCache::EvictLeastRecentlyUsed()
{
	for(uint32_t i = m_lruHead; i != NoEntry; i = m_entries[i].next){
		Entry &entry = m_entries[i];
		if(entry.data != NULL && entry.pins == 0){
			Evict(i);
			return true;
		}
	}
	return false;
}

void
WiiSfxCache::Evict(uint32_t index)
{
	Entry &entry = m_entries[index];
	Unlink(index);
	free(entry.data);
	m_residentBytes -= entry.allocationSize;
	memset(&entry, 0, sizeof(entry));
	entry.prev = NoEntry;
	entry.next = NoEntry;
	m_evictions++;
}

#endif
