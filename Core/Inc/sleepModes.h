/*
 * sleepModes.h
 *
 *  Created on: Nov 29, 2026
 *      Author: Lera
 */

#ifndef INC_SLEEPMODES_H_
#define INC_SLEEPMODES_H_

#include "app.h"

#if APP_MODE != B0
#define LOWPOWER
#endif


void gotoSleep(uint32_t observedPulses);


#endif /* INC_SLEEPMODES_H_ */
