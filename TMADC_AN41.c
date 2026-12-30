/**********************************************************************************************************************
 * TMADC single-channel example for board input AN41.
 *********************************************************************************************************************/
#include "IfxAdc_Tmadc.h"
#include "IfxAdc_PinMap.h"
#include "TMADC_AN41.h"

/* AN41 maps to TMADC3 channel 13 in the TC4DA BGA436_COM iLLD pin map. */
#define TMADC_AN41_MODULE_ID             IfxAdc_TmadcModule_3
#define TMADC_AN41_CHANNEL_ID            IfxAdc_TmadcChannel_13
#define TMADC_AN41_RESULT_REG             IfxAdc_TmadcResultReg_0

/* Finite polling budget; this is an iteration limit, not a calibrated time value. */
#define TMADC_AN41_RESULT_WAIT_MAX_POLLS  (1000000u)

static IfxAdc_Tmadc    g_tmadcAn41Module;
static IfxAdc_Tmadc_Ch g_tmadcAn41Channel;

volatile uint16 g_tmadcAn41RawResult = 0u;
volatile uint8  g_tmadcAn41Status = TMADC_AN41_STATUS_NOT_READY;
volatile boolean g_tmadcAn41SamplingEnabled = TRUE;

void initTMADC_AN41(void)
{
    IfxAdc_Tmadc_Config moduleConfig;
    IfxAdc_Tmadc_ChConfig channelConfig;
    IfxAdc_Tmadc_ChannelPinConfig channelPinConfig;

    /* Enable ADC module and configure TMADC module 3. */
    IfxAdc_enableModule(&MODULE_ADC);
    IfxAdc_Tmadc_initModuleConfig(&moduleConfig, &MODULE_ADC);
    moduleConfig.id = TMADC_AN41_MODULE_ID;
    moduleConfig.calEnable = TRUE;
    IfxAdc_Tmadc_initModule(&g_tmadcAn41Module, &moduleConfig);

    /* The named pin-map entry documents AN41; routing is set by module/channel below.
     * AN41 is dedicated analog input, so its pin-map port pointer is NULL. */
    channelPinConfig.tmadcInPin = &IfxAdc_Tmadc_TMADC3CH13_AN41_IN;
    channelPinConfig.tmadcPinMode = IfxPort_InputMode_noPullDevice;
    channelPinConfig.pinDriver = IfxPort_PadDriver_cmosAutomotiveSpeed1;

    IfxAdc_Tmadc_initChannelConfig(&channelConfig, &MODULE_ADC);
    channelConfig.moduleId = TMADC_AN41_MODULE_ID;
    channelConfig.id = TMADC_AN41_CHANNEL_ID;
    channelConfig.mode = IfxAdc_TmadcOpMode_oneShot;
    channelConfig.core = IfxAdc_TmadcSarCore_0;
    /* Retain the iLLD default sample time; validate source impedance before accuracy claims. */
    channelConfig.resultCfg.resultReg = TMADC_AN41_RESULT_REG;
    channelConfig.resultCfg.waitForRead = FALSE;
    channelConfig.channelPin = &channelPinConfig;
    channelConfig.channelSrvReq = NULL_PTR;

    IfxAdc_Tmadc_initChannel(&g_tmadcAn41Channel, &channelConfig);
    IfxAdc_Tmadc_runModule(&g_tmadcAn41Module);

    g_tmadcAn41Status = TMADC_AN41_STATUS_NOT_READY;
    g_tmadcAn41SamplingEnabled = TRUE;
}

void setTMADC_AN41Sampling(boolean samplingEnabled)
{
    g_tmadcAn41SamplingEnabled = (samplingEnabled == TRUE) ? TRUE : FALSE;

    if (g_tmadcAn41SamplingEnabled == FALSE)
    {
        g_tmadcAn41Status = TMADC_AN41_STATUS_PAUSED;
    }
    else if (g_tmadcAn41Status == TMADC_AN41_STATUS_PAUSED)
    {
        g_tmadcAn41Status = TMADC_AN41_STATUS_NOT_READY;
    }
}

void toggleTMADC_AN41Sampling(void)
{
    setTMADC_AN41Sampling((g_tmadcAn41SamplingEnabled == TRUE) ? FALSE : TRUE);
}

boolean sampleTMADC_AN41Once(void)
{
    uint32 pollCount;

    /* Clear any previous result event before requesting the next conversion. */
    IfxAdc_Tmadc_clearResultFlag(&g_tmadcAn41Channel);
    IfxAdc_Tmadc_triggerChannel(&g_tmadcAn41Channel);

    for (pollCount = 0u; pollCount < TMADC_AN41_RESULT_WAIT_MAX_POLLS; pollCount++)
    {
        if (IfxAdc_Tmadc_isResultAvailable(&g_tmadcAn41Channel) == TRUE)
        {
            g_tmadcAn41RawResult = IfxAdc_Tmadc_readChannelResult(&g_tmadcAn41Channel);
            IfxAdc_Tmadc_clearResultFlag(&g_tmadcAn41Channel);
            g_tmadcAn41Status = TMADC_AN41_STATUS_RESULT_OK;
            return TRUE;
        }
    }

    /* Keep the last raw result and expose timeout status to the Watch Window. */
    g_tmadcAn41Status = TMADC_AN41_STATUS_TIMEOUT;
    return FALSE;
}

/* Call by CPU0 while streaming is enabled. */
void sampleTMADC_AN41(void)
{
    if (g_tmadcAn41SamplingEnabled == FALSE)
    {
        g_tmadcAn41Status = TMADC_AN41_STATUS_PAUSED;
        return;
    }

    /* The Watch Window status records success or timeout for this conversion. */
    (void)sampleTMADC_AN41Once();
}
