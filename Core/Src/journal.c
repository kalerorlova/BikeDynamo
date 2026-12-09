/*
 * journal.c
 *
 *  Created on: Nov 28, 2026
 *      Author: Lera
 */

#include "journal.h"
#include "pulse.h"
#include "fram_mb85rs64.h"
#include <stdbool.h>
#include <string.h>

#define CHECKSUMMED_DATA 	20U			// Based on the layout (checksum offset)
#define COMMIT_DATA			24U			// Based on the layout (commit offset)

static uint16_t maxEpoch = 0;
static int8_t latestEntry = -1;
static journal_entry latestRecord;


// The standard crc-32 IEEE 802.3 algorithm for checksum calculation
static uint32_t crc32 (const uint8_t *data, size_t length) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < length; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
        	crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320 : crc >> 1;
        }
    }
    return crc ^ 0xFFFFFFFF;
}

// Get device identity (checksum of values returned by HAL)
static uint32_t getDeviceIdentity(void) {
	uint32_t uid[3] = { HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2() };
	return crc32((const uint8_t*) uid, sizeof(uid));
}

static bool validateEntry(journal_entry* entry) {
	return entry->version == JOURNAL_V && entry->commit == JOURNAL_COMMIT
			&& entry->checksum == crc32((const uint8_t*) entry, CHECKSUMMED_DATA)
			&& entry->deviceIdentity == getDeviceIdentity()
			&& entry->recordLen == sizeof(journal_entry);
}

static bool writeProtect(uint16_t addr, uint8_t* data, uint16_t size) {
	if (framWrite(addr, data, size) != FRAM_OK) return false;				// write info
	uint8_t readBack[size];
	if (framRead(addr, readBack, size) != FRAM_OK) return false;			// verify it got written correctly
	return memcmp(readBack, data, size) == 0;
}

static journal_status_code journalCommit(journal_entry* entry) {
	uint16_t addr = (latestEntry == 0) ? JOURNAL_SLOT_B : JOURNAL_SLOT_A;
	entry->checksum = crc32((const uint8_t*) entry, CHECKSUMMED_DATA);
	entry->commit = 0;
	// Invalidate entry (0 in commit), write all data, write commit
	uint32_t commit = 0;
	if (!writeProtect(addr + COMMIT_DATA, (uint8_t*)&commit, 4)) return JOURNAL_FRAM_ERR;
	if (!writeProtect(addr, (uint8_t*) entry, COMMIT_DATA)) return JOURNAL_FRAM_ERR;
	commit = JOURNAL_COMMIT;
	if (!writeProtect(addr + COMMIT_DATA, (uint8_t*)&commit, 4)) return JOURNAL_FRAM_ERR;
	entry->commit = JOURNAL_COMMIT;
	latestEntry = (addr == JOURNAL_SLOT_B) ? 1 : 0;
	latestRecord = *entry;
	return JOURNAL_OK;
}

// Called to see if there is a valid entry
journal_status_code journalRetrieve(uint32_t* pulsesStored) {
	journal_entry entries[2];
	bool valid[2];
	fram_status_code framA = framRead(JOURNAL_SLOT_A, (uint8_t*)&entries[0], sizeof(entries[0]));
	fram_status_code framB = framRead(JOURNAL_SLOT_B, (uint8_t*)&entries[1], sizeof(entries[1]));
	if (framA != FRAM_OK || framB != FRAM_OK) return JOURNAL_FRAM_ERR;
	valid[0] = validateEntry(&entries[0]);
	valid[1] = validateEntry(&entries[1]);

	maxEpoch = (entries[0].commit != JOURNAL_COMMIT && entries[1].commit != JOURNAL_COMMIT)
			? 0 : entries[0].epoch;	// all entries should have the correct epoch
	if (valid[0] && valid[1])
		latestEntry = entries[0].genNumber > entries[1].genNumber ? 0 : 1;
	else if (valid[0]) latestEntry = 0;
	else if (valid[1]) latestEntry = 1;
	else return JOURNAL_INIT_ERR;

	maxEpoch = entries[latestEntry].epoch;
	latestRecord = entries[latestEntry];
	*pulsesStored = latestRecord.pulseTotal;
	return JOURNAL_OK;
}

// Called on first ever init or complete loss of data
journal_status_code journalInit(void) {

	// on init, all FRAM memory is treated as garbage values EXCEPT epoch
	//uint8_t empty[64] = { 0 };
	//framWrite(0, empty, 64);

	// write to the first slot
	journal_entry entry;
	entry.version = JOURNAL_V;
	entry.genNumber = 0;
	entry.pulseTotal = 0;
	entry.wheelC = WHEEL_CIRCUMFERENCE_MM;
	entry.recordLen = sizeof(entry);
	entry.deviceIdentity = getDeviceIdentity();
	entry.epoch = (latestEntry == -1) ? maxEpoch + 1 : maxEpoch;

	return journalCommit(&entry);
}

journal_status_code journalCheckpoint(uint32_t pulseTotal) {
	if (latestEntry == -1) return JOURNAL_INIT_ERR;
	journal_entry entry = latestRecord;
	entry.genNumber += 1;
	entry.pulseTotal = pulseTotal;
	return journalCommit(&entry);
}

bool getJournal(journal_entry* entry) {
	if (latestEntry != -1) {
		*entry = latestRecord;
		return true;
	}
	return false;
}












