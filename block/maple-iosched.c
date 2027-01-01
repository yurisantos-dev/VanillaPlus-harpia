/*
 * Maple I/O Scheduler
 * Based on Zen and SIO I/O schedulers.
 *
 * Copyright (C) 2016 Joe Maples <joe@frap129.org>
 *
 * Maple uses a first-come-first-served style algorithm with separated
 * read/write queues to prevent write starvation and tuneable expire times.
 */
#include <linux/blkdev.h>
#include <linux/elevator.h>
#include <linux/bio.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/slab.h>

enum { MAPLE_ASYNC, MAPLE_SYNC };

static const int sync_read_expire = HZ / 5;     /* 200 ms */
static const int sync_write_expire = HZ / 2;    /* 500 ms */
static const int async_read_expire = 2 * HZ;    /* 2000 ms */
static const int async_write_expire = 5 * HZ;   /* 5000 ms */
static const int fifo_batch = 16;
static const int writes_starved = 4;

struct maple_data {
	struct list_head fifo_list[2][2];
	unsigned int batching;
	unsigned int starved;
	int fifo_expire[2][2];
	int fifo_batch;
	int writes_starved;
};

static inline struct list_head *
maple_fifo_list(struct maple_data *mdata, int sync, int dir)
{
	return &mdata->fifo_list[sync][dir];
}

