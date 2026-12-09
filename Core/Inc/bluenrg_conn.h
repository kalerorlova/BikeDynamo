/*
 * bluenrg_conn.h
 *
 *  Created on: Nov 27, 2026
 *      Author: Lera
 */

#ifndef INC_BLUENRG_CONN_H_
#define INC_BLUENRG_CONN_H_

#include <stdbool.h>

#define BLE_ACKLEN	4U

typedef enum {
	BLE_SLEEP = 0,
	BLE_ADVERTISING,
	BLE_CONNECTED
} ble_state;

int bleInit(void);
void setAdvertising(void);
void bleProcess(void);
void bleTerminate(void);
bool bleOn(void);

#endif /* INC_BLUENRG_CONN_H_ */
