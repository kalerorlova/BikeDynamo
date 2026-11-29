/*
 * pulse.h
 *
 *  Created on: Nov 28, 2026
 *      Author: Lera
 */

#ifndef INC_PULSE_H_
#define INC_PULSE_H_

#include <stdint.h>

#define WHEEL_D						720U
#define WHEEL_CIRCUMFERENCE_MM		2261U

void pulseInit(void);
uint32_t getPulseCount(void);
uint64_t getDistance(uint32_t numPulses);
uint32_t getStartupTime(void);
void diagHallToSWV(void);

#endif /* INC_PULSE_H_ */
