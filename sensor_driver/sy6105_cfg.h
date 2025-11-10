#ifndef _SY6105_CFG_H
#define _SY6105_CFG_H

#include "sy6105_bsp.h"

#define IPRE_CFG        30    //预充电流（0.2C）
#define IPRE_QUAD       false
#define ICC             296   //恒流充电:296mA(1C)
#define ICC_OFFSET      true
#define ITERM           15     //终止电流：15mA
#define ITERM_DOUBLE    false
#define TERM_EN         true    //启用充电终止
#define VBAT_TARGET     4450    //目标电压：4.45v
#define VBAT_LOW        BAT_LOW_3V3   //低电压阀值：3.3v
#define VBAT_PRE        VBAT_RRE_3V0  //预充电压：3.0v
#define VBAR_RECHG      VRE_CHG_100mV

#define VBAT_UVLO       VBAT_UVLO_2V82
#define BFET_OCP        IBATFET_OCP_2000mA
#define VSYS_VOL        VSYS_REG_SET_4V55

#define VBUS_OVP        VBUS_OVP_SEL_6V0
#define VINDPM          VINDPM_SET_4V6
#define IINDPM          IINDPM_SET_500MA
#define VBUS_RST        false

#define INT_EN          (CHG_DONE_INT_EN | PG_INT_CONTROL | BAT_LOW_INT_EN)

#endif
