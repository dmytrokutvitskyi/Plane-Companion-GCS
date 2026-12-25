#include <linux/hrtimer.h>
#include <linux/iio/iio.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/string.h>

struct imu_mock_state {
	struct hrtimer timer;
	s32 roll_mdeg;
	s32 pitch_mdeg;
	s32 yaw_mdeg;
	s32 altitude_mm;
	u32 seq;
};

static enum hrtimer_restart imu_mock_tick(struct hrtimer *timer)
{
	struct imu_mock_state *st = container_of(timer, struct imu_mock_state, timer);
	u32 seq = READ_ONCE(st->seq) + 1;

	WRITE_ONCE(st->seq, seq);
	WRITE_ONCE(st->roll_mdeg, (seq % 300) * 50);
	WRITE_ONCE(st->pitch_mdeg, (seq % 200) * 40);
	WRITE_ONCE(st->yaw_mdeg, (seq * 200) % 360000);
	WRITE_ONCE(st->altitude_mm, 100000 + (seq % 50) * 20);
	hrtimer_forward_now(timer, ms_to_ktime(20));
	return HRTIMER_RESTART;
}

static int imu_mock_read_raw(struct iio_dev *indio_dev, struct iio_chan_spec const *chan,
			     int *val, int *val2, long mask)
{
	struct imu_mock_state *st = iio_priv(indio_dev);

	if (mask != IIO_CHAN_INFO_RAW)
		return -EINVAL;

	switch (chan->channel) {
	case 0:
		*val = READ_ONCE(st->roll_mdeg);
		break;
	case 1:
		*val = READ_ONCE(st->pitch_mdeg);
		break;
	case 2:
		*val = READ_ONCE(st->yaw_mdeg);
		break;
	case 3:
		*val = READ_ONCE(st->altitude_mm);
		break;
	default:
		return -EINVAL;
	}
	*val2 = 0;
	return IIO_VAL_INT;
}

static const struct iio_info imu_mock_info = {
	.read_raw = imu_mock_read_raw,
};

#define IMU_CHAN(_name, _idx)                                                                      \
	{                                                                                          \
		.type = IIO_ANGL,                                                                  \
		.indexed = 1,                                                                      \
		.channel = _idx,                                                                   \
		.info_mask_separate = BIT(IIO_CHAN_INFO_RAW),                                      \
		.extend_name = _name,                                                              \
	}

static const struct iio_chan_spec imu_mock_channels[] = {
	IMU_CHAN("roll", 0),
	IMU_CHAN("pitch", 1),
	IMU_CHAN("yaw", 2),
	{
		.type = IIO_DISTANCE,
		.indexed = 1,
		.channel = 3,
		.info_mask_separate = BIT(IIO_CHAN_INFO_RAW),
		.extend_name = "altitude",
	},
};

static ssize_t raw_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	struct imu_mock_state *st = iio_priv(dev_to_iio_dev(dev));
	s32 value = 0;

	if (strcmp(attr->attr.name, "in_roll_raw") == 0)
		value = READ_ONCE(st->roll_mdeg);
	else if (strcmp(attr->attr.name, "in_pitch_raw") == 0)
		value = READ_ONCE(st->pitch_mdeg);
	else if (strcmp(attr->attr.name, "in_yaw_raw") == 0)
		value = READ_ONCE(st->yaw_mdeg);
	else
		value = READ_ONCE(st->altitude_mm);
	return sysfs_emit(buf, "%d\n", value);
}

static DEVICE_ATTR(in_roll_raw, 0444, raw_show, NULL);
static DEVICE_ATTR(in_pitch_raw, 0444, raw_show, NULL);
static DEVICE_ATTR(in_yaw_raw, 0444, raw_show, NULL);
static DEVICE_ATTR(in_altitude_raw, 0444, raw_show, NULL);

static struct attribute *imu_mock_attrs[] = {
	&dev_attr_in_roll_raw.attr,
	&dev_attr_in_pitch_raw.attr,
	&dev_attr_in_yaw_raw.attr,
	&dev_attr_in_altitude_raw.attr,
	NULL,
};

static const struct attribute_group imu_mock_group = {
	.attrs = imu_mock_attrs,
};

static int imu_mock_probe(struct platform_device *pdev)
{
	struct iio_dev *indio_dev;
	struct imu_mock_state *st;
	int ret;

	indio_dev = devm_iio_device_alloc(&pdev->dev, sizeof(*st));
	if (!indio_dev)
		return -ENOMEM;

	st = iio_priv(indio_dev);
	indio_dev->name = "imu_mock";
	indio_dev->info = &imu_mock_info;
	indio_dev->modes = INDIO_DIRECT_MODE;
	indio_dev->channels = imu_mock_channels;
	indio_dev->num_channels = ARRAY_SIZE(imu_mock_channels);

	ret = iio_device_register(indio_dev);
	if (ret)
		return ret;

	ret = sysfs_create_group(&indio_dev->dev.kobj, &imu_mock_group);
	if (ret) {
		iio_device_unregister(indio_dev);
		return ret;
	}

	hrtimer_init(&st->timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	st->timer.function = imu_mock_tick;
	hrtimer_start(&st->timer, ms_to_ktime(20), HRTIMER_MODE_REL);
	platform_set_drvdata(pdev, indio_dev);
	return 0;
}

static int imu_mock_remove(struct platform_device *pdev)
{
	struct iio_dev *indio_dev = platform_get_drvdata(pdev);
	struct imu_mock_state *st = iio_priv(indio_dev);

	hrtimer_cancel(&st->timer);
	sysfs_remove_group(&indio_dev->dev.kobj, &imu_mock_group);
	iio_device_unregister(indio_dev);
	return 0;
}

static const struct of_device_id imu_mock_of_match[] = {
	{ .compatible = "plane,imu-mock" },
	{ }
};
MODULE_DEVICE_TABLE(of, imu_mock_of_match);

static struct platform_driver imu_mock_driver = {
	.probe = imu_mock_probe,
	.remove = imu_mock_remove,
	.driver = {
		.name = "imu_mock",
		.of_match_table = imu_mock_of_match,
	},
};

static struct platform_device *imu_mock_pdev;

static int __init imu_mock_init(void)
{
	int ret = platform_driver_register(&imu_mock_driver);
	if (ret)
		return ret;
	imu_mock_pdev = platform_device_register_simple("imu_mock", -1, NULL, 0);
	if (IS_ERR(imu_mock_pdev)) {
		platform_driver_unregister(&imu_mock_driver);
		return PTR_ERR(imu_mock_pdev);
	}
	return 0;
}

static void __exit imu_mock_exit(void)
{
	platform_device_unregister(imu_mock_pdev);
	platform_driver_unregister(&imu_mock_driver);
}

module_init(imu_mock_init);
module_exit(imu_mock_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("plane-companion");
MODULE_DESCRIPTION("Mock IIO IMU for QEMU companion tests");
