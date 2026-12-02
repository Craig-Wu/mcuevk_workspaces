#ifndef __SCACHE_H
#define __SCACHE_H

#if _RA_CORE == CPU1

#include <stdbool.h>
#include "bsp_api.h"

#ifdef __cplusplus
extern "C" {
#endif

__STATIC_FORCEINLINE void SCACHE_Clean(void)
{
	if (R_CACHE->SCACTL_b.ENS) {
		__DSB();
		R_CACHE->SCAFCT_b.WB = 1;
		__DSB();
		while (R_CACHE->SCAFCT_b.WB) {
			__NOP();
		}
	}
}

__STATIC_FORCEINLINE void SCACHE_CleanInvalidate(void)
{
	if (R_CACHE->SCACTL_b.ENS) {
		__DSB();
		if (R_CACHE->SCAWTA_b.WT == 0) {
			R_CACHE->SCAFCT_b.FS = 1;
		}
		else {
			R_CACHE->SCAFCT_b.WB = 1;
			__DSB();
			while (R_CACHE->SCAFCT_b.WB) {
				__NOP();
			}
			R_CACHE->SCAFCT_b.FS = 1;
		}
		while (R_CACHE->SCAFCT_b.FS) {
			__NOP();
		}
	}
}

__STATIC_FORCEINLINE void SCACHE_Disable(void)
{
	if (R_CACHE->SCACTL_b.ENS) {
		__DSB();
		R_CACHE->SCAFCT_b.FS = 1;
		__DSB();
		while (R_CACHE->SCAFCT_b.FS) {
			__NOP();
		}
		R_CACHE->SCACTL_b.ENS = 0;
	}
}

/**
 * @brief	Turn on SCache
 * @param	always_write_through     Bool value, if using default MPU config:
 * 										- false: write-back mode
 * 										- true: write-through mode
 * @param	disable_write_allocation Bool value, if using default MPU config:
 * 										- false: write-allocation
 * 										- true: disable write-allocation
 * @note	Default reg value after reset: WT = 1, WA = 0
 * 			It means call SCACHE_Enable(true, true);
 */
__STATIC_FORCEINLINE void SCACHE_Enable(bool always_write_through, bool disable_write_allocation)
{
	if (R_CACHE->SCACTL_b.ENS == 0) {
		__DSB();
		if (always_write_through) {
			R_CACHE->SCAWTA_b.WT = 1;
		}
		else {
			R_CACHE->SCAWTA_b.WT = 0;
		}
		if (disable_write_allocation) {
			R_CACHE->SCAWTA_b.WA = 0;
		}
		else {
			R_CACHE->SCAWTA_b.WA = 1;
		}
		__DSB();
		R_CACHE->SCACTL_b.ENS = 1;
		__DSB();
		__ISB();
	}
}

#ifdef __cplusplus
}
#endif

#endif /* #if _RA_CORE == CPU1 */

#endif /* #ifndef __SCACHE_H */
