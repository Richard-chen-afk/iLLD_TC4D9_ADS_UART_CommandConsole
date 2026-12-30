/**********************************************************************************************************************
 * UART command console interface.
 *********************************************************************************************************************/
#ifndef CONSOLE_H_
#define CONSOLE_H_

#include "Ifx_Types.h"

void consoleInit(void);
void consolePoll(void);
boolean consoleCommandInProgress(void);

#endif /* CONSOLE_H_ */
