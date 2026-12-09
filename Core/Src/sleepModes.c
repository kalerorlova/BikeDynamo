/*
 * sleepModes.c
 *
 *  Created on: Nov 29, 2026
 *      Author: Lera
 */

#include "rtc.h"
#include "pulse.h"
#include "sleepModes.h"

#ifdef LOWPOWER
#define MODE 	1
#else
#define MODE	0
#endif

static uint32_t getRTCTime(void)
{
    RTC_TimeTypeDef time = { 0 };
    RTC_DateTypeDef date = { 0 };
    HAL_RTC_GetTime(&hrtc, &time, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &date, RTC_FORMAT_BIN);
    uint32_t ms = 1000U * (time.SecondFraction - time.SubSeconds) /
    		(time.SecondFraction + 1);
    return (time.Hours * 3600U + time.Minutes * 60U + time.Seconds) * 1000U + ms;
}

void gotoSleep (uint32_t observedPulses) {
//#ifdef LOWPOWER
	if (MODE || getPowerLow()) {
		__disable_irq();
		// return to main if pulse arrived or threshold changed
		if (getPulseCount() != observedPulses || getPowerLow() != getPowerLowLive()) {
			__enable_irq();
			return;
		}
		uint32_t sleepTime = getRTCTime();
		HAL_SuspendTick();
		HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);	// wait for irq
		HAL_ResumeTick();
		__enable_irq();

		__HAL_RTC_WRITEPROTECTION_DISABLE(&hrtc);
		HAL_RTC_WaitForSynchro(&hrtc);
		__HAL_RTC_WRITEPROTECTION_ENABLE(&hrtc);
		uint32_t wakeupTime = getRTCTime();

		uint32_t slept = wakeupTime - sleepTime;
		__disable_irq();
		uwTick += slept;
		__enable_irq();
	}
//#endif
}
