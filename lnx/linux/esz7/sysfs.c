// SPDX-License-Identifier: GPL-2.0-only
/*
 * \brief  sysfs operations for ESZ7 driver
 * \author Aleksey Lekhtin
 * \date   2025-09-25
 * \copyright Copyright 2024-2025 E-Service. Miass. Che.
 */

#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/atomic.h>
#include <linux/device.h>
#include <linux/string.h>
#include <linux/sysfs.h>

#include "esz7.h"

static ssize_t event_show_common(struct device *dev, int idx, char *buf)
{
	struct ESZ7 *esz7 = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", atomic_read(&esz7->chans[idx].irq_count));
}

static ssize_t event_store_common(struct device *dev, int idx,
				  const char *buf, size_t count)
{
	struct ESZ7 *esz7 = dev_get_drvdata(dev);
	unsigned int val;

	if (kstrtouint(buf, 0, &val) == 0 && val == 0) {
		atomic_set(&esz7->chans[idx].irq_count, 0);
		return count;
	}

	sysfs_notify(&dev->kobj, NULL, esz7->chans[idx].event_name);
	return count;
}

static ssize_t event1_show(struct device *dev, struct device_attribute *attr,
			   char *buf)
{
	return event_show_common(dev, 0, buf);
}

static ssize_t event1_store(struct device *dev, struct device_attribute *attr,
			    const char *buf, size_t count)
{
	return event_store_common(dev, 0, buf, count);
}

static ssize_t event2_show(struct device *dev, struct device_attribute *attr,
			   char *buf)
{
	return event_show_common(dev, 1, buf);
}

static ssize_t event2_store(struct device *dev, struct device_attribute *attr,
			    const char *buf, size_t count)
{
	return event_store_common(dev, 1, buf, count);
}

static ssize_t event3_show(struct device *dev, struct device_attribute *attr,
			   char *buf)
{
	return event_show_common(dev, 2, buf);
}

static ssize_t event3_store(struct device *dev, struct device_attribute *attr,
			    const char *buf, size_t count)
{
	return event_store_common(dev, 2, buf, count);
}

static ssize_t event4_show(struct device *dev, struct device_attribute *attr,
			   char *buf)
{
	return event_show_common(dev, 3, buf);
}

static ssize_t event4_store(struct device *dev, struct device_attribute *attr,
			    const char *buf, size_t count)
{
	return event_store_common(dev, 3, buf, count);
}

static ssize_t name_show(struct device *dev, struct device_attribute *attr,
			 char *buf)
{
	struct ESZ7 *esz7 = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%s\n", esz7->of_name);
}

static ssize_t version_show(struct device *dev, struct device_attribute *attr,
			    char *buf)
{
	struct ESZ7 *esz7 = dev_get_drvdata(dev);
	char irq_str[160];

	esz7_format_interrupts(esz7, irq_str, sizeof(irq_str));

	return sysfs_emit(buf,
			 "Module: %s Ver: %s\n"
			 "Device: %s\n"
			 "ver: %s\n"
			 "compatible: %s\n"
			 "regs: 0x%08X\n"
			 "interrupts: %s\n",
			 MODULE_NAME, MODULE_VERS, esz7->of_name,
			 esz7->of_version, esz7->of_compatible, esz7->of_reg,
			 irq_str);
}

static ssize_t compatible_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	struct ESZ7 *esz7 = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%s\n", esz7->of_compatible);
}

static ssize_t reg_show(struct device *dev, struct device_attribute *attr,
			char *buf)
{
	struct ESZ7 *esz7 = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%08x\n", esz7->of_reg);
}

static ssize_t interrupts_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	struct ESZ7 *esz7 = dev_get_drvdata(dev);
	char irq_str[160];

	esz7_format_interrupts(esz7, irq_str, sizeof(irq_str));

	return sysfs_emit(buf, "%s\n", irq_str);
}

static ssize_t debuglevel_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%u\n", debug_level);
}

static ssize_t debuglevel_store(struct device *dev,
				struct device_attribute *attr, const char *buf,
				size_t count)
{
	int ret = kstrtouint(buf, 0, &debug_level);

	return ret ? ret : count;
}

static DEVICE_ATTR_RW(event1);
static DEVICE_ATTR_RW(event2);
static DEVICE_ATTR_RW(event3);
static DEVICE_ATTR_RW(event4);
static DEVICE_ATTR_RO(name);
static DEVICE_ATTR_RO(version);
static DEVICE_ATTR_RO(reg);
static DEVICE_ATTR_RO(compatible);
static DEVICE_ATTR_RO(interrupts);
static DEVICE_ATTR_RW(debuglevel);

static struct attribute *esz7_attrs[] = {
	&dev_attr_event1.attr,
	&dev_attr_event2.attr,
	&dev_attr_event3.attr,
	&dev_attr_event4.attr,
	&dev_attr_name.attr,
	&dev_attr_version.attr,
	&dev_attr_compatible.attr,
	&dev_attr_reg.attr,
	&dev_attr_interrupts.attr,
	&dev_attr_debuglevel.attr,
	NULL,
};
ATTRIBUTE_GROUPS(esz7);

int esz7_create_sysfs_attributes(struct device *dev)
{
	int err = sysfs_create_groups(&dev->kobj, esz7_groups);

	if (err)
		dev_err(dev, "sysfs_create_groups() failed. err: %d\n", err);
	return err;
}

void esz7_remove_sysfs_attributes(struct device *dev)
{
	sysfs_remove_groups(&dev->kobj, esz7_groups);
}
