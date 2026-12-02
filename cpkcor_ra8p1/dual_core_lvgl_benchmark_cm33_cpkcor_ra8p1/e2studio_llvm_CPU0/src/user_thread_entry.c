#include "user_thread.h"

void user_thread_entry(void *pvParameters)
{
	FSP_PARAMETER_NOT_USED(pvParameters);

	R_BSP_SecondaryCoreStart();

	while (1) {
		vTaskDelay(1);
	}
}
