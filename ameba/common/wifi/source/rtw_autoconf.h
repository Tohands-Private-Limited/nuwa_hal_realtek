/*
 * Copyright (c) 2024 Realtek Semiconductor Corp.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef WLANCONFIG_H
#define WLANCONFIG_H

/*
 * Include user defined options first. Anything not defined in these files
 * will be set to standard values. Override anything you dont like!
 */
#include "platform_autoconf.h"

#ifndef CONFIG_LITTLE_ENDIAN
#define CONFIG_LITTLE_ENDIAN
#endif

#define WIFI_LOGO_CERTIFICATION 0

#define MACID_HW_MAX_NUM 16

#define ETH_ALEN	6		/* Octets in one ethernet addr	 */
#define RSNXE_MAX_LEN (18)/*Draft P802.11REVmd_D5.0 p1464*/

#define SUPPORT_5G_CHANNEL

#endif //WLANCONFIG_H
