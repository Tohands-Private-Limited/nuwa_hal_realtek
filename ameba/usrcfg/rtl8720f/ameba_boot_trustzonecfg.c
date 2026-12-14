/*
 * Copyright (c) 2026 Realtek Semiconductor Corp.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ameba_soc.h"

#ifdef CONFIG_TRUSTZONE
/*
 * MPC configuration for TF-M BL2, overriding the _WEAK stubs in lib_bootloader.a.
 * The SAU is programmed by TF-M (target_cfg.c). SRAM not listed stays secure.
 */
#include "region_defs.h"   /* NS_RAM_ALIAS_BASE */

const TZ_CFG_TypeDef mpc1_config[MPC_ENTRY_NUM] = {    /* Flash */
	{0x02000000,        0xFFFFFFFF,         MPC_RO | MPC_NS},   /* entry0: Flash NS read-only */
	{0xFFFFFFFF,        0xFFFFFFFF,         MPC_RW | MPC_NS},   /* End */
	{0xFFFFFFFF,        0xFFFFFFFF,         MPC_RW | MPC_NS},
	{0xFFFFFFFF,        0xFFFFFFFF,         MPC_RW | MPC_NS},
};

const TZ_CFG_TypeDef mpc2_config[MPC_ENTRY_NUM] = {    /* SRAM */
	{0x20001000,        0x20002000 - 1,     MPC_RW | MPC_NS},   /* entry0: ROM BSS NS, MSP_NS, NP MSP */
	{NS_RAM_ALIAS_BASE, 0x20080000 - 1,     MPC_RW | MPC_NS},   /* entry1: TF-M NS SRAM + KM55NS */
	{0xFFFFFFFF,        0xFFFFFFFF,         MPC_RW | MPC_NS},   /* End */
	{0xFFFFFFFF,        0xFFFFFFFF,         MPC_RW | MPC_NS},
};

const TZ_CFG_TypeDef mpc3_config[MPC_ENTRY_NUM] = {    /* PSRAM */
	{(u32)__non_secure_psram_start__, (u32)__non_secure_psram_end__ - 1, MPC_RW | MPC_NS},
	{0xFFFFFFFF,        0xFFFFFFFF,         MPC_RW | MPC_NS},   /* End */
	{0xFFFFFFFF,        0xFFFFFFFF,         MPC_RW | MPC_NS},
	{0xFFFFFFFF,        0xFFFFFFFF,         MPC_RW | MPC_NS},
};

#endif /* CONFIG_TRUSTZONE */
