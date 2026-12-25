/*
 * ecat_open.c
 *
 *  Created on: Sep 17, 2025
 *      Author: a5142586
 */
#include "hal_data.h"
#include "ecat_def.h"
#include "ecatappl.h"
#include "ecatslv.h"
#include "applInterface.h"
#if (CiA402_SAMPLE_APPLICATION == 1)
#include "cia402appl.h"
#else
#include "sampleappl.h"
#endif
#include "renesashw.h"
#include "ecat_open.h"

void ecat_open(void )
{
    __disable_irq();
    fsp_err_t err;
//    bsp_test_peripheral_clock_set(&R_SYSTEM->ESCCKCR, &R_SYSTEM->ESCCKDIVCR, 7, BSP_CLOCKS_SOURCE_CLOCK_PLL1P);   //ESCCKDIVCR 0x0111   1/10   1000/10 = 100M
//    bsp_test_peripheral_clock_set(&R_SYSTEM->ETHPCKCR, &R_SYSTEM->ETHPCKDIVCR, 8, BSP_CLOCKS_SOURCE_CLOCK_PLL1Q); //ETHPCKDIVCR 0x1000  1/16   400/16 = 25M

//    __disable_irq();

    ethercat_ssc_port_extend_cfg_t * p_ethercat_ssc_port_ext_cfg;
    ether_phy_instance_t * p_ethercat_phy0;
    ether_phy_instance_t * p_ethercat_phy1;
    p_ethercat_ssc_port_ext_cfg = (ethercat_ssc_port_extend_cfg_t *)gp_ethercat_ssc_port->p_cfg->p_extend;
    p_ethercat_phy0 = (ether_phy_instance_t *)p_ethercat_ssc_port_ext_cfg->p_ether_phy_instance[0];
    p_ethercat_phy1= (ether_phy_instance_t *)p_ethercat_ssc_port_ext_cfg->p_ether_phy_instance[1];


    err = RM_ETHERCAT_SSC_PORT_Open(gp_ethercat_ssc_port->p_ctrl, gp_ethercat_ssc_port->p_cfg);
    if(FSP_SUCCESS != err)
    {
        __BKPT(0);
    }

    R_ETHERCAT_PHY_StartAutoNegotiate(p_ethercat_phy0->p_ctrl);
    R_ETHERCAT_PHY_StartAutoNegotiate(p_ethercat_phy1->p_ctrl);

    MainInit();

#if (CiA402_SAMPLE_APPLICATION == 1)
    /* Initialize axis structures */
    CiA402_Init();
#endif

    __enable_irq();
    /* Create basic mapping */
    APPL_GenerateMapping(&nPdInputSize,&nPdOutputSize);
    /* Set stack run flag */
    bRunApplication = TRUE;
}
