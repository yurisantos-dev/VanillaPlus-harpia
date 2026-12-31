/*
 * Dynamic sync control driver (adapted for Linux 3.10 + CONFIG_FB)
 *
 * Based on Dynamic Sync Control v2.0 by Paul Reioux (faux123).
 * Defers fsync/fdatasync while the display is active and flushes dirty
 * buffers when the display blanks, on reboot, or when disabled via sysfs.
 */

#include <linux/module.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/mutex.h>
#include <linux/notifier.h>
#include <linux/reboot.h>
#include <linux/fb.h>
#include <linux/fs.h>
#include <linux/dyn_sync_cntrl.h>

#define DYN_FSYNC_VERSION "2.0"

bool dyn_fsync_active __read_mostly = true;
bool dyn_fsync_suspended __read_mostly = false;

static DEFINE_MUTEX(fsync_mutex);
static struct kobject *dyn_fsync_kobj;

static void dyn_fsync_force_flush(void)
{
	dyn_fsync_flush_all();
}

static ssize_t dyn_fsync_active_show(struct kobject *kobj,
				     struct kobj_attribute *attr, char *buf)
{
	return scnprintf(buf, PAGE_SIZE, "%u\n", dyn_fsync_active ? 1 : 0);
}

static ssize_t dyn_fsync_active_store(struct kobject *kobj,
				      struct kobj_attribute *attr,
				      const char *buf, size_t count)
{
	unsigned int val;
	int ret;

	ret = kstrtouint(buf, 0, &val);
	if (ret)
		return ret;

	if (val > 1)
		return -EINVAL;

	mutex_lock(&fsync_mutex);
	if (val) {
		dyn_fsync_active = true;
	} else {
		dyn_fsync_active = false;
		smp_wmb();
		dyn_fsync_force_flush();
	}
	mutex_unlock(&fsync_mutex);

	return count;
}

static ssize_t dyn_fsync_version_show(struct kobject *kobj,
				      struct kobj_attribute *attr, char *buf)
{
	return scnprintf(buf, PAGE_SIZE, "version: %s by faux123\n",
			 DYN_FSYNC_VERSION);
}

static struct kobj_attribute dyn_fsync_active_attr =
	__ATTR(Dyn_fsync_active, 0644,
	       dyn_fsync_active_show, dyn_fsync_active_store);

static struct kobj_attribute dyn_fsync_version_attr =
	__ATTR(Dyn_fsync_version, 0444,
	       dyn_fsync_version_show, NULL);

static struct attribute *dyn_fsync_attrs[] = {
	&dyn_fsync_active_attr.attr,
	&dyn_fsync_version_attr.attr,
	NULL,
};

static struct attribute_group dyn_fsync_attr_group = {
	.attrs = dyn_fsync_attrs,
};

static int dyn_fsync_fb_callback(struct notifier_block *self,
				 unsigned long event, void *data)
{
	struct fb_event *evdata = data;
	int *blank;

	if (event != FB_EVENT_BLANK || !evdata || !evdata->data)
		return NOTIFY_OK;

	blank = evdata->data;

	mutex_lock(&fsync_mutex);
	switch (*blank) {
	case FB_BLANK_UNBLANK:
		dyn_fsync_suspended = false;
		break;
	case FB_BLANK_POWERDOWN:
	case FB_BLANK_HSYNC_SUSPEND:
	case FB_BLANK_VSYNC_SUSPEND:
	case FB_BLANK_NORMAL:
		if (!dyn_fsync_suspended) {
			dyn_fsync_suspended = true;
			smp_wmb();
			if (dyn_fsync_active)
				dyn_fsync_force_flush();
		}
		break;
	default:
		break;
	}
	mutex_unlock(&fsync_mutex);

	return NOTIFY_OK;
}

static struct notifier_block dyn_fsync_fb_notif = {
	.notifier_call = dyn_fsync_fb_callback,
};

static int dyn_fsync_reboot_handler(struct notifier_block *this,
				    unsigned long code, void *unused)
{
	mutex_lock(&fsync_mutex);
	dyn_fsync_suspended = true;
	smp_wmb();
	if (dyn_fsync_active)
		dyn_fsync_force_flush();
	mutex_unlock(&fsync_mutex);

	return NOTIFY_OK;
}

static struct notifier_block dyn_fsync_reboot_notif = {
	.notifier_call = dyn_fsync_reboot_handler,
};

static int dyn_fsync_panic_handler(struct notifier_block *this,
				   unsigned long event, void *ptr)
{
	dyn_fsync_suspended = true;
	smp_wmb();
	emergency_sync();

	return NOTIFY_OK;
}

static struct notifier_block dyn_fsync_panic_notif = {
	.notifier_call = dyn_fsync_panic_handler,
};

static int __init dyn_fsync_init(void)
{
	int ret;

	dyn_fsync_kobj = kobject_create_and_add("dyn_fsync", kernel_kobj);
	if (!dyn_fsync_kobj) {
		pr_err("dyn_fsync: failed to create kobject\n");
		return -ENOMEM;
	}

	ret = sysfs_create_group(dyn_fsync_kobj, &dyn_fsync_attr_group);
	if (ret) {
		pr_err("dyn_fsync: failed to create sysfs group (%d)\n", ret);
		goto err_kobj;
	}

	ret = fb_register_client(&dyn_fsync_fb_notif);
	if (ret) {
		pr_err("dyn_fsync: failed to register fb client (%d)\n", ret);
		goto err_sysfs;
	}

	ret = register_reboot_notifier(&dyn_fsync_reboot_notif);
	if (ret) {
		pr_err("dyn_fsync: failed to register reboot notifier (%d)\n", ret);
		goto err_fb;
	}

	atomic_notifier_chain_register(&panic_notifier_list,
				       &dyn_fsync_panic_notif);

	pr_info("dyn_fsync: initialized (version %s)\n", DYN_FSYNC_VERSION);
	return 0;

err_fb:
	fb_unregister_client(&dyn_fsync_fb_notif);
err_sysfs:
	sysfs_remove_group(dyn_fsync_kobj, &dyn_fsync_attr_group);
err_kobj:
	kobject_put(dyn_fsync_kobj);
	return ret;
}

static void __exit dyn_fsync_exit(void)
{
	atomic_notifier_chain_unregister(&panic_notifier_list,
					 &dyn_fsync_panic_notif);
	unregister_reboot_notifier(&dyn_fsync_reboot_notif);
	fb_unregister_client(&dyn_fsync_fb_notif);
	sysfs_remove_group(dyn_fsync_kobj, &dyn_fsync_attr_group);
	kobject_put(dyn_fsync_kobj);
}

late_initcall(dyn_fsync_init);
module_exit(dyn_fsync_exit);

MODULE_AUTHOR("Paul Reioux <reioux@gmail.com>");
MODULE_DESCRIPTION("Dynamic Fsync Control");
MODULE_LICENSE("GPL v2");
