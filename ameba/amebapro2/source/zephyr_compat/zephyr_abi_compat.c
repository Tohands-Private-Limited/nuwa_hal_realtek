/*
 * Copyright (c) 2026 Tohands
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Entry points the prebuilt AmebaPro2 libraries in lib/ still call, but which newer
 * Zephyr no longer provides out of line. The libraries were built against Zephyr 4.2
 * headers; with CONFIG_USERSPACE off, their syscalls compiled to direct z_impl_*() calls.
 * Remove each shim once Realtek ships libraries rebuilt against the Zephyr in use.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

/*
 * Zephyr 4.2: int32_t z_impl_k_sleep(k_timeout_t) in kernel/sched.c.
 * Zephyr 4.5: k_sleep() is an inline over the k_sleep_ticks() syscall; same return
 * contract (ms left, or K_TICKS_FOREVER for K_FOREVER).
 * Callers: libnn (vipdrv_os_delay), libispfeature (vTaskDelay).
 */
int32_t z_impl_k_sleep(k_timeout_t timeout);

int32_t z_impl_k_sleep(k_timeout_t timeout)
{
	return k_sleep(timeout);
}

#ifdef CONFIG_PICOLIBC
/*
 * libnn was built with newlib, where vsnprintk() is a function. Under picolibc,
 * <zephyr/sys/printk.h> makes it a macro over vsnprintf(), so provide the symbol.
 */
#undef vsnprintk
int vsnprintk(char *str, size_t size, const char *fmt, va_list ap);

int vsnprintk(char *str, size_t size, const char *fmt, va_list ap)
{
	return vsnprintf(str, size, fmt, ap);
}
#endif /* CONFIG_PICOLIBC */
