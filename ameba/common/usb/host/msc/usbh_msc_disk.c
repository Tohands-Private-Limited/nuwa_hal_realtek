/*
 * Copyright (c) 2026 Realtek Semiconductor Corp.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * PLATFORM FILE: the Zephyr implementation of nuwa, not synced from the Ameba SDK: the SDK has
 * its own file of this name. See PLATFORM_FILES.rst.
 *
 * Zephyr disk_access glue of the USB host MSC class, where the SDK has the FatFs diskio of its
 * VFS. LUN 0 of the attached U-disk is the disk CONFIG_USBH_MSC_DISK_NAME, registered once at
 * boot: it reports no media until the class has set the unit up, so a file system is mounted on
 * it with fs_mount() once the setup callback came, e.g. at "/USB:".
 */

#include <zephyr/drivers/disk.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "usbh_msc.h"
#include "usbh_msc_disk.h"
#include "usbh_msc_scsi.h"

LOG_MODULE_REGISTER(usbh_msc_disk, CONFIG_LOG_DEFAULT_LEVEL);

#define USBH_MSC_DISK_LUN 0U

/* usbh_msc_read/usbh_msc_write refuse a second command with -RTK_ERR_BUSY, so
 * the callers of every thread are serialized here
 */
static K_MUTEX_DEFINE(usbh_msc_disk_lock);

static int usbh_msc_disk_get_info(usbh_msc_lun_t *info)
{
	if (usbh_msc_get_lun_info(USBH_MSC_DISK_LUN, info) != RTK_SUCCESS) {
		return -ENODEV;
	}
	/* Up once the LUN reported a usable geometry and was not retired */
	if ((info->retired != 0U) || (info->capacity.block_size == 0U)) {
		return -ENODEV;
	}

	return 0;
}

/* Map a failed READ/WRITE to an errno: the sense data belongs to the command
 * that just failed */
static int usbh_msc_disk_error(int status, bool is_write)
{
	usbh_msc_lun_t info = {0};

	if (usbh_msc_get_lun_info(USBH_MSC_DISK_LUN, &info) != RTK_SUCCESS) {
		/* Device gone or not set up any more */
		return -ENODEV;
	}

	switch (info.sense.asc) {
	case SCSI_ASC_WRITE_PROTECTED:
		return is_write ? -EROFS : -EIO;
	case SCSI_ASC_LOGICAL_UNIT_NOT_READY:
	case SCSI_ASC_MEDIUM_NOT_PRESENT:
	case SCSI_ASC_NOT_READY_TO_READY_CHANGE:
		return -ENODEV;
	default:
		return (status == -RTK_ERR_TIMEOUT) ? -ETIMEDOUT : -EIO;
	}
}

static int usbh_msc_disk_init(struct disk_info *disk)
{
	usbh_msc_lun_t info = {0};

	ARG_UNUSED(disk);

	return usbh_msc_disk_get_info(&info);
}

static int usbh_msc_disk_status(struct disk_info *disk)
{
	usbh_msc_lun_t info = {0};

	ARG_UNUSED(disk);

	/* As init: a retired LUN or one without a geometry has no media either */
	if (!usbh_msc_is_unit_ready(USBH_MSC_DISK_LUN) || (usbh_msc_disk_get_info(&info) != 0)) {
		return DISK_STATUS_NOMEDIA;
	}

	return DISK_STATUS_OK;
}

static int usbh_msc_disk_read(struct disk_info *disk, uint8_t *buf, uint32_t sector, uint32_t count)
{
	int status;

	ARG_UNUSED(disk);

	k_mutex_lock(&usbh_msc_disk_lock, K_FOREVER);
	status = usbh_msc_read(USBH_MSC_DISK_LUN, sector, buf, count);
	if (status != RTK_SUCCESS) {
		/* Under the lock: the next command of another thread would replace the sense data */
		int err = usbh_msc_disk_error(status, false);

		k_mutex_unlock(&usbh_msc_disk_lock);
		LOG_ERR("Read %u+%u fail %d (%d)", sector, count, status, err);
		return err;
	}
	k_mutex_unlock(&usbh_msc_disk_lock);

	return 0;
}

static int usbh_msc_disk_write(struct disk_info *disk, const uint8_t *buf, uint32_t sector,
							   uint32_t count)
{
	int status;

	ARG_UNUSED(disk);

	k_mutex_lock(&usbh_msc_disk_lock, K_FOREVER);
	status = usbh_msc_write(USBH_MSC_DISK_LUN, sector, buf, count);
	if (status != RTK_SUCCESS) {
		/* Under the lock: the next command of another thread would replace the sense data */
		int err = usbh_msc_disk_error(status, true);

		k_mutex_unlock(&usbh_msc_disk_lock);
		LOG_ERR("Write %u+%u fail %d (%d)", sector, count, status, err);
		return err;
	}
	k_mutex_unlock(&usbh_msc_disk_lock);

	return 0;
}

static int usbh_msc_disk_ioctl(struct disk_info *disk, uint8_t cmd, void *buf)
{
	usbh_msc_lun_t info = {0};

	ARG_UNUSED(disk);

	switch (cmd) {
	case DISK_IOCTL_CTRL_SYNC:
		/* Every write completes before usbh_msc_write() returns */
		return 0;
	case DISK_IOCTL_CTRL_INIT:
		return usbh_msc_disk_init(disk);
	case DISK_IOCTL_CTRL_DEINIT:
		/* The device goes away with the detach, nothing to power off */
		return 0;
	case DISK_IOCTL_GET_SECTOR_COUNT:
		if (usbh_msc_disk_get_info(&info) != 0) {
			return -ENODEV;
		}
		*(uint32_t *)buf = info.capacity.block_nbr;
		return 0;
	case DISK_IOCTL_GET_SECTOR_SIZE:
		if (usbh_msc_disk_get_info(&info) != 0) {
			return -ENODEV;
		}
		*(uint32_t *)buf = info.capacity.block_size;
		return 0;
	case DISK_IOCTL_GET_ERASE_BLOCK_SZ:
		*(uint32_t *)buf = 1U;
		return 0;
	default:
		return -EINVAL;
	}
}

static const struct disk_operations usbh_msc_disk_ops = {
	.init = usbh_msc_disk_init,
	.status = usbh_msc_disk_status,
	.read = usbh_msc_disk_read,
	.write = usbh_msc_disk_write,
	.ioctl = usbh_msc_disk_ioctl,
};

static struct disk_info usbh_msc_disk = {
	.name = CONFIG_USBH_MSC_DISK_NAME,
	.ops = &usbh_msc_disk_ops,
};

static int usbh_msc_disk_register(void)
{
	return disk_access_register(&usbh_msc_disk);
}

SYS_INIT(usbh_msc_disk_register, APPLICATION, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT);
