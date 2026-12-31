/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _LINUX_DYN_SYNC_CNTRL_H
#define _LINUX_DYN_SYNC_CNTRL_H

#include <linux/compiler.h>
#include <linux/types.h>

#ifdef CONFIG_DYNAMIC_FSYNC
extern bool dyn_fsync_active;
extern bool dyn_fsync_suspended;
extern void dyn_fsync_flush_all(void);

static inline bool dyn_fsync_should_defer(void)
{
	return likely(dyn_fsync_active && !dyn_fsync_suspended);
}
#else
static inline bool dyn_fsync_should_defer(void)
{
	return false;
}
#endif

#endif /* _LINUX_DYN_SYNC_CNTRL_H */
