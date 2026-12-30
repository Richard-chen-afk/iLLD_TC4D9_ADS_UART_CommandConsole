/**********************************************************************************************************************
 * Line-based UART command console for LED and AN41 ADC diagnostics.
 *********************************************************************************************************************/
#include "Blinky_LED.h"
#include "Console.h"
#include "TMADC_AN41.h"
#include "UART.h"

#define CONSOLE_COMMAND_MAX_LENGTH       (63u)
#define CONSOLE_RX_BYTES_PER_POLL        (128u)
#define CONSOLE_LED_MODE_PREFIX          "led mode "

static char g_consoleCommand[CONSOLE_COMMAND_MAX_LENGTH + 1u];
static uint8 g_consoleCommandLength = 0u;
static boolean g_consoleCommandOverflow = FALSE;
static boolean g_consoleIgnoreNextLf = FALSE;

static void consoleWriteText(const char *text)
{
    if (writeUARTText(text) != TRUE)
    {
        g_uartStatus = UART_STATUS_TX_ERROR;
    }
}

static boolean consoleCommandEquals(const char *command, const char *expected)
{
    uint8 index = 0u;

    while (index <= CONSOLE_COMMAND_MAX_LENGTH)
    {
        if (command[index] != expected[index])
        {
            return FALSE;
        }

        if (command[index] == '\0')
        {
            return TRUE;
        }

        index++;
    }

    return FALSE;
}

static boolean consoleParseLedMode(const char *command, uint8 *modeIndex)
{
    uint8 index;
    char maxModeDigit;

    if (modeIndex == NULL_PTR)
    {
        return FALSE;
    }

    for (index = 0u; index < (sizeof(CONSOLE_LED_MODE_PREFIX) - 1u); index++)
    {
        if (command[index] != CONSOLE_LED_MODE_PREFIX[index])
        {
            return FALSE;
        }
    }

    maxModeDigit = (char)('0' + BLINKY_LED_MODE_COUNT - 1u);
    if ((command[index] < '0') || (command[index] > maxModeDigit) ||
        (command[index + 1u] != '\0'))
    {
        return FALSE;
    }

    *modeIndex = (uint8)(command[index] - '0');
    return TRUE;
}

static void consoleSendADCResult(void)
{
    if (g_tmadcAn41Status == TMADC_AN41_STATUS_RESULT_OK)
    {
        if (sendADCValue(g_tmadcAn41RawResult) != TRUE)
        {
            g_uartStatus = UART_STATUS_TX_ERROR;
        }
    }
    else if (g_tmadcAn41Status == TMADC_AN41_STATUS_TIMEOUT)
    {
        consoleWriteText("ERR AN41 conversion timeout\r\n");
    }
    else if (g_tmadcAn41Status == TMADC_AN41_STATUS_PAUSED)
    {
        consoleWriteText("AN41 stream paused; one-shot read is available\r\n");
    }
    else
    {
        consoleWriteText("AN41 result not ready\r\n");
    }
}

static void consoleSendStatus(void)
{
    if (sendLedModeStatus(getBlinkyLedModeName()) != TRUE)
    {
        g_uartStatus = UART_STATUS_TX_ERROR;
    }

    consoleWriteText("ADC stream=");
    consoleWriteText((g_tmadcAn41SamplingEnabled == TRUE) ? "ON\r\n" : "OFF\r\n");
    consoleWriteText("ADC status=");

    switch (g_tmadcAn41Status)
    {
    case TMADC_AN41_STATUS_NOT_READY:
        consoleWriteText("NOT_READY\r\n");
        break;

    case TMADC_AN41_STATUS_RESULT_OK:
        consoleWriteText("RESULT_OK\r\n");
        consoleSendADCResult();
        break;

    case TMADC_AN41_STATUS_TIMEOUT:
        consoleWriteText("TIMEOUT\r\n");
        break;

    case TMADC_AN41_STATUS_PAUSED:
        consoleWriteText("PAUSED\r\n");
        break;

    default:
        consoleWriteText("UNKNOWN\r\n");
        break;
    }
}

static void consoleSendGpioRead(void)
{
    sampleGpioLoopbackPins();

    if (sendGpioLoopbackStatus(g_p006OutputLevel,
                               g_p006PinLevel,
                               g_p007InputLevel) != TRUE)
    {
        g_uartStatus = UART_STATUS_TX_ERROR;
    }
}

static void consoleRunGpioLoopbackTest(void)
{
    boolean originalOutputLevel = g_p006OutputLevel;
    boolean lowOutputPinLevel;
    boolean lowInputPinLevel;
    boolean highOutputPinLevel;
    boolean highInputPinLevel;

    setGpioLoopbackOutput(FALSE);
    sampleGpioLoopbackPins();
    lowOutputPinLevel = g_p006PinLevel;
    lowInputPinLevel = g_p007InputLevel;

    setGpioLoopbackOutput(TRUE);
    sampleGpioLoopbackPins();
    highOutputPinLevel = g_p006PinLevel;
    highInputPinLevel = g_p007InputLevel;

    /* Restore the output before doing potentially blocking UART writes. */
    setGpioLoopbackOutput(originalOutputLevel);
    sampleGpioLoopbackPins();

    if (sendGpioLoopbackStatus(FALSE, lowOutputPinLevel, lowInputPinLevel) != TRUE)
    {
        g_uartStatus = UART_STATUS_TX_ERROR;
    }

    if (sendGpioLoopbackStatus(TRUE, highOutputPinLevel, highInputPinLevel) != TRUE)
    {
        g_uartStatus = UART_STATUS_TX_ERROR;
    }
}

