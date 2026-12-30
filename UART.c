/**********************************************************************************************************************
 * ASCLIN0 full-duplex UART for the board command console.
 *********************************************************************************************************************/
#include "Ifx_Cfg.h"
#include "IfxAsclin_Asc.h"
#include "IfxAsclin_PinMap.h"
#include "IfxStm.h"
#include "UART.h"

#define UART_BAUD_RATE_BPS             (115200.0f)
#define UART_TX_BUFFER_SIZE            (64u)
#define UART_RX_BUFFER_SIZE            (128u)
#define UART_WRITE_TIMEOUT_MS          (20u)
#define UART_TEXT_MAX_LENGTH           (128u)
#define UART_ADC_MAX_DIGITS             (5u)
#define UART_TX_PRIORITY                (20)
#define UART_RX_PRIORITY                (21)
#define UART_ERROR_PRIORITY             (22)
#define UART_ADC_PREFIX                 "AN41 raw="
#define UART_TX_MESSAGE_SIZE            ((sizeof(UART_ADC_PREFIX) - 1u) + UART_ADC_MAX_DIGITS + 2u)
#define UART_GPIO_PREFIX                "GPIO loopback CMD="
#define UART_GPIO_OUTPUT_PREFIX         " P00.6="
#define UART_GPIO_INPUT_PREFIX          " P00.7="
#define UART_GPIO_MATCH_SUFFIX          " MATCH\r\n"
#define UART_GPIO_MISMATCH_SUFFIX       " MISMATCH\r\n"
#define UART_LED_MODE_PREFIX            "LED mode="
#define UART_LED_MODE_SUFFIX            "\r\n"
#define UART_LED_MODE_NAME_MAX_LENGTH   (8u)
#define UART_LED_MODE_MESSAGE_SIZE      ((sizeof(UART_LED_MODE_PREFIX) - 1u) + \
                                         UART_LED_MODE_NAME_MAX_LENGTH + \
                                         (sizeof(UART_LED_MODE_SUFFIX) - 1u))
#define UART_GPIO_MESSAGE_SIZE          ((sizeof(UART_GPIO_PREFIX) - 1u) + 1u + \
                                         (sizeof(UART_GPIO_OUTPUT_PREFIX) - 1u) + 1u + \
                                         (sizeof(UART_GPIO_INPUT_PREFIX) - 1u) + 1u + \
                                         (sizeof(UART_GPIO_MISMATCH_SUFFIX) - 1u))

static IfxAsclin_Asc g_uartAsc;
static uint8 g_uartTxBuffer[UART_TX_BUFFER_SIZE + sizeof(Ifx_Fifo) + 8u];
static uint8 g_uartRxBuffer[UART_RX_BUFFER_SIZE + sizeof(Ifx_Fifo) + 8u];
static boolean g_uartInitialized = FALSE;

volatile uint8 g_uartStatus = UART_STATUS_NOT_INITIALIZED;

static const IfxAsclin_Asc_Pins g_uartPins = {
    NULL_PTR,                              IfxPort_InputMode_pullUp,    /* CTS unused */
    &IfxAsclin0_RXA_F_P14_1_IN,            IfxPort_InputMode_noPullDevice,
    NULL_PTR,                              IfxPort_OutputMode_pushPull, /* RTS unused */
    &IfxAsclin0_TX_F_P14_0_OUT,            IfxPort_OutputMode_pushPull,
    IfxPort_PadDriver_cmosAutomotiveSpeed1
};

#if (IFX_CFG_COMPILE_AS_VM == 1)
#define UART_INTERRUPT_VM_ID              IfxSrc_VmId_1
#else
#define UART_INTERRUPT_VM_ID              IfxSrc_VmId_0
#endif

IFX_INTERRUPT(UART_txISR, 0, UART_TX_PRIORITY)
{
    IfxAsclin_Asc_isrTransmit(&g_uartAsc);
}

IFX_INTERRUPT(UART_rxISR, 0, UART_RX_PRIORITY)
{
    IfxAsclin_Asc_isrReceive(&g_uartAsc);
}

IFX_INTERRUPT(UART_errorISR, 0, UART_ERROR_PRIORITY)
{
    IfxAsclin_Asc_isrError(&g_uartAsc);
}

