/*
 * app.c
 *
 *  Created on: Nov 27, 2026
 *      Author: Lera
 */

#include "app.h"
#include "spi.h"
#include "fram_mb85rs64.h"
#include "pulse.h"
#include "usart.h"
#include "journal.h"
#include "sleepModes.h"
#include "bluenrg_conn.h"
#include <stdio.h>

// Checkpoint and sleep configurations
#if APP_MODE == B2
#define CHECKPOINT_CONST 	1U
#elif APP_MODE == B3
#define CHECKPOINT_CONST 	50U
#else
#define CHECKPOINT_CONST 	10U
#endif

#define JOURNAL_RECOVERY_RETRY 		1000U
#define CHECKPOINT_RETRY			100U
#define DIAG_PRINT_TIME				1000U
#define BLE_PERIOD					60U

static volatile bool powerLow = false;
static bool powerLowStatic = false;

static app_state app_st;
static uint32_t recoveredPulses = 0;
static uint32_t initPulses = 0;
static uint32_t pulseOnBegin = 0;
static uint32_t pulseTotal = 0;
static uint32_t committedPulses = 0;
static uint32_t diagTime = 0;
static uint32_t retryTime = 0;

static uint32_t pulsesPrev = 0;

static uint32_t ble_sync = 0;

int __io_putchar(int ch)			// print
{
    //ITM_SendChar((uint32_t)ch);   // SWO -> SWV ITM Data Console
	if (ch == '\n') {				// fix not printing
			uint8_t cr = '\r';
			HAL_UART_Transmit(&huart2, &cr, 1, 10);     // carriage return: back to column 0
		}
	HAL_UART_Transmit(&huart2, (uint8_t*) &ch, 1, 10);   // USART2 → ST-LINK virtual COM port
    return ch;
}

void appPowerThreshold(void) {
	powerLow = (HAL_GPIO_ReadPin(LOWPWR_GPIO_Port, LOWPWR_Pin) == GPIO_PIN_SET) ? 1 : 0;
}

bool getPowerLow(void) {
	return powerLowStatic;
}

bool getPowerLowLive(void) {
	return powerLow;
}

void testPersistence() {
	/*
	uint8_t data[10];
	fram_status_code st = framRead(0, data, 10);
	printf("read st=%d\n:", st);
	for (int i = 0; i < 10; i++) {
		printf(" %02X", data[i]);
	}
	printf("\n");
	char mes[] = "Hello, world!";
	st = framWrite(5, (uint8_t*)mes, 14);
	printf("wrote st=%d\n:", st);
	*/

	uint8_t data2[25];
	fram_status_code st = framRead(0, data2, 25);
	for (int i = 0; i < 25; i++) {
		printf(" %02X", data2[i]);
	}
	printf("\ntext: %s\n", (char* )&data2[5]);
	printf("\n");
	HAL_Delay(1000);
}


static void retrieveData(void) {
	journal_status_code st = journalRetrieve(&recoveredPulses);
	if (st == JOURNAL_OK) {
		//printf("APP: safe journal recovery of %lu pulses\n", (unsigned long) recoveredPulses);
		committedPulses = recoveredPulses;
		initPulses = getPulseCount();
		pulseOnBegin = recoveredPulses + initPulses;
		app_st = APP_OK;
	}
	else if (st == JOURNAL_INIT_ERR) {
		//printf("APP: no valid record, re-initializing the journal\n");
		app_st = APP_INIT_ERR;
		st = journalInit();
		if (st != JOURNAL_OK) {
			//printf("APP: journal init failed to a FRAM error\n");
			app_st = APP_FRAM_ERR;
		}
		else {
			//printf("APP: safe journal recovery of %lu pulses\n", (unsigned long) recoveredPulses);
			committedPulses = recoveredPulses;
			initPulses = getPulseCount();
			pulseOnBegin = recoveredPulses + initPulses;
			app_st = APP_OK;
		}
	}
	else {
		//printf("APP: journal recovery failed to a FRAM error\n");
		app_st = APP_FRAM_ERR;
	}
}

static void checkpoint(uint32_t pulses) {
	journal_status_code st = journalCheckpoint(pulses);
	if (st == JOURNAL_OK) {
		committedPulses = pulses;
		app_st = APP_OK;
	}
	else {
		//printf("APP: checkpoint failed\n");
		app_st = APP_CHECKPOINT_ERR;
	}
}

void appInit(void) {
	powerLow = (HAL_GPIO_ReadPin(LOWPWR_GPIO_Port, LOWPWR_Pin) == GPIO_PIN_SET) ? 1 : 0;
	pulseInit();
	fram_status_code st = framInit(&hspi2);
	bleInit();
	//printf("init st=%d\n", st);
	if (st != FRAM_OK) app_st = APP_FRAM_ERR;		// retryInit, should be redundant
	retrieveData();
	pulsesPrev = getPulseCount();
}

void appLoop(void) {
	//testPersistence();
	/*
	static uint32_t diagTime = 0;
	if (HAL_GetTick() - diagTime >= 10000U) {
		diagTime = HAL_GetTick();
		diagHallToSWV();
	}*/
	uint32_t currentTime = HAL_GetTick();
	uint32_t pulses = getPulseCount();
	powerLowStatic = powerLow;
	if (powerLowStatic) {
		bleTerminate();
		pulseTotal = pulseOnBegin + pulses - initPulses;
		if (pulseTotal != committedPulses) checkpoint(pulseTotal);
		gotoSleep(pulses);
		return;
	}
	if (pulsesPrev != pulses) {
		pulsesPrev = pulses;
		//printf("Pulse registered, %lu\n", pulses);
	}
	switch(app_st) {
	case APP_FRAM_ERR:
		if (currentTime - retryTime >= JOURNAL_RECOVERY_RETRY) {
			retryTime = currentTime;
			if (framInit(&hspi2) == FRAM_OK) retrieveData();
		}
		break;
	case APP_CHECKPOINT_ERR:
		if (currentTime - retryTime >= CHECKPOINT_RETRY) {
			retryTime = currentTime;
			pulseTotal = pulseOnBegin + pulses - initPulses;
			checkpoint(pulseTotal);
		}
		break;
	case APP_OK:
		pulseTotal = pulseOnBegin + pulses - initPulses;
		if (pulseTotal - committedPulses >= CHECKPOINT_CONST) checkpoint(pulseTotal);
		break;
	}
	if ((currentTime / 1000) + 1 - ble_sync >= BLE_PERIOD) {			// change
		ble_sync = currentTime / 1000 + 1;
		setAdvertising();
	}
	bleProcess();
	if (HAL_GetTick() - diagTime >= DIAG_PRINT_TIME) {
		diagTime = HAL_GetTick();
		diagHallToSWV();
	}
	if (!bleOn()) {				// SPI doesn't function when the MCU is in the Stop mode
		gotoSleep(pulses);
	}
}
