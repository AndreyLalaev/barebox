// SPDX-License-Identifier: GPL-2.0-or-later
#define DEBUG 1

#include <common.h>
#include <linux/rtc.h>
#include <linux/scatterlist.h>
#include <linux/virtio.h>
#include <linux/virtio_config.h>
#include <linux/virtio_ids.h>
#include <linux/virtio_ring.h>
#include <linux/virtio_rtc.h>
#include <module.h>

struct virtio_rtc {
	struct rtc_device rtc;
	struct virtqueue *requestq;
	struct virtqueue *alarmq;
};

static int virtio_rtc_xfer(struct virtio_rtc *vrtc,
			   void *req,
			   size_t req_size,
			   void *resp,
			   size_t resp_size)
{
	struct scatterlist req_sg, resp_sg;
	struct scatterlist *sgs[2] = {};
	unsigned int rsize = 0;
	int err = 0;

	sg_init_one(&req_sg, req, req_size);
	sg_init_one(&resp_sg, resp, resp_size);
	sgs[0] = &req_sg;
	sgs[1] = &resp_sg;

	err = virtqueue_add_sgs(vrtc->requestq, sgs, 1, 1, &resp);
	if (err) {
		dev_err(vrtc->rtc.dev, "failed to add sgs\n");
		return err;
	}

	virtqueue_kick(vrtc->requestq);
	virtqueue_get_buf_timeout(vrtc->requestq, &rsize, NSEC_PER_SEC);

	return 0;
}

static void virtio_rtc_read_cfg(struct rtc_device *rtc_dev)
{
	struct virtio_rtc *vrtc = container_of(rtc_dev, struct virtio_rtc, rtc);
	struct virtio_rtc_req_cfg req_cfg = {
		.head.msg_type = VIRTIO_RTC_REQ_CFG,
	};
	struct virtio_rtc_resp_cfg resp_cfg = {};
	unsigned int rsize = 0;
	int err = 0;

	err = virtio_rtc_xfer(vrtc, &req_cfg, sizeof(req_cfg), &resp_cfg, sizeof(resp_cfg));
	if (err) {
		dev_err(rtc_dev->dev, "%s:%d: err = %d\n", __func__, __LINE__, err);
		return;
	}

	dev_dbg(rtc_dev->dev, "rsize = %u; resp size = %lu\n", rsize,
		sizeof(struct virtio_rtc_resp_cfg));

	dev_dbg(rtc_dev->dev, "num_clocks = %d; status = %u\n",
		resp_cfg.num_clocks, resp_cfg.head.status);
}

static int virtio_rtc_read_time(struct rtc_device *rtc_dev, struct rtc_time *tm)
{
	struct virtio_rtc *vrtc = container_of(rtc_dev, struct virtio_rtc, rtc);
	struct virtio_rtc_req_read req_read = {
		.head.msg_type = VIRTIO_RTC_REQ_READ,
		// TODO: find it out dynamically
		.clock_id = 0,
	};
	struct virtio_rtc_resp_read resp_read = {};
	unsigned int rsize = 0;
	int err = 0;

	err = virtio_rtc_xfer(vrtc, &req_read, sizeof(req_read), &resp_read, sizeof(resp_read));
	if (err) {
		dev_err(vrtc->rtc.dev, "Failed to read RTC time\n");
		return err;
	}

	dev_dbg(rtc_dev->dev, "rsize = %u; resp size = %lu\n", rsize,
		sizeof(struct virtio_rtc_resp_read));

	dev_dbg(rtc_dev->dev, "clock_reading = %llu; status = %u\n",
		resp_read.clock_reading, resp_read.head.status);

	u64 now = le64_to_cpu(resp_read.clock_reading);
	do_div(now, 1000000000U);
	rtc_time_to_tm(now, tm);

	return 0;
}

static int virtio_rtc_set_time(struct rtc_device *rtc_dev, struct rtc_time *tm)
{
	return 0;
}

static const struct rtc_class_ops virtio_rtc_ops = {
	.read_time = virtio_rtc_read_time,
	.set_time = virtio_rtc_set_time,
};

static int virtio_rtc_probe(struct virtio_device *vdev)
{
	struct virtio_rtc *vrtc;
	int err = 0;

	vrtc = xzalloc(sizeof(*vrtc));

	vdev->priv = vrtc;

	vrtc->rtc.ops = &virtio_rtc_ops;

	dev_dbg(&vdev->dev, "%s: %d\n", __func__, __LINE__);

	err = virtio_find_vqs(vdev, 1, &vrtc->requestq);
	if (err)
		return err;

	if (virtio_has_feature(vdev, VIRTIO_RTC_F_ALARM)) {
		dev_info(&vdev->dev, "Alarm is supported\n");
	} else {
		dev_info(&vdev->dev, "Alarm is not supported\n");
	}

	virtio_rtc_read_cfg(&vrtc->rtc);

	return rtc_register(&vrtc->rtc);
}

static void virtio_rtc_remove(struct virtio_device *vdev)
{
	dev_info(&vdev->dev, "%s: %d\n", __func__, __LINE__);
}

struct virtio_device_id virtio_rtc_id_table[] = {
	{ .device = VIRTIO_ID_CLOCK, .vendor = VIRTIO_DEV_ANY_ID },
	{}
};

static const unsigned int features[] = {
	VIRTIO_RTC_F_ALARM,
};

struct virtio_driver virtio_rtc_driver = {
	.driver.name = "virtio-rtc",
	.id_table = virtio_rtc_id_table,
	.feature_table = features,
	.feature_table_size = ARRAY_SIZE(features),
	.probe = virtio_rtc_probe,
	.remove = virtio_rtc_remove,
};

module_virtio_driver(virtio_rtc_driver);
MODULE_DESCRIPTION("Virtio RTC");
MODULE_LICENSE("GPL-2.0");
