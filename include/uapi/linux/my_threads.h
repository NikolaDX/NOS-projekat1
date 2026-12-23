#ifndef _UAPI_LINUX_MY_THREADS_H
#define _UAPI_LINUX_MY_THREADS_H

#include <linux/types.h>
#include <linux/ioctl.h>

#define MT_COMM_LEN	16
#define MT_MAX_CPUS	1024
#define MT_CPUMASK_BYTES	(MT_MAX_CPUS / 8)
#define MT_MAX_THREADS	65536

struct mt_thread_info {
	__s32 tid;
	__s32 tgid;
	char comm[MT_COMM_LEN];
	__s32 prio;
	__s32 nice;
	__u32 policy;
	__u32 rt_priority;
	__s32 cpu;
	__u32 nr_cpus_allowed;
	__u64 utime_ns;
	__u64 stime_ns;
	__u64 sum_exec_ns;
	__u64 nvcsw;
	__u64 nivcsw;
	__u8  cpus_allowed[MT_CPUMASK_BYTES];
	char  state;
	__u8  _pad[7];
};

struct mt_request {
	__s32 pid;
	__u32 capacity;
	__u64 buf;
	__u32 count;
	__u32 total;
};

#define MT_IOC_MAGIC	0xE7
#define MT_IOC_GET_THREADS	_IOWR(MT_IOC_MAGIC, 0x01, struct mt_request)

#endif
