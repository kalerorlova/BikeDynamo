/*
 * app.h
 *
 *  Created on: Nov 27, 2026
 *      Author: Lera
 */

#include <stdbool.h>

#ifndef INC_APP_H_
#define INC_APP_H_

#define B0			0
#define B1			1
#define B2			2
#define B3			3
#define APP_MODE			B0

typedef enum {
	APP_OK,
	APP_INIT_ERR,
	APP_FRAM_ERR,
	APP_CHECKPOINT_ERR
} app_state;

void appInit(void);
void appLoop(void);
void appPowerThreshold(void);
bool getPowerLow(void);
bool getPowerLowLive(void);

#endif /* INC_APP_H_ */
