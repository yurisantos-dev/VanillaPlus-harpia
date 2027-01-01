/*
 * Zen I/O scheduler
 *
 * Copyright (C) 2012 Brandon Berhent <bbedward@gmail.com>
 *
 * FCFS, dispatches are back-inserted, deadlines ensure fairness.
 * Should work best with devices where there is no travel delay (eMMC/SSD).
 */
#include <linux/blkdev.h>
#include <linux/elevator.h>
#include <linux/bio.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/slab.h>

enum { ZEN_ASYNC, ZEN_SYNC };

static const int sync_expire = HZ / 2;
static const int async_expire = 5 * HZ;
static const int fifo_batch = 16;

struct zen_data {
	struct list_head fifo_list[2];
	unsigned int batching;
	int fifo_expire[2];
	int fifo_batch;
};

static void zen_merged_requests(struct request_queue *q, struct request *rq,
				struct request *next)
{
	if (!list_empty(&rq->queuelist) && !list_empty(&next->queuelist)) {
		if (time_before(rq_fifo_time(next), rq_fifo_time(rq))) {
			list_move(&rq->queuelist, &next->queuelist);
			rq_set_fifo_time(rq, rq_fifo_time(next));
		}
	}
	rq_fifo_clear(next);
}

static void zen_add_request(struct request_queue *q, struct request *rq)
{
	struct zen_data *zdata = q->elevator->elevator_data;
	const int sync = rq_is_sync(rq);

	rq_set_fifo_time(rq, jiffies + zdata->fifo_expire[sync]);
	list_add_tail(&rq->queuelist, &zdata->fifo_list[sync]);
}

static struct request *zen_expired_request(struct zen_data *zdata, int sync)
{
	struct list_head *list = &zdata->fifo_list[sync];
	struct request *rq;

	if (list_empty(list))
		return NULL;

	rq = rq_entry_fifo(list->next);
	if (time_after_eq(jiffies, rq_fifo_time(rq)))
		return rq;

	return NULL;
}

static struct request *zen_choose_request(struct zen_data *zdata)
{
	struct request *rq;

	rq = zen_expired_request(zdata, ZEN_SYNC);
	if (rq)
		return rq;
	rq = zen_expired_request(zdata, ZEN_ASYNC);
	if (rq)
		return rq;

	if (!list_empty(&zdata->fifo_list[ZEN_SYNC]))
		return rq_entry_fifo(zdata->fifo_list[ZEN_SYNC].next);
	if (!list_empty(&zdata->fifo_list[ZEN_ASYNC]))
		return rq_entry_fifo(zdata->fifo_list[ZEN_ASYNC].next);

	return NULL;
}

static int zen_dispatch_requests(struct request_queue *q, int force)
{
	struct zen_data *zdata = q->elevator->elevator_data;
	struct request *rq;

	if (zdata->batching >= zdata->fifo_batch)
		zdata->batching = 0;

	rq = zen_choose_request(zdata);
	if (!rq)
		return 0;

	list_del_init(&rq->queuelist);
	zdata->batching++;
	elv_dispatch_sort(q, rq);
	return 1;
}

static int zen_init_queue(struct request_queue *q, struct elevator_type *e)
{
	struct zen_data *priv;
	struct elevator_queue *eq;

	eq = elevator_alloc(q, e);
	if (!eq)
		return -ENOMEM;

	priv = kmalloc_node(sizeof(*priv), GFP_KERNEL | __GFP_ZERO, q->node);
	if (!priv) {
		kobject_put(&eq->kobj);
		return -ENOMEM;
	}
	eq->elevator_data = priv;

	INIT_LIST_HEAD(&priv->fifo_list[ZEN_SYNC]);
	INIT_LIST_HEAD(&priv->fifo_list[ZEN_ASYNC]);
	priv->batching = 0;
	priv->fifo_expire[ZEN_SYNC] = sync_expire;
	priv->fifo_expire[ZEN_ASYNC] = async_expire;
	priv->fifo_batch = fifo_batch;

	spin_lock_irq(q->queue_lock);
	q->elevator = eq;
	spin_unlock_irq(q->queue_lock);
	return 0;
}

static void zen_exit_queue(struct elevator_queue *e)
{
	struct zen_data *zdata = e->elevator_data;

	BUG_ON(!list_empty(&zdata->fifo_list[ZEN_SYNC]));
	BUG_ON(!list_empty(&zdata->fifo_list[ZEN_ASYNC]));
	kfree(zdata);
}

#define SHOW_FUNCTION(__FUNC, __VAR, __CONV) \
static ssize_t __FUNC(struct elevator_queue *e, char *page) \
{ \
	struct zen_data *zdata = e->elevator_data; \
	int __data = __VAR; \
	if (__CONV) \
		__data = jiffies_to_msecs(__data); \
	return sprintf(page, "%d\n", __data); \
}
SHOW_FUNCTION(zen_sync_expire_show, zdata->fifo_expire[ZEN_SYNC], 1);
SHOW_FUNCTION(zen_async_expire_show, zdata->fifo_expire[ZEN_ASYNC], 1);
SHOW_FUNCTION(zen_fifo_batch_show, zdata->fifo_batch, 0);
#undef SHOW_FUNCTION

#define STORE_FUNCTION(__FUNC, __PTR, MIN, MAX, __CONV) \
static ssize_t __FUNC(struct elevator_queue *e, const char *page, size_t count) \
{ \
	struct zen_data *zdata = e->elevator_data; \
	int __data; \
	int ret = kstrtoint(page, 10, &__data); \
	if (ret) \
		return ret; \
	if (__data < (MIN)) \
		__data = (MIN); \
	else if (__data > (MAX)) \
		__data = (MAX); \
	*(__PTR) = __CONV ? msecs_to_jiffies(__data) : __data; \
	return count; \
}
STORE_FUNCTION(zen_sync_expire_store, &zdata->fifo_expire[ZEN_SYNC], 0, INT_MAX, 1);
STORE_FUNCTION(zen_async_expire_store, &zdata->fifo_expire[ZEN_ASYNC], 0, INT_MAX, 1);
STORE_FUNCTION(zen_fifo_batch_store, &zdata->fifo_batch, 1, INT_MAX, 0);
#undef STORE_FUNCTION

#define ZEN_ATTR(name) \
	__ATTR(name, S_IRUGO | S_IWUSR, zen_##name##_show, zen_##name##_store)

static struct elv_fs_entry zen_attrs[] = {
	ZEN_ATTR(sync_expire),
	ZEN_ATTR(async_expire),
	ZEN_ATTR(fifo_batch),
	__ATTR_NULL
};

static struct elevator_type iosched_zen = {
	.ops = {
		.elevator_merge_req_fn		= zen_merged_requests,
		.elevator_dispatch_fn		= zen_dispatch_requests,
		.elevator_add_req_fn		= zen_add_request,
		.elevator_init_fn		= zen_init_queue,
		.elevator_exit_fn		= zen_exit_queue,
	},
	.elevator_attrs = zen_attrs,
	.elevator_name = "zen",
	.elevator_owner = THIS_MODULE,
};

static int __init zen_init(void)
{
	return elv_register(&iosched_zen);
}

static void __exit zen_exit(void)
{
	elv_unregister(&iosched_zen);
}

module_init(zen_init);
module_exit(zen_exit);

MODULE_AUTHOR("Brandon Berhent");
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Zen IO scheduler");
