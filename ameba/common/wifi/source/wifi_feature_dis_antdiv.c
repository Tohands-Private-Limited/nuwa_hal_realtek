/*
 * Copyright (c) 2024 Realtek Semiconductor Corp.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#define __WIFI_FEATURE_DIS_ANTDIV_C__
#include <stdbool.h>
#include <stdint.h>

#define UNUSED(a)		(void)a

void rtw_wnm_dbg_cmd(uint8_t *buf, int32_t buf_len, int32_t flags, void *userdata)
{
	UNUSED(buf);
	UNUSED(buf_len);
	UNUSED(flags);
	UNUSED(userdata);
}

void eap_disconnected_hdl(void)
{
}

int get_eap_phase(void)
{
	return 0;
}

void eap_eapol_start_hdl(uint8_t *evt_info)
{
	UNUSED(evt_info);
}

void eap_eapol_recvd_hdl(uint8_t *buf, int32_t buf_len)
{
	UNUSED(buf);
	UNUSED(buf_len);
}

int rtk_diag_event_add(uint8_t evt_level, uint16_t evt_type, const uint8_t *evt_info, uint16_t evt_len)
{
	UNUSED(evt_level);
	UNUSED(evt_type);
	UNUSED(evt_info);
	UNUSED(evt_len);
	return 0;
}

void eap_autoreconnect_hdl(uint8_t method_id)
{
	UNUSED(method_id);
}
