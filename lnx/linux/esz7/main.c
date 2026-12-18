// SPDX-License-Identifier: GPL-2.0-only
/*
 *  \brief  ESZ7 driver
 *  \author Aleksey Lekhtin
 *  \date   2025-09-25
 *  \copyright Copyright 2024-2025 E-Service. Miass. Che.
 */

#include <linux/interrupt.h>
#include <linux/ktime.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/printk.h>
#include <linux/rtc.h>
#include <linux/version.h>

#include "esz7.h"

unsigned int debug_level;

static const char *const event_names[ESZ7_MAX_CHANNELS] = {
	"event1",
	"event2",
	"event3",
	"event4",
};

void get_rtc_time(ktime_t *kt, struct rtc_time *t)
{
	*kt = ktime_get_real();
	*t = rtc_ktime_to_tm(*kt);
}

size_t esz7_format_interrupts(const struct ESZ7 *esz7, char *buf, size_t buf_sz)
{
	size_t pos = 0;

	if (!buf || buf_sz == 0)
		return 0;

	buf[0] = '\0';
	for (int i = 0; i < esz7->of_interrupts_cnt; i++) {
		int n = scnprintf(buf + pos, buf_sz - pos, "%s%u",
				  (i > 0) ? " " : "", esz7->of_interrupts[i]);
		pos += n;
		if (pos + 1 >= buf_sz)
			break;
	}
	return pos;
}

static irqreturn_t irq_handler(int irq, void *dev_id)
{
	struct esz7_irq_chan *chan = dev_id;

	if (unlikely(!chan || !chan->esz7 || !chan->esz7->dev))
		return IRQ_NONE;

    atomic_inc(&chan->irq_count);
	DBG(2, "irq[%d] -> %s\n", irq, chan->event_name);

	sysfs_notify(&chan->esz7->dev->kobj, NULL, chan->event_name);

	return IRQ_HANDLED;
}

static int driver_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct ESZ7 *esz7;
	struct resource *res;
	void __iomem *iomem;
	char irq_str[160];
	int irq_idx, err, num;

	debug_level = 0;
	dev_info(dev, "dev name:   %s\n", pdev->name);

	esz7 = devm_kcalloc(dev, 1, sizeof(*esz7), GFP_KERNEL);
	if (!esz7)
		return -ENOMEM;
	esz7->dev = dev;

	for (int i = 0; i < ESZ7_MAX_CHANNELS; i++) {
		esz7->chans[i].esz7 = esz7;
		esz7->chans[i].event_name = event_names[i];
		esz7->chans[i].irq = -1;
	}

	if (of_property_read_string(dev->of_node, "name", &esz7->of_name))
		esz7->of_name = pdev->name;
	dev_info(dev, "name:       %s\n", esz7->of_name);

	if (of_property_read_string(dev->of_node, "version", &esz7->of_version))
		esz7->of_version = "unknown";
	dev_info(dev, "version:    %s\n", esz7->of_version);

	if (of_property_read_string(dev->of_node, "compatible", &esz7->of_compatible))
		esz7->of_compatible = "unknown";
	dev_info(dev, "compatible: %s\n", esz7->of_compatible);

	if (of_property_read_u32(dev->of_node, "reg", &esz7->of_reg))
		esz7->of_reg = 0;
	dev_info(dev, "regs:       0x%08X\n", esz7->of_reg);

	num = of_property_count_u32_elems(dev->of_node, "interrupts");
	if (num > 0) {
		if (num > ARRAY_SIZE(esz7->of_interrupts))
			num = ARRAY_SIZE(esz7->of_interrupts);
		if (of_property_read_u32_array(dev->of_node, "interrupts",
					       esz7->of_interrupts, num) == 0) {
			esz7->of_interrupts_cnt = num;
		}
	}

	esz7_format_interrupts(esz7, irq_str, sizeof(irq_str));
	dev_info(dev, "interrupts: %s\n", irq_str);

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	iomem = devm_ioremap_resource(dev, res);
	if (IS_ERR(iomem)) {
		dev_err(dev, "devm_ioremap_resource() failed (%ld)\n",
			PTR_ERR(iomem));
		return PTR_ERR(iomem);
	}
	esz7->iomem = iomem;

	platform_set_drvdata(pdev, esz7);

	// Создаём sysfs-атрибуты ДО включения прерываний, чтобы sysfs_notify
	// не сработал до появления файлов в /sys
	err = esz7_create_sysfs_attributes(dev);
	if (err)
		return err;

	num = platform_irq_count(pdev);
	dev_info(dev, "num of irq: %d (see /proc/interrupts)\n", num);

	for (int i = 0; i < num && i < ESZ7_MAX_CHANNELS; i++) {
		irq_idx = platform_get_irq(pdev, i);
		if (irq_idx < 0) {
			dev_err(dev, "platform_get_irq(dev, %d) failed (%d)\n",
				i, irq_idx);
			continue;
		}
		dev_info(dev, "irq idx[%d]: %d -> %s\n",
			 i, irq_idx, esz7->chans[i].event_name);

		err = devm_request_irq(dev, irq_idx, irq_handler, 0,
				       esz7->chans[i].event_name,
				       &esz7->chans[i]);
		if (err) {
			dev_err(dev, "devm_request_irq(dev, %d) failed (%d)\n",
				irq_idx, err);
		} else {
			esz7->chans[i].irq = irq_idx;
		}
	}

	return 0;
}

#if LINUX_VERSION_MAJOR == 6 && LINUX_VERSION_PATCHLEVEL == 1 && \
	LINUX_VERSION_SUBLEVEL == 0
static int driver_remove(struct platform_device *pdev)
#else
static void driver_remove(struct platform_device *pdev)
#endif
{
	struct device *dev = &pdev->dev;
	struct ESZ7 *esz7 = platform_get_drvdata(pdev);

	dev_info(dev, "+++ removing driver...\n");

	// 1. Сначала отключаем все прерывания (dev_id должен совпадать с переданным в request_irq)
	for (int i = 0; i < ESZ7_MAX_CHANNELS; i++) {
		if (esz7->chans[i].irq >= 0) {
			devm_free_irq(dev, esz7->chans[i].irq, &esz7->chans[i]);
			esz7->chans[i].irq = -1;
		}
	}

	// 2. Теперь безопасно удаляем sysfs-атрибуты
	esz7_remove_sysfs_attributes(dev);

	dev_info(dev, "+++ driver removed\n");

#if LINUX_VERSION_MAJOR == 6 && LINUX_VERSION_PATCHLEVEL == 1 && \
	LINUX_VERSION_SUBLEVEL == 0
	return 0;
#endif
}

static const struct of_device_id match_table[] = {
	{ .compatible = "esz7,ads125h01" },
	{},
};
MODULE_DEVICE_TABLE(of, match_table);

static struct platform_driver thedriver = {
	.probe = driver_probe,
	.remove = driver_remove,
	.driver = {
		.name = MODULE_NAME,
		.of_match_table = match_table,
	},
};

module_platform_driver(thedriver);

MODULE_AUTHOR("A.Lekhtin <avl.mail.post@gmail.com>");
MODULE_DESCRIPTION("ESZ7");
MODULE_LICENSE("GPL v2");

