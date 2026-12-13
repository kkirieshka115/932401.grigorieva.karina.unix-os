#include <linux/delay.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/random.h>
#include <linux/slab.h>
#include <linux/workqueue.h>

#define WORK_COUNT 4
#define MAX_ACTIVE_WORKS 2

struct lab_work {
    struct work_struct work;
    unsigned int id;
    unsigned int stages;
    unsigned int completed;
};

static struct workqueue_struct *tsulab_wq;
static struct lab_work *works;
static bool stop_requested;

static void tsulab_work_handler(struct work_struct *work)
{
    struct lab_work *item = container_of(work, struct lab_work, work);
    unsigned int stage;

    for (stage = 0; stage < item->stages; ++stage) {
        if (READ_ONCE(stop_requested)) {
            pr_info("tsulab: work %u cancelled on stage %u/%u\n",
                    item->id, stage + 1, item->stages);
            return;
        }

        pr_info("tsulab: work %u — stage %u/%u\n",
                item->id, stage + 1, item->stages);
        msleep(1000);
        item->completed = stage + 1;
    }

    pr_info("tsulab: work %u finished (%u/%u stages)\n",
            item->id, item->completed, item->stages);
}

static int __init tsulab_init(void)
{
    unsigned int i;
    u32 rnd;

    pr_info("Welcome to the Tomsk State University\n");

    tsulab_wq = alloc_workqueue("tsulab_queue", WQ_UNBOUND, MAX_ACTIVE_WORKS);
    if (!tsulab_wq) {
        pr_err("tsulab: failed to allocate workqueue\n");
        return -ENOMEM;
    }

    works = kcalloc(WORK_COUNT, sizeof(*works), GFP_KERNEL);
    if (!works) {
        destroy_workqueue(tsulab_wq);
        pr_err("tsulab: failed to allocate works array\n");
        return -ENOMEM;
    }

    WRITE_ONCE(stop_requested, false);

    for (i = 0; i < WORK_COUNT; ++i) {
        get_random_bytes(&rnd, sizeof(rnd));
        works[i].id = i + 1;
        works[i].stages = 2 + (rnd % 4);
        works[i].completed = 0;

        INIT_WORK(&works[i].work, tsulab_work_handler);
        queue_work(tsulab_wq, &works[i].work);

        pr_info("tsulab: queued work %u (%u stages)\n",
                works[i].id, works[i].stages);
    }

    return 0;
}

static void __exit tsulab_exit(void)
{
    unsigned int i;

    WRITE_ONCE(stop_requested, true);

    for (i = 0; i < WORK_COUNT; ++i) {
        if (cancel_work_sync(&works[i].work)) {
            pr_info("tsulab: work %u cancelled before execution\n",
                    works[i].id);
        } else {
            pr_info("tsulab: work %u completed or stopped\n",
                    works[i].id);
        }
    }

    destroy_workqueue(tsulab_wq);
    kfree(works);

    pr_info("tsulab: all works finalized, workqueue destroyed\n");
    pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Karina Grigorieva");
MODULE_DESCRIPTION("TSU laboratory module using a custom workqueue");
