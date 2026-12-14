/*
 * Copyright (c) 2026 Realtek Semiconductor Corp.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * PLATFORM FILE: the Zephyr implementation of nuwa, not synced from the Ameba SDK: the SDK has
 * its own file of this name. See PLATFORM_FILES.rst.
 */

/*
 * usb_eth_itf.h on the Zephyr network stack: one Ethernet interface, its frames carried by the USB
 * class of the application through usb_eth_adapter.h. The Ethernet driver of the interface sends
 * with usb_eth_transmit() and takes the received frames as the usb_eth_netif_cb_t it registers.
 */

/* Includes ------------------------------------------------------------------*/

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/dhcpv4.h>
#if defined(CONFIG_NET_DHCPV4_SERVER)
#include <zephyr/net/dhcpv4_server.h>
#endif
#include <zephyr/net/ethernet.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/net_pkt.h>

#include "usb_os.h"
#include "usb_eth_adapter.h"
#include "usb_eth_itf.h"

LOG_MODULE_REGISTER(usb_eth_itf, CONFIG_LOG_DEFAULT_LEVEL);

/* Private defines -----------------------------------------------------------*/

/* The longest a round of usb_eth_itf_dhcpc_request() may take, the application retries after it */
#define USB_ETH_ITF_DHCPC_TIMEOUT_MS 30000

/* Private types -------------------------------------------------------------*/

struct usb_eth_itf_context {
	struct net_if *iface;
	struct net_mgmt_event_callback dhcpc_callback;
	struct k_sem dhcpc_sem;
	/* true while usb_eth_itf_dhcpc_request() waits, cleared by the bound event or usb_eth_itf_dhcpc_stop() */
	volatile bool dhcpc_waiting;
	volatile bool dhcpc_stopped;
	struct net_in_addr ip;
	bool has_ip;
	bool dhcpd_running;
	bool is_default;
	u8 mac[USB_ETH_ITF_HWADDR_LEN];
};

/* Private variables ---------------------------------------------------------*/

static struct usb_eth_itf_context usb_eth_itf = {
	.mac = {0x02, 0x11, 0x22, 0x33, 0x44, 0x56},
};

/* A host class DMAs the frame straight from this buffer and rejects one that is not cache line
 * aligned
 */
static u8 usb_eth_itf_tx_frame[NET_ETH_MAX_FRAME_SIZE] USB_DMA_ALIGNED;

/* Serializes the TX frame buffer: the net TX thread is the only sender, but the class may be
 * reached from a test path of the application too
 */
static K_MUTEX_DEFINE(usb_eth_itf_tx_lock);

/* Private functions ---------------------------------------------------------*/

static void usb_eth_itf_iface_init(struct net_if *iface)
{
	usb_eth_itf.iface = iface;
	net_if_set_link_addr(iface, usb_eth_itf.mac, USB_ETH_ITF_HWADDR_LEN, NET_LINK_ETHERNET);
	ethernet_init(iface);
	/* No USB link yet: the application turns the carrier on */
	net_if_carrier_off(iface);
}

static enum ethernet_hw_caps usb_eth_itf_get_capabilities(const struct device *dev)
{
	ARG_UNUSED(dev);

	return 0;
}

static int usb_eth_itf_send(const struct device *dev, struct net_pkt *pkt)
{
	size_t len = net_pkt_get_len(pkt);
	int ret;

	ARG_UNUSED(dev);

	if (len > sizeof(usb_eth_itf_tx_frame)) {
		return -EMSGSIZE;
	}

	k_mutex_lock(&usb_eth_itf_tx_lock, K_FOREVER);
	ret = net_pkt_read(pkt, usb_eth_itf_tx_frame, len);
	if (ret == 0) {
		/* Through the USB function registered with the adapter, -RTK_ERR_IO while none is */
		ret = usb_eth_transmit(usb_eth_itf_tx_frame, (u32)len, 1U);
		ret = (ret == RTK_SUCCESS) ? 0 : -EIO;
	}
	k_mutex_unlock(&usb_eth_itf_tx_lock);

	return ret;
}

