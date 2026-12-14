/*
 * Copyright (c) 2026 Realtek Semiconductor Corp.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * PLATFORM FILE: the Zephyr implementation of nuwa, not synced from the Ameba SDK: the SDK has
 * its own file of this name. See PLATFORM_FILES.rst.
 *
 * Disk glue of the USB host MSC class on Zephyr, see usbh_msc_disk.c: it registers the disk
 * itself at boot, through disk_access_register(), so it exports nothing. usbh_msc.h includes
 * this header with CONFIG_VFS_USB_HOST, as on the SDK.
 */

#ifndef USBH_MSC_DISK_H
#define USBH_MSC_DISK_H

#endif /* USBH_MSC_DISK_H */
