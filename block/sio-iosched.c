/*
 * Simple I/O scheduler (SIO)
 * Based on Noop, Deadline and VR I/O schedulers.
 *
 * Copyright (C) 2012 Miguel Boton <mboton@gmail.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include <linux/blkdev.h>
#include <linux/elevator.h>
#include <linux/bio.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/slab.h>

enum { ASYNC, SYNC };

static const int sync_read_expire = HZ / 2;
static const int sync_write_expire = 2 * HZ;
static const int async_read_expire = 4 * HZ;
static const int async_write_expire = 16 * HZ;
static const int fifo_batch = 1;

struct sio_data {
	struct list_head fifo_list[2][2];
	unsigned int batched;
	int fifo_expire[2][2];
	int fifo_batch;
};

static inline struct list_head *
sio_fifo_list(struct sio_data *sd, int sync, int dir)
{
	return &sd->fifo_list[sync][dir];
}

static void
sio_merged_requests(struct request_queue *q, struct request *rq,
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
sio_add_request(struct request_queue *q, struct request *rq)
{
	struct sio_data *sd = q->elevator->elevator_data;
	const int sync = rq_is_sync(rq);
	const int dir = rq_data_dir(rq);

	rq_set_fifo_time(rq, jiffies + sd->fifo_expire[sync][dir]);
	list_add_tail(&rq->queuelist, sio_fifo_list(sd, sync, dir));
}

static struct request *
sio_expired_request(struct sio_data *sd, int sync, int dir)
{
	struct list_head *list = sio_fifo_list(sd, sync, dir);
	struct request *rq;

	if (list_empty(list))
		return NULL;

	rq = rq_entry_fifo(list->next);
	if (time_after_eq(jiffies, rq_fifo_time(rq)))
		return rq;

	return NULL;
}

static struct request *
sio_choose_expired_request(struct sio_data *sd)
{
	struct request *rq;

	rq = sio_expired_request(sd, SYNC, READ);
	if (rq)
		return rq;
	rq = sio_expired_request(sd, SYNC, WRITE);
	if (rq)
		return rq;
	rq = sio_expired_request(sd, ASYNC, READ);
	if (rq)
		return rq;
	return sio_expired_request(sd, ASYNC, WRITE);
}

static struct request *
sio_choose_request(struct sio_data *sd)
{
	if (!list_empty(sio_fifo_list(sd, SYNC, READ)))
		return rq_entry_fifo(sio_fifo_list(sd, SYNC, READ)->next);
	if (!list_empty(sio_fifo_list(sd, SYNC, WRITE)))
		return rq_entry_fifo(sio_fifo_list(sd, SYNC, WRITE)->next);
	if (!list_empty(sio_fifo_list(sd, ASYNC, READ)))
		return rq_entry_fifo(sio_fifo_list(sd, ASYNC, READ)->next);
	if (!list_empty(sio_fifo_list(sd, ASYNC, WRITE)))
		return rq_entry_fifo(sio_fifo_list(sd, ASYNC, WRITE)->next);
	return NULL;
}

static int
sio_dispatch_requests(struct request_queue *q, int force)
{
	struct sio_data *sd = q->elevator->elevator_data;
	struct request *rq = NULL;

	if (sd->batched >= sd->fifo_batch) {
		sd->batched = 0;
		rq = sio_choose_expired_request(sd);
	}
	if (!rq) {
		rq = sio_choose_request(sd);
		if (!rq)
			return 0;
	}

	list_del_init(&rq->queuelist);
	sd->batched++;
	elv_dispatch_sort(q, rq);
	return 1;
}

static int sio_init_queue(struct request_queue *q, struct elevator_type *e)
{
	struct sio_data *priv;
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

	INIT_LIST_HEAD(&priv->fifo_list[SYNC][READ]);
	INIT_LIST_HEAD(&priv->fifo_list[SYNC][WRITE]);
	INIT_LIST_HEAD(&priv->fifo_list[ASYNC][READ]);
	INIT_LIST_HEAD(&priv->fifo_list[ASYNC][WRITE]);

	priv->batched = 0;
	priv->fifo_expire[SYNC][READ] = sync_read_expire;
	priv->fifo_expire[SYNC][WRITE] = sync_write_expire;
	priv->fifo_expire[ASYNC][READ] = async_read_expire;
	priv->fifo_expire[ASYNC][WRITE] = async_write_expire;
	priv->fifo_batch = fifo_batch;

	spin_lock_irq(q->queue_lock);
	q->elevator = eq;
	spin_unlock_irq(q->queue_lock);
	return 0;
}

static void sio_exit_queue(struct elevator_queue *e)
{
	struct sio_data *sd = e->elevator_data;

	BUG_ON(!list_empty(&sd->fifo_list[SYNC][READ]));
	BUG_ON(!list_empty(&sd->fifo_list[SYNC][WRITE]));
	BUG_ON(!list_empty(&sd->fifo_list[ASYNC][READ]));
	BUG_ON(!list_empty(&sd->fifo_list[ASYNC][WRITE]));
	kfree(sd);
}

#define SHOW_FUNCTION(__FUNC, __VAR, __CONV) \
static ssize_t __FUNC(struct elevator_queue *e, char *page) \
{ \
	struct sio_data *sd = e->elevator_data; \
	int __data = __VAR; \
	if (__CONV) \
		__data = jiffies_to_msecs(__data); \
	return sprintf(page, "%d\n", __data); \
}
SHOW_FUNCTION(sio_sync_read_expire_show, sd->fifo_expire[SYNC][READ], 1);
SHOW_FUNCTION(sio_sync_write_expire_show, sd->fifo_expire[SYNC][WRITE], 1);
SHOW_FUNCTION(sio_async_read_expire_show, sd->fifo_expire[ASYNC][READ], 1);
SHOW_FUNCTION(sio_async_write_expire_show, sd->fifo_expire[ASYNC][WRITE], 1);
SHOW_FUNCTION(sio_fifo_batch_show, sd->fifo_batch, 0);
#undef SHOW_FUNCTION

#define STORE_FUNCTION(__FUNC, __PTR, MIN, MAX, __CONV) \
static ssize_t __FUNC(struct elevator_queue *e, const char *page, size_t count) \
{ \
	struct sio_data *sd = e->elevator_data; \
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
STORE_FUNCTION(sio_sync_read_expire_store, &sd->fifo_expire[SYNC][READ], 0, INT_MAX, 1);
STORE_FUNCTION(sio_sync_write_expire_store, &sd->fifo_expire[SYNC][WRITE], 0, INT_MAX, 1);
STORE_FUNCTION(sio_async_read_expire_store, &sd->fifo_expire[ASYNC][READ], 0, INT_MAX, 1);
STORE_FUNCTION(sio_async_write_expire_store, &sd->fifo_expire[ASYNC][WRITE], 0, INT_MAX, 1);
STORE_FUNCTION(sio_fifo_batch_store, &sd->fifo_batch, 1, INT_MAX, 0);
#undef STORE_FUNCTION

#define DD_ATTR(name) \
	__ATTR(name, S_IRUGO | S_IWUSR, sio_##name##_show, sio_##name##_store)

static struct elv_fs_entry sio_attrs[] = {
	DD_ATTR(sync_read_expire),
	DD_ATTR(sync_write_expire),
	DD_ATTR(async_read_expire),
	DD_ATTR(async_write_expire),
	DD_ATTR(fifo_batch),
	__ATTR_NULL
};

static struct elevator_type iosched_sio = {
	.ops = {
		.elevator_merge_req_fn		= sio_merged_requests,
		.elevator_dispatch_fn		= sio_dispatch_requests,
		.elevator_add_req_fn		= sio_add_request,
		.elevator_init_fn		= sio_init_queue,
		.elevator_exit_fn		= sio_exit_queue,
	},
	.elevator_attrs = sio_attrs,
	.elevator_name = "sio",
	.elevator_owner = THIS_MODULE,
};

static int __init sio_init(void)
{
	return elv_register(&iosched_sio);
}

static void __exit sio_exit(void)
{
	elv_unregister(&iosched_sio);
}

module_init(sio_init);
module_exit(sio_exit);

MODULE_AUTHOR("Miguel Boton");
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Simple IO scheduler");
