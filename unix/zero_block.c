// SPDX-License-Identifier: GPL-2.0

#include <linux/blk-mq.h>
#include <linux/blkdev.h>
#include <linux/highmem.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/version.h>

#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 18, 0)
#include <linux/genhd.h>
#endif

#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 15, 0)
#error "zero_block requires Linux 5.15 or newer"
#endif

#define DEVICE_NAME "zero_block"
#define ZERO_BLOCK_SECTOR_SIZE 512
#define DEVICE_SIZE (64ULL * 1024 * 1024)
#define DEVICE_SECTORS (DEVICE_SIZE / ZERO_BLOCK_SECTOR_SIZE)

struct zero_block_device {
	struct blk_mq_tag_set tag_set;
	struct gendisk *disk;
	struct request_queue *queue;
};

static struct zero_block_device device;
static int major_number;

static blk_status_t zero_block_process_request(struct request *request)
{
	struct req_iterator iterator;
	struct bio_vec segment;
	sector_t first_sector = blk_rq_pos(request);
	sector_t sector_count = blk_rq_sectors(request);

	if (req_op(request) != REQ_OP_READ)
		return BLK_STS_NOTSUPP;

	if (first_sector >= DEVICE_SECTORS ||
	    sector_count > DEVICE_SECTORS - first_sector)
		return BLK_STS_IOERR;

	rq_for_each_segment(segment, request, iterator) {
		void *page_address;

		page_address = kmap_local_page(segment.bv_page);
		memset((char *)page_address + segment.bv_offset, 0,
		       segment.bv_len);
		kunmap_local(page_address);
		flush_dcache_page(segment.bv_page);
	}

	return BLK_STS_OK;
}

static blk_status_t zero_block_queue_request(
	struct blk_mq_hw_ctx *hardware_context,
	const struct blk_mq_queue_data *queue_data)
{
	struct request *request = queue_data->rq;
	blk_status_t status;

	(void)hardware_context;
	blk_mq_start_request(request);

	if (blk_rq_is_passthrough(request))
		status = BLK_STS_IOERR;
	else
		status = zero_block_process_request(request);

	blk_mq_end_request(request, status);
	return BLK_STS_OK;
}

static const struct blk_mq_ops zero_block_queue_operations = {
	.queue_rq = zero_block_queue_request,
};

static const struct block_device_operations zero_block_operations = {
	.owner = THIS_MODULE,
};

static int __init zero_block_init(void)
{
	int result;

	major_number = register_blkdev(0, DEVICE_NAME);
	if (major_number < 0)
		return major_number;

	device.tag_set.ops = &zero_block_queue_operations;
	device.tag_set.nr_hw_queues = 1;
	device.tag_set.queue_depth = 64;
	device.tag_set.numa_node = NUMA_NO_NODE;
	device.tag_set.cmd_size = 0;
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 6, 0)
	device.tag_set.flags = BLK_MQ_F_SHOULD_MERGE;
#else
	device.tag_set.flags = 0;
#endif
	device.tag_set.driver_data = &device;

	result = blk_mq_alloc_tag_set(&device.tag_set);
	if (result)
		goto error_unregister_device;

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 9, 0)
	{
		struct queue_limits limits = {
			.logical_block_size = ZERO_BLOCK_SECTOR_SIZE,
		};

		device.disk = blk_mq_alloc_disk(&device.tag_set, &limits,
						&device);
	}
#else
	device.disk = blk_mq_alloc_disk(&device.tag_set, &device);
#endif
	if (IS_ERR(device.disk)) {
		result = PTR_ERR(device.disk);
		goto error_free_tag_set;
	}

	device.queue = device.disk->queue;
	device.queue->queuedata = &device;
	device.disk->major = major_number;
	device.disk->first_minor = 0;
	device.disk->minors = 1;
	device.disk->fops = &zero_block_operations;
	device.disk->private_data = &device;
	snprintf(device.disk->disk_name, DISK_NAME_LEN, DEVICE_NAME);

#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 9, 0)
	blk_queue_logical_block_size(device.queue, ZERO_BLOCK_SECTOR_SIZE);
#endif
	set_capacity(device.disk, DEVICE_SECTORS);
	set_disk_ro(device.disk, true);

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 16, 0)
	result = add_disk(device.disk);
	if (result)
		goto error_put_disk;
#else
	add_disk(device.disk);
#endif

	pr_info(DEVICE_NAME ": registered /dev/%s, size 64 MiB\n",
		device.disk->disk_name);
	return 0;

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 16, 0)
error_put_disk:
	put_disk(device.disk);
#endif
error_free_tag_set:
	blk_mq_free_tag_set(&device.tag_set);
error_unregister_device:
	unregister_blkdev(major_number, DEVICE_NAME);
	return result;
}

static void __exit zero_block_exit(void)
{
	del_gendisk(device.disk);
	put_disk(device.disk);
	blk_mq_free_tag_set(&device.tag_set);
	unregister_blkdev(major_number, DEVICE_NAME);
	pr_info(DEVICE_NAME ": removed\n");
}

module_init(zero_block_init);
module_exit(zero_block_exit);

MODULE_DESCRIPTION("Read-only block device that returns zero-filled data");
MODULE_LICENSE("GPL");
