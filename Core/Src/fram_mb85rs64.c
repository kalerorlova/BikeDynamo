/*
 * fram_mb85rs64.c
 *
 *  Created on: Nov 26, 2026
 *      Author: Lera
 *      Datasheet: https://cdn-shop.adafruit.com/datasheets/MB85RS64V-DS501-00015-4v0-E.pdf
 */

#include "fram_mb85rs64.h"


// Status Registers

#define WPEN	(1U << 7)	// Write Protect (write/read with WRSR/RDSR)
#define BP1		(1U << 3)	// Block Protect (size of write protect block for WRITE)
#define BP0		(1U << 2)	// 				 (write/read with WRSR/RDSR)
#define WEL		(1U << 1)	// Write Enable Latch (indicates FRAM array & sr are writable
							//		set/reset with WREN/WRDI, read with RDSR
							//		reset after power ON, WRDI, at re after WRSR & WRITE


// Op-Codes (Commands)

#define WREN	0x06U		// Set WEL (WEL shall be set with the WREN command before
							// 		writing operation (WRSR & WRITE commands)
#define WRDI	0x04U		// Reset WEL
#define RDSR	0x05U		// Read Status Register
#define WRSR	0x01U		// Write Status Register
#define READ	0x03U		// Read Memory Code
#define WRITE	0x02U		// Write Memory Code
#define RDID	0x9fU		// Read Device ID


// Chip Select

#define CS_PORT 	FRAM_CS_GPIO_Port
#define CS_PIN 		FRAM_CS_Pin
#define CS_HIGH() 	HAL_GPIO_WritePin(CS_PORT, CS_PIN, GPIO_PIN_SET)
#define CS_LOW() 	HAL_GPIO_WritePin(CS_PORT, CS_PIN, GPIO_PIN_RESET)

// Electric Constants

#define WAIT_ON_POWER_ON	1U
#define FRAM_SIZE		   	8192U

static SPI_HandleTypeDef* fram_spi;

// Private helpers

static fram_status_code tx(const uint8_t* data, uint16_t size) {
	return (HAL_SPI_Transmit(fram_spi, data, size, 10) == HAL_OK) ?
			FRAM_OK : FRAM_ERR_SPI;
}

static fram_status_code rx(uint8_t* data, uint16_t size) {
	return (HAL_SPI_Receive(fram_spi, data, size, 10) == HAL_OK) ?
				FRAM_OK : FRAM_ERR_SPI;
}

// Public interface

fram_status_code framInit(SPI_HandleTypeDef* hspi2) {
	fram_spi = hspi2;

	CS_HIGH();						// Electrical requirement
	HAL_Delay(WAIT_ON_POWER_ON);

	uint8_t id[4] = {0};			// Check connectivity
	const uint8_t op = RDID;
	CS_LOW();
	fram_status_code st = tx(&op, 1);	// send RDID command
	if (st == FRAM_OK) st = rx(id, 4);	// should get 04 7F 03 02
	CS_HIGH();
	if (st != FRAM_OK) return st;
	if (id[0] != 0x04U || id[1] != 0x7fU || id[2] != 0x03U || id[3] != 0x02U) {
		return FRAM_ERR_INIT;
	}
	return FRAM_OK;
}

fram_status_code framWrite(uint16_t addr, uint8_t* data, uint16_t size) {
	fram_status_code st = addr + size <= FRAM_SIZE ? FRAM_OK : FRAM_ERR_SIZE;
	if (st != FRAM_OK) return st;

	const uint8_t op = WREN;				// send WREN to set WEL command
	CS_LOW();
	st = tx(&op, 1);

	CS_HIGH();
	if (st != FRAM_OK) return st;

	const uint8_t in[3] = { WRITE, (uint8_t) (addr >> 8), (uint8_t) addr };
	CS_LOW();
	st = tx(in, 3);
	if (st == FRAM_OK) st = tx(data, size);
	CS_HIGH();

	return st;
}

fram_status_code framRead(uint16_t addr, uint8_t* data, uint16_t size) {
	fram_status_code st = addr + size <= FRAM_SIZE ? FRAM_OK : FRAM_ERR_SIZE;
	if (st != FRAM_OK) return st;

	const uint8_t in[3] = { READ, (uint8_t) (addr >> 8), (uint8_t) addr };
	CS_LOW();
	st = tx(in, 3);
	if (st == FRAM_OK) st = rx(data, size);
	CS_HIGH();
	return st;
}