static void
maple_merged_requests(struct request_queue *q, struct request *rq,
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

static void
maple_add_request(struct request_queue *q, struct request *rq)
{
	struct maple_data *mdata = q->elevator->elevator_data;
	const int sync = rq_is_sync(rq);
	const int dir = rq_data_dir(rq);

	rq_set_fifo_time(rq, jiffies + mdata->fifo_expire[sync][dir]);
	list_add_tail(&rq->queuelist, maple_fifo_list(mdata, sync, dir));
}

static struct request *
maple_expired_request(struct maple_data *mdata, int sync, int dir)
{
	struct list_head *list = maple_fifo_list(mdata, sync, dir);
	struct request *rq;

	if (list_empty(list))
		return NULL;

	rq = rq_entry_fifo(list->next);
	if (time_after_eq(jiffies, rq_fifo_time(rq)))
		return rq;

	return NULL;
}

static struct request *
maple_choose_request(struct maple_data *mdata)
{
	struct request *rq;
	bool starved = mdata->starved >= mdata->writes_starved;

	if (!starved) {
		rq = maple_expired_request(mdata, MAPLE_SYNC, READ);
		if (rq)
			return rq;
		rq = maple_expired_request(mdata, MAPLE_ASYNC, READ);
		if (rq)
			return rq;
	}

	rq = maple_expired_request(mdata, MAPLE_SYNC, WRITE);
	if (rq)
		return rq;
	rq = maple_expired_request(mdata, MAPLE_ASYNC, WRITE);
	if (rq)
		return rq;

	if (!starved) {
		if (!list_empty(maple_fifo_list(mdata, MAPLE_SYNC, READ)))
			return rq_entry_fifo(maple_fifo_list(mdata, MAPLE_SYNC, READ)->next);
		if (!list_empty(maple_fifo_list(mdata, MAPLE_ASYNC, READ)))
			return rq_entry_fifo(maple_fifo_list(mdata, MAPLE_ASYNC, READ)->next);
	}

	if (!list_empty(maple_fifo_list(mdata, MAPLE_SYNC, WRITE)))
		return rq_entry_fifo(maple_fifo_list(mdata, MAPLE_SYNC, WRITE)->next);
	if (!list_empty(maple_fifo_list(mdata, MAPLE_ASYNC, WRITE)))
		return rq_entry_fifo(maple_fifo_list(mdata, MAPLE_ASYNC, WRITE)->next);

	if (!list_empty(maple_fifo_list(mdata, MAPLE_SYNC, READ)))
		return rq_entry_fifo(maple_fifo_list(mdata, MAPLE_SYNC, READ)->next);
	if (!list_empty(maple_fifo_list(mdata, MAPLE_ASYNC, READ)))
		return rq_entry_fifo(maple_fifo_list(mdata, MAPLE_ASYNC, READ)->next);

	return NULL;
}

static int
maple_dispatch_requests(struct request_queue *q, int force)
{
	struct maple_data *mdata = q->elevator->elevator_data;
	struct request *rq;

	if (mdata->batching >= mdata->fifo_batch)
		mdata->batching = 0;

	rq = maple_choose_request(mdata);
	if (!rq)
		return 0;

	if (rq_data_dir(rq) == WRITE)
		mdata->starved = 0;
	else
		mdata->starved++;

	list_del_init(&rq->queuelist);
	mdata->batching++;
	elv_dispatch_sort(q, rq);
	return 1;
}

static int maple_init_queue(struct request_queue *q, struct elevator_type *e)
{
	struct maple_data *priv;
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

	INIT_LIST_HEAD(&priv->fifo_list[MAPLE_SYNC][READ]);
	INIT_LIST_HEAD(&priv->fifo_list[MAPLE_SYNC][WRITE]);
	INIT_LIST_HEAD(&priv->fifo_list[MAPLE_ASYNC][READ]);
	INIT_LIST_HEAD(&priv->fifo_list[MAPLE_ASYNC][WRITE]);

	priv->batching = 0;
	priv->starved = 0;
	priv->fifo_expire[MAPLE_SYNC][READ] = sync_read_expire;
	priv->fifo_expire[MAPLE_SYNC][WRITE] = sync_write_expire;
	priv->fifo_expire[MAPLE_ASYNC][READ] = async_read_expire;
	priv->fifo_expire[MAPLE_ASYNC][WRITE] = async_write_expire;
	priv->fifo_batch = fifo_batch;
	priv->writes_starved = writes_starved;

	spin_lock_irq(q->queue_lock);
	q->elevator = eq;
	spin_unlock_irq(q->queue_lock);
	return 0;
}

static void maple_exit_queue(struct elevator_queue *e)
{
	struct maple_data *mdata = e->elevator_data;

	BUG_ON(!list_empty(&mdata->fifo_list[MAPLE_SYNC][READ]));
	BUG_ON(!list_empty(&mdata->fifo_list[MAPLE_SYNC][WRITE]));
	BUG_ON(!list_empty(&mdata->fifo_list[MAPLE_ASYNC][READ]));
	BUG_ON(!list_empty(&mdata->fifo_list[MAPLE_ASYNC][WRITE]));
	kfree(mdata);
}

#define SHOW_FUNCTION(__FUNC, __VAR, __CONV) \
static ssize_t __FUNC(struct elevator_queue *e, char *page) \
{ \
	struct maple_data *mdata = e->elevator_data; \
	int __data = __VAR; \
	if (__CONV) \
		__data = jiffies_to_msecs(__data); \
	return sprintf(page, "%d\n", __data); \
}
SHOW_FUNCTION(maple_sync_read_expire_show, mdata->fifo_expire[MAPLE_SYNC][READ], 1);
SHOW_FUNCTION(maple_sync_write_expire_show, mdata->fifo_expire[MAPLE_SYNC][WRITE], 1);
SHOW_FUNCTION(maple_async_read_expire_show, mdata->fifo_expire[MAPLE_ASYNC][READ], 1);
SHOW_FUNCTION(maple_async_write_expire_show, mdata->fifo_expire[MAPLE_ASYNC][WRITE], 1);
SHOW_FUNCTION(maple_fifo_batch_show, mdata->fifo_batch, 0);
SHOW_FUNCTION(maple_writes_starved_show, mdata->writes_starved, 0);
#undef SHOW_FUNCTION

#define STORE_FUNCTION(__FUNC, __PTR, MIN, MAX, __CONV) \
static ssize_t __FUNC(struct elevator_queue *e, const char *page, size_t count) \
{ \
	struct maple_data *mdata = e->elevator_data; \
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
STORE_FUNCTION(maple_sync_read_expire_store, &mdata->fifo_expire[MAPLE_SYNC][READ], 0, INT_MAX, 1);
STORE_FUNCTION(maple_sync_write_expire_store, &mdata->fifo_expire[MAPLE_SYNC][WRITE], 0, INT_MAX, 1);
STORE_FUNCTION(maple_async_read_expire_store, &mdata->fifo_expire[MAPLE_ASYNC][READ], 0, INT_MAX, 1);
STORE_FUNCTION(maple_async_write_expire_store, &mdata->fifo_expire[MAPLE_ASYNC][WRITE], 0, INT_MAX, 1);
STORE_FUNCTION(maple_fifo_batch_store, &mdata->fifo_batch, 1, INT_MAX, 0);
STORE_FUNCTION(maple_writes_starved_store, &mdata->writes_starved, 1, INT_MAX, 0);
#undef STORE_FUNCTION

#define MAPLE_ATTR(name) \
	__ATTR(name, S_IRUGO | S_IWUSR, maple_##name##_show, maple_##name##_store)

static struct elv_fs_entry maple_attrs[] = {
	MAPLE_ATTR(sync_read_expire),
	MAPLE_ATTR(sync_write_expire),
	MAPLE_ATTR(async_read_expire),
	MAPLE_ATTR(async_write_expire),
	MAPLE_ATTR(fifo_batch),
	MAPLE_ATTR(writes_starved),
	__ATTR_NULL
};

static struct elevator_type iosched_maple = {
	.ops = {
		.elevator_merge_req_fn		= maple_merged_requests,
		.elevator_dispatch_fn		= maple_dispatch_requests,
		.elevator_add_req_fn		= maple_add_request,
		.elevator_init_fn		= maple_init_queue,
		.elevator_exit_fn		= maple_exit_queue,
	},
	.elevator_attrs = maple_attrs,
	.elevator_name = "maple",
	.elevator_owner = THIS_MODULE,
};

static int __init maple_init(void)
{
	return elv_register(&iosched_maple);
}

static void __exit maple_exit(void)
{
	elv_unregister(&iosched_maple);
}

module_init(maple_init);
module_exit(maple_exit);

MODULE_AUTHOR("Joe Maples");
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Maple IO scheduler");
