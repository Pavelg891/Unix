#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/blk-mq.h>
#include <linux/blkdev.h>
#include <linux/vmalloc.h>

#define ZERO_BLK_NAME "zero_blk"
#define ZERO_BLK_SIZE (1024 * 1024)

static struct blk_mq_tag_set zero_tag_set;
static struct gendisk *zero_disk;
static int zero_major;

static blk_status_t zero_queue_rq(struct blk_mq_hw_ctx *hctx,
                                  const struct blk_mq_queue_data *bd)
{
    struct request *rq = bd->rq;
    struct req_iterator iter;
    struct bio_vec bvec;

    blk_mq_start_request(rq);

    if (rq_data_dir(rq) == WRITE) {
        blk_mq_end_request(rq, BLK_STS_OK);
        return BLK_STS_OK;
    }

    rq_for_each_segment(bvec, rq, iter) {
        char *buf = page_address(bvec.bv_page) + bvec.bv_offset;
        memset(buf, 0, bvec.bv_len);
    }

    blk_mq_end_request(rq, BLK_STS_OK);
    return BLK_STS_OK;
}

static const struct blk_mq_ops zero_mq_ops = {
    .queue_rq = zero_queue_rq,
};

static int __init zero_blk_init(void)
{
    int ret;

    zero_major = register_blkdev(0, ZERO_BLK_NAME);
    if (zero_major < 0)
        return zero_major;

    memset(&zero_tag_set, 0, sizeof(zero_tag_set));
    zero_tag_set.ops = &zero_mq_ops;
    zero_tag_set.nr_hw_queues = 1;
    zero_tag_set.queue_depth = 128;
    zero_tag_set.numa_node = NUMA_NO_NODE;
    zero_tag_set.flags = BLK_MQ_F_SHOULD_MERGE;
    zero_tag_set.cmd_size = 0;

    ret = blk_mq_alloc_tag_set(&zero_tag_set);
    if (ret)
        goto out_unregister;

    zero_disk = blk_mq_alloc_disk(&zero_tag_set, NULL, NULL);
    if (IS_ERR(zero_disk)) {
        ret = PTR_ERR(zero_disk);
        goto out_free_tag_set;
    }

    zero_disk->major = zero_major;
    zero_disk->first_minor = 0;
    zero_disk->minors = 1;
    zero_disk->fops = NULL;
    zero_disk->private_data = NULL;
    strscpy(zero_disk->disk_name, ZERO_BLK_NAME, DISK_NAME_LEN);
    set_capacity(zero_disk, ZERO_BLK_SIZE / 512);

    ret = add_disk(zero_disk);
    if (ret)
        goto out_cleanup_disk;

    pr_info("zero_blk: loaded, major=%d\n", zero_major);
    return 0;

out_cleanup_disk:
    put_disk(zero_disk);
out_free_tag_set:
    blk_mq_free_tag_set(&zero_tag_set);
out_unregister:
    unregister_blkdev(zero_major, ZERO_BLK_NAME);
    return ret;
}

static void __exit zero_blk_exit(void)
{
    del_gendisk(zero_disk);
    put_disk(zero_disk);
    blk_mq_free_tag_set(&zero_tag_set);
    unregister_blkdev(zero_major, ZERO_BLK_NAME);
    pr_info("zero_blk: unloaded\n");
}

module_init(zero_blk_init);
module_exit(zero_blk_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Zero block device emulator");