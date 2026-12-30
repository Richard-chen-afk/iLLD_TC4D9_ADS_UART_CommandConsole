/**********************************************************************************************************************
 * UART interface for the command console and AN41 diagnostic output.
 *********************************************************************************************************************/
#ifndef UART_H_
#define UART_H_

#include "Ifx_Types.h"

#define UART_STATUS_NOT_INITIALIZED  (0u)
#define UART_STATUS_READY            (1u)
#define UART_STATUS_INIT_ERROR       (2u)
#define UART_STATUS_TX_ERROR         (3u)

extern volatile uint8 g_uartStatus;

boolean initUART(void);
boolean readUARTByte(uint8 *data);
boolean writeUARTText(const char *text);
boolean sendADCValue(uint16 rawValue);
boolean sendSamplingStatus(boolean samplingEnabled);
boolean sendLedModeStatus(const char *modeName);
boolean sendGpioLoopbackStatus(boolean commandedOutputHigh,
                               boolean outputPinHigh,
                               boolean inputPinHigh);

#endif /* UART_H_ */