boolean initUART(void)
{
    IfxAsclin_Asc_Config uartConfig;
    IfxAsclin_Status initStatus;

    g_uartInitialized = FALSE;
    g_uartStatus = UART_STATUS_NOT_INITIALIZED;

    IfxAsclin_Asc_initModuleConfig(&uartConfig, &MODULE_ASCLIN0);
    uartConfig.baudrate.baudrate = UART_BAUD_RATE_BPS;
    uartConfig.frame.dataLength = IfxAsclin_DataLength_8;
    uartConfig.frame.parityBit = FALSE;
    uartConfig.frame.stopBit = IfxAsclin_StopBit_1;
    uartConfig.pins = &g_uartPins;

    uartConfig.interrupt.txPriority = UART_TX_PRIORITY;
    uartConfig.interrupt.rxPriority = UART_RX_PRIORITY;
    uartConfig.interrupt.erPriority = UART_ERROR_PRIORITY;
    uartConfig.interrupt.typeOfService = IfxSrc_Tos_cpu0;
    uartConfig.interrupt.vmId = UART_INTERRUPT_VM_ID;

    uartConfig.txBuffer = g_uartTxBuffer;
    uartConfig.txBufferSize = UART_TX_BUFFER_SIZE;
    uartConfig.rxBuffer = g_uartRxBuffer;
    uartConfig.rxBufferSize = UART_RX_BUFFER_SIZE;

    initStatus = IfxAsclin_Asc_initModule(&g_uartAsc, &uartConfig);
    if (initStatus != IfxAsclin_Status_noError)
    {
        g_uartStatus = UART_STATUS_INIT_ERROR;
        return FALSE;
    }

    g_uartInitialized = TRUE;
    g_uartStatus = UART_STATUS_READY;
    return TRUE;
}

boolean readUARTByte(uint8 *data)
{
    Ifx_SizeT count = 1u;

    if ((g_uartInitialized != TRUE) || (data == NULL_PTR))
    {
        return FALSE;
    }

    if (IfxAsclin_Asc_getReadCount(&g_uartAsc) <= 0)
    {
        return FALSE;
    }

    return IfxAsclin_Asc_read(&g_uartAsc, data, &count, (Ifx_TickTime)0u);
}

boolean writeUARTText(const char *text)
{
    Ifx_SizeT textLength = 0u;
    Ifx_SizeT bytesToWrite;
    boolean writeOk;

    if ((g_uartInitialized != TRUE) || (text == NULL_PTR))
    {
        return FALSE;
    }

    while ((textLength < UART_TEXT_MAX_LENGTH) && (text[textLength] != '\0'))
    {
        textLength++;
    }

    if (textLength >= UART_TEXT_MAX_LENGTH)
    {
        return FALSE;
    }

    if (textLength == 0u)
    {
        return TRUE;
    }

    bytesToWrite = textLength;
    writeOk = IfxAsclin_Asc_write(&g_uartAsc,
                                  text,
                                  &bytesToWrite,
                                  (Ifx_TickTime)IfxStm_getTicksFromMilliseconds(UART_WRITE_TIMEOUT_MS));

    return ((writeOk == TRUE) && (bytesToWrite == 0u)) ? TRUE : FALSE;
}

boolean sendADCValue(uint16 rawValue)
{
    uint8 message[UART_TX_MESSAGE_SIZE];
    uint8 digits[UART_ADC_MAX_DIGITS];
    uint8 digitCount = 0u;
    Ifx_SizeT messageLength = 0u;
    Ifx_SizeT index;
    Ifx_SizeT bytesToWrite;
    boolean writeOk;

    if (g_uartInitialized != TRUE)
    {
        return FALSE;
    }

    for (index = 0u; index < (sizeof(UART_ADC_PREFIX) - 1u); index++)
    {
        message[messageLength] = (uint8)UART_ADC_PREFIX[index];
        messageLength++;
    }

    do
    {
        digits[digitCount] = (uint8)(rawValue % 10u);
        rawValue = (uint16)(rawValue / 10u);
        digitCount++;
    } while ((rawValue != 0u) && (digitCount < UART_ADC_MAX_DIGITS));

    while (digitCount > 0u)
    {
        digitCount--;
        message[messageLength] = (uint8)('0' + digits[digitCount]);
        messageLength++;
    }

    message[messageLength] = (uint8)'\r';
    messageLength++;
    message[messageLength] = (uint8)'\n';
    messageLength++;

    bytesToWrite = messageLength;
    writeOk = IfxAsclin_Asc_write(&g_uartAsc,
                                  message,
                                  &bytesToWrite,
                                  (Ifx_TickTime)IfxStm_getTicksFromMilliseconds(UART_WRITE_TIMEOUT_MS));

    if ((writeOk != TRUE) || (bytesToWrite != 0u))
    {
        return FALSE;
    }

    return TRUE;
}

boolean sendSamplingStatus(boolean samplingEnabled)
{
    const char *message;
    Ifx_SizeT bytesToWrite;
    boolean writeOk;

    if (g_uartInitialized != TRUE)
    {
        return FALSE;
    }

    if (samplingEnabled == TRUE)
    {
        message = "ADC stream resumed\r\n";
        bytesToWrite = (Ifx_SizeT)(sizeof("ADC stream resumed\r\n") - 1u);
    }
    else
    {
        message = "ADC stream paused\r\n";
        bytesToWrite = (Ifx_SizeT)(sizeof("ADC stream paused\r\n") - 1u);
    }

    writeOk = IfxAsclin_Asc_write(&g_uartAsc,
                                  message,
                                  &bytesToWrite,
                                  (Ifx_TickTime)IfxStm_getTicksFromMilliseconds(UART_WRITE_TIMEOUT_MS));

    if ((writeOk != TRUE) || (bytesToWrite != 0u))
    {
        return FALSE;
    }

    return TRUE;
}