static void consoleExecuteCommand(void)
{
    uint8 modeIndex;

    g_consoleCommand[g_consoleCommandLength] = '\0';

    if (g_consoleCommandLength == 0u)
    {
        return;
    }

    if (consoleCommandEquals(g_consoleCommand, "help") == TRUE)
    {
        consoleWriteText("Commands:\r\n");
        consoleWriteText("  help\r\n  status\r\n  led next\r\n");
        consoleWriteText("  led mode 0..3 (chase, bounce, blink, binary)\r\n");
        consoleWriteText("  adc read\r\n  adc stream on|off\r\n");
        consoleWriteText("  gpio read\r\n  gpio loopback\r\n");
    }
    else if (consoleCommandEquals(g_consoleCommand, "status") == TRUE)
    {
        consoleSendStatus();
    }
    else if (consoleCommandEquals(g_consoleCommand, "gpio read") == TRUE)
    {
        consoleSendGpioRead();
    }
    else if (consoleCommandEquals(g_consoleCommand, "gpio loopback") == TRUE)
    {
        consoleRunGpioLoopbackTest();
    }
    else if (consoleCommandEquals(g_consoleCommand, "led next") == TRUE)
    {
        cycleBlinkyLedMode();
        if (sendLedModeStatus(getBlinkyLedModeName()) != TRUE)
        {
            g_uartStatus = UART_STATUS_TX_ERROR;
        }
    }
    else if (consoleCommandEquals(g_consoleCommand, "led mode") == TRUE)
    {
        if (sendLedModeStatus(getBlinkyLedModeName()) != TRUE)
        {
            g_uartStatus = UART_STATUS_TX_ERROR;
        }
    }
    else if (consoleParseLedMode(g_consoleCommand, &modeIndex) == TRUE)
    {
        if (setBlinkyLedMode(modeIndex) == TRUE)
        {
            if (sendLedModeStatus(getBlinkyLedModeName()) != TRUE)
            {
                g_uartStatus = UART_STATUS_TX_ERROR;
            }
        }
        else
        {
            consoleWriteText("ERR invalid LED mode\r\n");
        }
    }
    else if (consoleCommandEquals(g_consoleCommand, "adc read") == TRUE)
    {
        if (sampleTMADC_AN41Once() == TRUE)
        {
            consoleSendADCResult();
        }
        else
        {
            consoleWriteText("ERR AN41 conversion timeout\r\n");
        }
    }
    else if (consoleCommandEquals(g_consoleCommand, "adc stream on") == TRUE)
    {
        setTMADC_AN41Sampling(TRUE);
        if (sendSamplingStatus(TRUE) != TRUE)
        {
            g_uartStatus = UART_STATUS_TX_ERROR;
        }
    }
    else if (consoleCommandEquals(g_consoleCommand, "adc stream off") == TRUE)
    {
        setTMADC_AN41Sampling(FALSE);
        if (sendSamplingStatus(FALSE) != TRUE)
        {
            g_uartStatus = UART_STATUS_TX_ERROR;
        }
    }
    else
    {
        consoleWriteText("ERR unknown command; type help\r\n");
    }
}

static void consoleProcessLineEnd(void)
{
    consoleWriteText("\r\n");
    if (g_consoleCommandOverflow == TRUE)
    {
        consoleWriteText("ERR command line too long\r\n");
    }
    else
    {
        consoleExecuteCommand();
    }

    g_consoleCommandLength = 0u;
    g_consoleCommandOverflow = FALSE;
    consoleWriteText("> ");
}

static void consoleProcessByte(uint8 data)
{
    if (g_consoleIgnoreNextLf == TRUE)
    {
        g_consoleIgnoreNextLf = FALSE;
        if (data == (uint8)'\n')
        {
            return;
        }
    }

    if (data == (uint8)'\r')
    {
        consoleProcessLineEnd();
        g_consoleIgnoreNextLf = TRUE;
        return;
    }

    if (data == (uint8)'\n')
    {
        consoleProcessLineEnd();
        return;
    }

    if ((data == 0x08u) || (data == 0x7Fu))
    {
        if ((g_consoleCommandOverflow == FALSE) && (g_consoleCommandLength > 0u))
        {
            g_consoleCommandLength--;
            consoleWriteText("\b \b");
        }

        return;
    }

    if ((data >= 0x20u) && (data <= 0x7Eu))
    {
        if ((g_consoleCommandOverflow == FALSE) &&
            (g_consoleCommandLength < CONSOLE_COMMAND_MAX_LENGTH))
        {
            g_consoleCommand[g_consoleCommandLength] = (char)data;
            g_consoleCommandLength++;
            {
                char echoText[2];
                echoText[0] = (char)data;
                echoText[1] = '\0';
                consoleWriteText(echoText);
            }
        }
        else
        {
            g_consoleCommandOverflow = TRUE;
        }
    }
}

void consoleInit(void)
{
    g_consoleCommandLength = 0u;
    g_consoleCommandOverflow = FALSE;
    g_consoleIgnoreNextLf = FALSE;
    consoleWriteText("TC4D9 UART command console\r\nType help for commands.\r\n> ");
}

void consolePoll(void)
{
    uint8 byteCount;
    uint8 data;

    for (byteCount = 0u; byteCount < CONSOLE_RX_BYTES_PER_POLL; byteCount++)
    {
        if (readUARTByte(&data) != TRUE)
        {
            break;
        }

        consoleProcessByte(data);
    }
}

/* Keep periodic ADC output from interrupting a command being entered. */
boolean consoleCommandInProgress(void)
{
    return ((g_consoleCommandLength > 0u) || (g_consoleCommandOverflow == TRUE)) ? TRUE : FALSE;
}
