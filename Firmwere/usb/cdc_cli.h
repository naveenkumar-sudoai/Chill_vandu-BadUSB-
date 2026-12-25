#ifndef CHILL_VANDU_CDC_CLI_H
#define CHILL_VANDU_CDC_CLI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void cdc_cli_init(void);
void cdc_cli_task(uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif
