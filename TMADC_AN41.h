/**********************************************************************************************************************
 * TMADC single-channel example for board input AN41.
 *********************************************************************************************************************/
#ifndef TMADC_AN41_H_
#define TMADC_AN41_H_

#include "Ifx_Types.h"

#define TMADC_AN41_STATUS_NOT_READY  (0u)
#define TMADC_AN41_STATUS_RESULT_OK  (1u)
#define TMADC_AN41_STATUS_TIMEOUT    (2u)
#define TMADC_AN41_STATUS_PAUSED     (3u)

extern volatile uint16 g_tmadcAn41RawResult;
extern volatile uint8  g_tmadcAn41Status;
extern volatile boolean g_tmadcAn41SamplingEnabled;

void initTMADC_AN41(void);
void setTMADC_AN41Sampling(boolean samplingEnabled);
void toggleTMADC_AN41Sampling(void);
void sampleTMADC_AN41(void);
boolean sampleTMADC_AN41Once(void);

#endif /* TMADC_AN41_H_ */