static const struct ethernet_api usb_eth_itf_api = {
	.iface_api.init = usb_eth_itf_iface_init,
	.get_capabilities = usb_eth_itf_get_capabilities,
	.send = usb_eth_itf_send,
};

static int usb_eth_itf_device_init(const struct device *dev)
{
	ARG_UNUSED(dev);

	return 0;
}

ETH_NET_DEVICE_INIT(usb_eth_itf_device, "usb_eth", usb_eth_itf_device_init, NULL, &usb_eth_itf, NULL,
					CONFIG_ETH_INIT_PRIORITY, &usb_eth_itf_api, NET_ETH_MTU);

/* RX of the interface, registered with the adapter: the class RX callback reaches it through usb_eth_receive() */
static void usb_eth_itf_received(u8 *buf, u32 len)
{
	struct net_pkt *pkt;

	if ((usb_eth_itf.iface == NULL) || !net_if_is_up(usb_eth_itf.iface)) {
		return;
	}

	/* The class RX buffer is reused once this returns: copy the frame, keep the wait short */
	pkt = net_pkt_rx_alloc_with_buffer(usb_eth_itf.iface, len, NET_AF_UNSPEC, 0, K_MSEC(10));
	if (pkt == NULL) {
		LOG_DBG("RX drop %u", len);
		return;
	}
	if ((net_pkt_write(pkt, buf, len) < 0) || (net_recv_data(usb_eth_itf.iface, pkt) < 0)) {
		net_pkt_unref(pkt);
	}
}

static const usb_eth_netif_cb_t usb_eth_itf_netif_cb = {
	.received = usb_eth_itf_received,
};

#if defined(CONFIG_NET_DHCPV4)
static void usb_eth_itf_dhcpc_handler(struct net_mgmt_event_callback *callback, uint64_t event,
									  struct net_if *iface)
{
	ARG_UNUSED(callback);

	if ((iface != usb_eth_itf.iface) || (event != NET_EVENT_IPV4_DHCP_BOUND)) {
		return;
	}
	if (usb_eth_itf.dhcpc_waiting) {
		k_sem_give(&usb_eth_itf.dhcpc_sem);
	}
}

static void usb_eth_itf_print_addr(const char *what)
{
	char buf[NET_IPV4_ADDR_LEN];
	struct net_in_addr *addr;

	addr = net_if_ipv4_get_global_addr(usb_eth_itf.iface, NET_ADDR_PREFERRED);
	if (addr != NULL) {
		LOG_INF("%s %s", what, net_addr_ntop(NET_AF_INET, addr, buf, sizeof(buf)));
	}
}
#endif /* CONFIG_NET_DHCPV4 */

/* Exported functions --------------------------------------------------------*/

int usb_eth_itf_init(const u8 *mac)
{
	static bool callback_added;

	if (usb_eth_itf.iface == NULL) {
		LOG_ERR("No USB Ethernet interface");
		return -ENODEV;
	}
	/* The frames of the USB function reach the interface from here on, the same callbacks again are no error */
	if (usb_eth_netif_register(&usb_eth_itf_netif_cb) != RTK_SUCCESS) {
		LOG_ERR("USB eth netif register fail");
		return -EBUSY;
	}
	if (!callback_added) {
		k_sem_init(&usb_eth_itf.dhcpc_sem, 0, 1);
#if defined(CONFIG_NET_DHCPV4)
		net_mgmt_init_event_callback(&usb_eth_itf.dhcpc_callback, usb_eth_itf_dhcpc_handler,
									 NET_EVENT_IPV4_DHCP_BOUND);
		net_mgmt_add_event_callback(&usb_eth_itf.dhcpc_callback);
#endif
		callback_added = true;
	}
	if (mac != NULL) {
		memcpy(usb_eth_itf.mac, mac, USB_ETH_ITF_HWADDR_LEN);
	}
	net_if_set_link_addr(usb_eth_itf.iface, usb_eth_itf.mac, USB_ETH_ITF_HWADDR_LEN, NET_LINK_ETHERNET);
	net_if_carrier_off(usb_eth_itf.iface);
	/* Up again after a usb_eth_itf_set_down() of an earlier run */
	(void)net_if_up(usb_eth_itf.iface);

	return RTK_SUCCESS;
}