boolean sendLedModeStatus(const char *modeName)
{
    uint8 message[UART_LED_MODE_MESSAGE_SIZE];
    Ifx_SizeT messageLength = 0u;
    Ifx_SizeT index;
    Ifx_SizeT modeNameLength = 0u;
    Ifx_SizeT bytesToWrite;
    boolean writeOk;

    if ((g_uartInitialized != TRUE) || (modeName == NULL_PTR))
    {
        return FALSE;
    }

    while ((modeNameLength < UART_LED_MODE_NAME_MAX_LENGTH) && (modeName[modeNameLength] != '\0'))
    {
        modeNameLength++;
    }

    if (modeNameLength >= UART_LED_MODE_NAME_MAX_LENGTH)
    {
        return FALSE;
    }

    for (index = 0u; index < (sizeof(UART_LED_MODE_PREFIX) - 1u); index++)
    {
        message[messageLength] = (uint8)UART_LED_MODE_PREFIX[index];
        messageLength++;
    }

    for (index = 0u; index < modeNameLength; index++)
    {
        message[messageLength] = (uint8)modeName[index];
        messageLength++;
    }

    for (index = 0u; index < (sizeof(UART_LED_MODE_SUFFIX) - 1u); index++)
    {
        message[messageLength] = (uint8)UART_LED_MODE_SUFFIX[index];
        messageLength++;
    }

    bytesToWrite = messageLength;
    writeOk = IfxAsclin_Asc_write(&g_uartAsc,
                                  message,
                                  &bytesToWrite,
                                  (Ifx_TickTime)IfxStm_getTicksFromMilliseconds(UART_WRITE_TIMEOUT_MS));

    if ((writeOk != TRUE) || (bytesToWrite != 0u))
    {
        return FALSE;
    }

    return TRUE;
}

boolean sendGpioLoopbackStatus(boolean commandedOutputHigh,
                               boolean outputPinHigh,
                               boolean inputPinHigh)
{
    uint8 message[UART_GPIO_MESSAGE_SIZE];
    const char *suffix;
    boolean loopbackMatch;
    Ifx_SizeT messageLength = 0u;
    Ifx_SizeT index;
    Ifx_SizeT bytesToWrite;
    boolean writeOk;

    if (g_uartInitialized != TRUE)
    {
        return FALSE;
    }

    for (index = 0u; index < (sizeof(UART_GPIO_PREFIX) - 1u); index++)
    {
        message[messageLength] = (uint8)UART_GPIO_PREFIX[index];
        messageLength++;
    }
    message[messageLength] = (commandedOutputHigh == TRUE) ? (uint8)'1' : (uint8)'0';
    messageLength++;

    for (index = 0u; index < (sizeof(UART_GPIO_OUTPUT_PREFIX) - 1u); index++)
    {
        message[messageLength] = (uint8)UART_GPIO_OUTPUT_PREFIX[index];
        messageLength++;
    }
    message[messageLength] = (outputPinHigh == TRUE) ? (uint8)'1' : (uint8)'0';
    messageLength++;

    for (index = 0u; index < (sizeof(UART_GPIO_INPUT_PREFIX) - 1u); index++)
    {
        message[messageLength] = (uint8)UART_GPIO_INPUT_PREFIX[index];
        messageLength++;
    }
    message[messageLength] = (inputPinHigh == TRUE) ? (uint8)'1' : (uint8)'0';
    messageLength++;

    loopbackMatch = ((commandedOutputHigh == outputPinHigh) &&
                     (outputPinHigh == inputPinHigh)) ? TRUE : FALSE;
    suffix = (loopbackMatch == TRUE) ? UART_GPIO_MATCH_SUFFIX : UART_GPIO_MISMATCH_SUFFIX;
    for (index = 0u; index < ((loopbackMatch == TRUE) ?
                              (sizeof(UART_GPIO_MATCH_SUFFIX) - 1u) :
                              (sizeof(UART_GPIO_MISMATCH_SUFFIX) - 1u)); index++)
    {
        message[messageLength] = (uint8)suffix[index];
        messageLength++;
    }

    bytesToWrite = messageLength;
    writeOk = IfxAsclin_Asc_write(&g_uartAsc,
                                  message,
                                  &bytesToWrite,
                                  (Ifx_TickTime)IfxStm_getTicksFromMilliseconds(UART_WRITE_TIMEOUT_MS));

    if ((writeOk != TRUE) || (bytesToWrite != 0u))
    {
        return FALSE;
    }

    return TRUE;
}
