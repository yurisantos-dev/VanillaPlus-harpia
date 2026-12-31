/*
 * Boeffla Wakelock Blocker (adapted for Linux 3.10)
 *
 * Allows blocking specific wakeup sources from userspace via
 * /sys/class/misc/boeffla_wakelock_blocker/wakelock_blocker
 * (semicolon- or comma-separated wakelock names).
 */

#include <linux/module.h>
#include <linux/device.h>
#include <linux/miscdevice.h>
#include <linux/sysfs.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include "boeffla_wl_blocker.h"

#define BOEFFLA_WL_BLOCKER_VERSION "1.1.0"
#define WL_BUF_LEN 512

static char list_wl[WL_BUF_LEN] = "";
static DEFINE_SPINLOCK(wl_lock);

bool boeffla_wl_blocker_is_blocked(const char *name)
{
	unsigned long flags;
	const char *p;
	size_t nlen;
	bool blocked = false;

	if (!name || !*name)
		return false;

	nlen = strlen(name);

	spin_lock_irqsave(&wl_lock, flags);
	p = list_wl;
	while (*p) {
		const char *sep = strpbrk(p, ";,\n");
		size_t len = sep ? (size_t)(sep - p) : strlen(p);

		if (len == nlen && !strncmp(p, name, len)) {
			blocked = true;
			break;
		}
		if (!sep)
			break;
		p = sep + 1;
	}
	spin_unlock_irqrestore(&wl_lock, flags);

	return blocked;
}

static ssize_t wakelock_blocker_show(struct device *dev,
				     struct device_attribute *attr, char *buf)
{
	unsigned long flags;
	ssize_t ret;

	spin_lock_irqsave(&wl_lock, flags);
	ret = scnprintf(buf, PAGE_SIZE, "%s\n", list_wl);
	spin_unlock_irqrestore(&wl_lock, flags);

	return ret;
}

static ssize_t wakelock_blocker_store(struct device *dev,
				      struct device_attribute *attr,
				      const char *buf, size_t count)
{
	unsigned long flags;
	size_t len;

	len = min_t(size_t, count, WL_BUF_LEN - 1);

	spin_lock_irqsave(&wl_lock, flags);
	memcpy(list_wl, buf, len);
	list_wl[len] = '\0';
	while (len > 0 && (list_wl[len - 1] == '\n' ||
			   list_wl[len - 1] == '\r' ||
			   list_wl[len - 1] == ' '))
		list_wl[--len] = '\0';
	spin_unlock_irqrestore(&wl_lock, flags);

	return count;
}

static ssize_t version_show(struct device *dev,
			    struct device_attribute *attr, char *buf)
{
	return scnprintf(buf, PAGE_SIZE, "%s\n", BOEFFLA_WL_BLOCKER_VERSION);
}

static DEVICE_ATTR(wakelock_blocker, 0644,
		   wakelock_blocker_show, wakelock_blocker_store);
static DEVICE_ATTR(version, 0444, version_show, NULL);

static struct attribute *boeffla_wl_attrs[] = {
	&dev_attr_wakelock_blocker.attr,
	&dev_attr_version.attr,
	NULL,
};

static struct attribute_group boeffla_wl_attr_group = {
	.attrs = boeffla_wl_attrs,
};

static struct miscdevice boeffla_wl_device = {
	.minor = MISC_DYNAMIC_MINOR,
	.name  = "boeffla_wakelock_blocker",
};

static int __init boeffla_wl_blocker_init(void)
{
	int ret;

	ret = misc_register(&boeffla_wl_device);
	if (ret) {
		pr_err("boeffla_wl_blocker: misc_register failed (%d)\n", ret);
		return ret;
	}

	ret = sysfs_create_group(&boeffla_wl_device.this_device->kobj,
				 &boeffla_wl_attr_group);
	if (ret) {
		pr_err("boeffla_wl_blocker: sysfs_create_group failed (%d)\n", ret);
		misc_deregister(&boeffla_wl_device);
		return ret;
	}

	pr_info("boeffla_wl_blocker: initialized (v%s)\n",
		BOEFFLA_WL_BLOCKER_VERSION);
	return 0;
}

late_initcall(boeffla_wl_blocker_init);
