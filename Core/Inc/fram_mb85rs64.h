/*
 * fram_mb85rs64.h
 *
 *  Created on: Nov 26, 2026
 *      Author: Lera
 */

#ifndef INC_FRAM_MB85RS64_H_
#define INC_FRAM_MB85RS64_H_

#include "stm32f4xx_hal.h"
#include "main.h"

typedef enum {
	FRAM_OK = 0,
	FRAM_ERR_SPI,
	FRAM_ERR_INIT,
	FRAM_ERR_SIZE
} fram_status_code;

fram_status_code framInit(SPI_HandleTypeDef* hspi2);

fram_status_code framRead(uint16_t addr, uint8_t* data, uint16_t size);

fram_status_code framWrite(uint16_t addr, uint8_t* data, uint16_t size);


#endif /* INC_FRAM_MB85RS64_H_ */
