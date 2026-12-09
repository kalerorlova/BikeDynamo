/*
 * journal.h
 *
 *  Created on: Nov 28, 2026
 *      Author: Lera
 */

#ifndef INC_JOURNAL_H_
#define INC_JOURNAL_H_

#include <stdint.h>
#include <stdbool.h>

#define JOURNAL_V	1U
#define JOURNAL_SLOT_A				0x0000U
#define JOURNAL_SLOT_B				0x0020U
#define JOURNAL_COMMIT				0xABCDE987

typedef struct {
	uint16_t version;
	uint16_t epoch;
	uint32_t deviceIdentity;
	uint32_t genNumber;
	uint32_t pulseTotal;
	uint16_t wheelC;
	uint16_t recordLen;
	uint32_t checksum;
	uint32_t commit;
} journal_entry;

typedef enum {
	JOURNAL_OK = 0,
	JOURNAL_INIT_ERR,
	JOURNAL_FRAM_ERR

} journal_status_code;

journal_status_code journalRetrieve(uint32_t* pulseTotal);
journal_status_code journalInit(void);
journal_status_code journalCheckpoint(uint32_t pulseTotal);
bool getJournal(journal_entry* entry);

#endif /* INC_JOURNAL_H_ */
