/*
 * pulse.c
 *
 *  Created on: Nov 28, 2026
 *      Author: Lera
 */

#include "pulse.h"
#include <stdio.h>
#include "main.h"
#include "app.h"

static volatile uint32_t pulseCount;
static uint32_t startupTime;


static inline void onPulse(void) { pulseCount++; }

// Init pulse counting
void pulseInit(void) {
	__disable_irq();			// disable irq so to not lose pulses during init
	__HAL_GPIO_EXTI_CLEAR_IT(HALSENS_IRQ_Pin);		// clear pending irq
	pulseCount = 0;
	__enable_irq();
	startupTime = HAL_GetTick();
}

// IRQ callback
void HAL_GPIO_EXTI_Callback(uint16_t gpioPin) {
	if (gpioPin == HALSENS_IRQ_Pin) onPulse();
	else if (gpioPin == LOWPWR_Pin) appPowerThreshold();
}

uint32_t getPulseCount(void) { return pulseCount; }
uint64_t getDistance(uint32_t numPulses) { return (uint64_t) numPulses * WHEEL_CIRCUMFERENCE_MM; }
uint32_t getStartupTime(void) {return startupTime; }

void diagHallToSWV(void) {
	uint32_t numPulses = getPulseCount();
	uint64_t dist = getDistance(numPulses);
	uint32_t t = getStartupTime();
	/*
	printf("Pulse diagnostics: pulsesCaptured = %lu, distance = %lu.%03lu m, startup at %lu ms\n",
			(unsigned long) numPulses, (unsigned long) (dist / 1000U),
			(unsigned long) (dist % 1000U), (unsigned long) t);
			*/
}







