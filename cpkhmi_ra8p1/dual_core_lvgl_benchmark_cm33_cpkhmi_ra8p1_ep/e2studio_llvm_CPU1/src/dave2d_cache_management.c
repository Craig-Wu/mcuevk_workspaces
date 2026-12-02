#include "hal_data.h"
#include "r_drw_base.h"
#include "r_drw_cfg.h"
#include "scache.h"

#if (BSP_CFG_RTOS == 2)
 #include "FreeRTOS.h"
#endif

//Override the default weak functions in ra/fsp/src/r_drw/r_drw_memory.c

d1_int_t d1_cacheflush(d1_device * handle, d1_int_t memtype)
{

    FSP_PARAMETER_NOT_USED(handle);
    FSP_PARAMETER_NOT_USED(memtype);

    SCACHE_CleanInvalidate();

    return 1;
}

d1_int_t d1_cacheblockflush(d1_device * handle, d1_int_t memtype, const void * ptr, d1_uint_t size)
{
    FSP_PARAMETER_NOT_USED(handle);
    FSP_PARAMETER_NOT_USED(memtype);
    FSP_PARAMETER_NOT_USED(ptr);
    FSP_PARAMETER_NOT_USED(size);

    SCACHE_CleanInvalidate();

    return 1;
}