void usb_eth_itf_deinit(void)
{
	if (usb_eth_itf.iface == NULL) {
		return;
	}
	usb_eth_itf_dhcpc_stop();
	net_if_carrier_off(usb_eth_itf.iface);
}

void usb_eth_itf_set_mac(const u8 *mac)
{
	if (mac == NULL) {
		return;
	}
	memcpy(usb_eth_itf.mac, mac, USB_ETH_ITF_HWADDR_LEN);
	if (usb_eth_itf.iface != NULL) {
		net_if_set_link_addr(usb_eth_itf.iface, usb_eth_itf.mac, USB_ETH_ITF_HWADDR_LEN,
							 NET_LINK_ETHERNET);
	}
}

const u8 *usb_eth_itf_get_mac(void)
{
	return usb_eth_itf.mac;
}

void usb_eth_itf_set_link_up(void)
{
	if (usb_eth_itf.iface != NULL) {
		net_if_carrier_on(usb_eth_itf.iface);
	}
}

void usb_eth_itf_set_link_down(void)
{
	if (usb_eth_itf.iface == NULL) {
		return;
	}
	/*
	 * The DHCP client keeps running across a carrier off and restarts on the carrier on, its bound
	 * event then comes before the next usb_eth_itf_dhcpc_request() waits for it: stop it here so the
	 * next round starts it
	 */
	usb_eth_itf_dhcpc_stop();
	net_if_carrier_off(usb_eth_itf.iface);
}

void usb_eth_itf_set_up(void)
{
	if (usb_eth_itf.iface != NULL) {
		(void)net_if_up(usb_eth_itf.iface);
	}
}

void usb_eth_itf_set_down(void)
{
	if (usb_eth_itf.iface == NULL) {
		return;
	}
	usb_eth_itf_dhcpc_stop();
	if (usb_eth_itf.has_ip) {
		(void)net_if_ipv4_addr_rm(usb_eth_itf.iface, &usb_eth_itf.ip);
		usb_eth_itf.has_ip = false;
	}
	net_if_carrier_off(usb_eth_itf.iface);
	/* The stack stops RX and TX on it, usb_eth_itf_set_up() or usb_eth_itf_init() brings it back */
	(void)net_if_down(usb_eth_itf.iface);
}

void usb_eth_itf_set_default(bool is_default)
{
	usb_eth_itf.is_default = is_default;
	if (is_default && (usb_eth_itf.iface != NULL)) {
		net_if_set_default(usb_eth_itf.iface);
	}
	/* false: the other interface keeps whatever default the application set */
}

bool usb_eth_itf_is_default(void)
{
	return usb_eth_itf.is_default;
}

void usb_eth_itf_set_ip(u32 ip, u32 netmask, u32 gw)
{
	struct net_in_addr addr = {.s_addr = net_htonl(ip)};
	struct net_in_addr mask = {.s_addr = net_htonl(netmask)};
	struct net_in_addr gateway = {.s_addr = net_htonl(gw)};

	if (usb_eth_itf.iface == NULL) {
		return;
	}
	if (usb_eth_itf.has_ip) {
		(void)net_if_ipv4_addr_rm(usb_eth_itf.iface, &usb_eth_itf.ip);
	}
	if (net_if_ipv4_addr_add(usb_eth_itf.iface, &addr, NET_ADDR_MANUAL, 0) == NULL) {
		LOG_ERR("Set IP fail");
		usb_eth_itf.has_ip = false;
		return;
	}
	(void)net_if_ipv4_set_netmask_by_addr(usb_eth_itf.iface, &addr, &mask);
	net_if_ipv4_set_gw(usb_eth_itf.iface, &gateway);
	usb_eth_itf.ip = addr;
	usb_eth_itf.has_ip = true;
}

