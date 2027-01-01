/*
 * drivers/cpufreq/cpufreq_alucard.c
 *
 * Copyright (C) 2013-2014 Alucard24@XDA
 * Adapted for Linux 3.10.108 (MSM8916)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/cpufreq.h>
#include <linux/cpu.h>
#include <linux/jiffies.h>
#include <linux/kernel_stat.h>
#include <linux/mutex.h>
#include <linux/hrtimer.h>
#include <linux/tick.h>
#include <linux/ktime.h>
#include <linux/sched.h>
#include <linux/slab.h>

#define ALUCARD_SAMPLING_RATE		30000
#define ALUCARD_INC_CPU_LOAD		70
#define ALUCARD_DEC_CPU_LOAD		50
#define ALUCARD_FREQ_RESPONSIVENESS	1094400
#define ALUCARD_PUMP_INC_STEP		2
#define ALUCARD_PUMP_DEC_STEP		1

struct alucard_cpu_info {
	cputime64_t prev_cpu_idle;
	cputime64_t prev_cpu_wall;
	struct cpufreq_policy *cur_policy;
	struct delayed_work work;
	unsigned int cpu;
	unsigned int enable:1;
	struct mutex timer_mutex;
};

static DEFINE_PER_CPU(struct alucard_cpu_info, alucard_info);
static unsigned int alucard_enable_count;
static DEFINE_MUTEX(alucard_mutex);

static unsigned int sampling_rate = ALUCARD_SAMPLING_RATE;
static unsigned int inc_cpu_load = ALUCARD_INC_CPU_LOAD;
static unsigned int dec_cpu_load = ALUCARD_DEC_CPU_LOAD;
static unsigned int freq_responsiveness = ALUCARD_FREQ_RESPONSIVENESS;
static unsigned int pump_inc_step = ALUCARD_PUMP_INC_STEP;
static unsigned int pump_dec_step = ALUCARD_PUMP_DEC_STEP;

static void alucard_check_cpu(struct alucard_cpu_info *pcpu)
{
	struct cpufreq_policy *policy = pcpu->cur_policy;
	cputime64_t cur_wall_time, cur_idle_time;
	unsigned int wall_time, idle_time, load;
	struct cpufreq_frequency_table *table;
	unsigned int index = 0, max_idx = 0, target_freq;

	if (!policy || !pcpu->enable)
		return;

	cur_idle_time = get_cpu_idle_time(pcpu->cpu, &cur_wall_time, 1);
	wall_time = (unsigned int)(cur_wall_time - pcpu->prev_cpu_wall);
	idle_time = (unsigned int)(cur_idle_time - pcpu->prev_cpu_idle);
	pcpu->prev_cpu_wall = cur_wall_time;
	pcpu->prev_cpu_idle = cur_idle_time;

	if (!wall_time || wall_time <= idle_time)
		load = 0;
	else
		load = 100 * (wall_time - idle_time) / wall_time;

	table = cpufreq_frequency_get_table(pcpu->cpu);
	if (!table)
		return;

	while (table[max_idx].frequency != CPUFREQ_TABLE_END)
		max_idx++;
	if (max_idx == 0)
		return;
	max_idx--;

	if (cpufreq_frequency_table_target(policy, table, policy->cur,
					   CPUFREQ_RELATION_L, &index))
		return;

	if (load >= inc_cpu_load && policy->cur < policy->max) {
		unsigned int next = min(index + pump_inc_step, max_idx);
		target_freq = table[next].frequency;
		if (target_freq < freq_responsiveness && policy->max >= freq_responsiveness)
			target_freq = freq_responsiveness;
		__cpufreq_driver_target(policy, target_freq, CPUFREQ_RELATION_H);
	} else if (load < dec_cpu_load && policy->cur > policy->min) {
		unsigned int next = (index > pump_dec_step) ? (index - pump_dec_step) : 0;
		target_freq = table[next].frequency;
		__cpufreq_driver_target(policy, target_freq, CPUFREQ_RELATION_L);
	}
}

static void alucard_timer(struct work_struct *work)
{
	struct alucard_cpu_info *pcpu =
		container_of(work, struct alucard_cpu_info, work.work);
	int delay = usecs_to_jiffies(sampling_rate);

	mutex_lock(&pcpu->timer_mutex);
	alucard_check_cpu(pcpu);
	if (pcpu->enable)
		schedule_delayed_work_on(pcpu->cpu, &pcpu->work, delay);
	mutex_unlock(&pcpu->timer_mutex);
}

static int cpufreq_governor_alucard(struct cpufreq_policy *policy,
				    unsigned int event)
{
	unsigned int cpu = policy->cpu;
	struct alucard_cpu_info *pcpu = &per_cpu(alucard_info, cpu);
	int delay = usecs_to_jiffies(sampling_rate);

	switch (event) {
	case CPUFREQ_GOV_START:
		if (!cpu_online(cpu) || !policy->cur)
			return -EINVAL;
		mutex_lock(&alucard_mutex);
		pcpu->cpu = cpu;
		pcpu->cur_policy = policy;
		pcpu->prev_cpu_idle = get_cpu_idle_time(cpu, &pcpu->prev_cpu_wall, 1);
		pcpu->enable = 1;
		INIT_DEFERRABLE_WORK(&pcpu->work, alucard_timer);
		schedule_delayed_work_on(cpu, &pcpu->work, delay);
		alucard_enable_count++;
		mutex_unlock(&alucard_mutex);
		break;

	case CPUFREQ_GOV_STOP:
		mutex_lock(&alucard_mutex);
		pcpu->enable = 0;
		cancel_delayed_work_sync(&pcpu->work);
		pcpu->cur_policy = NULL;
		alucard_enable_count--;
		mutex_unlock(&alucard_mutex);
		break;

	case CPUFREQ_GOV_LIMITS:
		mutex_lock(&pcpu->timer_mutex);
		if (pcpu->cur_policy) {
			if (policy->max < pcpu->cur_policy->cur)
				__cpufreq_driver_target(pcpu->cur_policy,
							policy->max, CPUFREQ_RELATION_H);
			else if (policy->min > pcpu->cur_policy->cur)
				__cpufreq_driver_target(pcpu->cur_policy,
							policy->min, CPUFREQ_RELATION_L);
		}
		mutex_unlock(&pcpu->timer_mutex);
		break;
	}
	return 0;
}

static struct cpufreq_governor cpufreq_gov_alucard = {
	.name		= "alucard",
	.governor	= cpufreq_governor_alucard,
	.owner		= THIS_MODULE,
};

static int __init cpufreq_alucard_init(void)
{
	unsigned int cpu;

	for_each_possible_cpu(cpu)
		mutex_init(&per_cpu(alucard_info, cpu).timer_mutex);

	return cpufreq_register_governor(&cpufreq_gov_alucard);
}

static void __exit cpufreq_alucard_exit(void)
{
	cpufreq_unregister_governor(&cpufreq_gov_alucard);
}

module_init(cpufreq_alucard_init);
module_exit(cpufreq_alucard_exit);

MODULE_AUTHOR("Alucard24@XDA");
MODULE_DESCRIPTION("cpufreq_alucard governor");
MODULE_LICENSE("GPL");
