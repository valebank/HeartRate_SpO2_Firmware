#ifndef I2CREGISTERS_H_
#define I2CREGISTERS_H_

/*
 * Internal helpers shared by the I2C driver translation units.
 * Kept out of the public headers so the controller's register definitions do
 * not leak into the rest of the application.
 */

#include "I2cBase.h"
#include "stm32f4xx_hal.h"

/** Returns the register block of the given I2C peripheral. */
I2C_TypeDef *GetI2cPointer(I2cBase::I2cNumberEnum i2cNumber);

/**
 * Clears the ADDR flag, which requires reading SR1 followed by SR2.
 * Until it is cleared the peripheral stretches SCL low.
 */
inline void ClearAddressFlag(I2C_TypeDef *i2c)
{
  volatile uint32_t temporary = i2c->SR1;
  temporary = i2c->SR2;
  (void)temporary;
}

#endif /* I2CREGISTERS_H_ */