u32 usb_eth_itf_get_ip(void)
{
	struct net_in_addr *addr;

	if (usb_eth_itf.iface == NULL) {
		return 0U;
	}
	addr = net_if_ipv4_get_global_addr(usb_eth_itf.iface, NET_ADDR_PREFERRED);

	return (addr != NULL) ? net_ntohl(addr->s_addr) : 0U;
}

#if defined(CONFIG_NET_DHCPV4)
u8 usb_eth_itf_dhcpc_request(void)
{
	int ret;

	if (usb_eth_itf.iface == NULL) {
		return USB_ETH_ITF_DHCPC_STOP;
	}

	k_sem_reset(&usb_eth_itf.dhcpc_sem);
	usb_eth_itf.dhcpc_stopped = false;
	usb_eth_itf.dhcpc_waiting = true;
	net_dhcpv4_start(usb_eth_itf.iface);
	ret = k_sem_take(&usb_eth_itf.dhcpc_sem, K_MSEC(USB_ETH_ITF_DHCPC_TIMEOUT_MS));
	usb_eth_itf.dhcpc_waiting = false;

	if (usb_eth_itf.dhcpc_stopped) {
		return USB_ETH_ITF_DHCPC_STOP;
	}
	if (ret != 0) {
		LOG_WRN("DHCP timeout");
		net_dhcpv4_stop(usb_eth_itf.iface);
		return USB_ETH_ITF_DHCPC_TIMEOUT;
	}
	usb_eth_itf_print_addr("USB Ethernet got IP");

	return USB_ETH_ITF_DHCPC_ADDRESS_ASSIGNED;
}

void usb_eth_itf_dhcpc_stop(void)
{
	if (usb_eth_itf.iface == NULL) {
		return;
	}
	usb_eth_itf.dhcpc_stopped = true;
	net_dhcpv4_stop(usb_eth_itf.iface);
	if (usb_eth_itf.dhcpc_waiting) {
		k_sem_give(&usb_eth_itf.dhcpc_sem);
	}
}
#else
u8 usb_eth_itf_dhcpc_request(void)
{
	return USB_ETH_ITF_DHCPC_STOP;
}

void usb_eth_itf_dhcpc_stop(void)
{
}
#endif /* CONFIG_NET_DHCPV4 */

#if defined(CONFIG_NET_DHCPV4_SERVER)
int usb_eth_itf_dhcpd_start(void)
{
	struct net_in_addr base;
	int ret;

	if ((usb_eth_itf.iface == NULL) || !usb_eth_itf.has_ip) {
		return -EINVAL;
	}
	if (usb_eth_itf.dhcpd_running) {
		return RTK_SUCCESS;
	}

	/* Leases from <subnet>.100, as the SDK DHCP server hands them out */
	base.s_addr = net_htonl((net_ntohl(usb_eth_itf.ip.s_addr) & 0xFFFFFF00U) | 100U);
	ret = net_dhcpv4_server_start(usb_eth_itf.iface, &base);
	if ((ret != 0) && (ret != -EALREADY)) {
		LOG_ERR("DHCP server start fail %d", ret);
		return ret;
	}
	usb_eth_itf.dhcpd_running = true;

	return RTK_SUCCESS;
}

void usb_eth_itf_dhcpd_stop(void)
{
	if ((usb_eth_itf.iface == NULL) || !usb_eth_itf.dhcpd_running) {
		return;
	}
	(void)net_dhcpv4_server_stop(usb_eth_itf.iface);
	usb_eth_itf.dhcpd_running = false;
}
#else
int usb_eth_itf_dhcpd_start(void)
{
	return -ENOTSUP;
}

void usb_eth_itf_dhcpd_stop(void)
{
}
#endif /* CONFIG_NET_DHCPV4_SERVER */
