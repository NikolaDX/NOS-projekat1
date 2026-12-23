#include <linux/syscalls.h>
#include <linux/sched.h>
#include <linux/sched/signal.h>
#include <linux/sched/task.h>
#include <linux/pid.h>
#include <linux/cred.h>
#include <linux/capability.h>
#include <linux/cpumask.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/mm.h>
#include <uapi/linux/my_threads.h>

static void mt_fill(struct task_struct *t, struct mt_thread_info *ti)
{
	int c;

	memset(ti, 0, sizeof(*ti));

	ti->tid		= task_pid_vnr(t);
	ti->tgid	= task_tgid_vnr(t);
	get_task_comm(ti->comm, t);
	ti->state	= task_state_to_char(t);
	ti->prio	= t->prio;
	ti->nice	= task_nice(t);
	ti->policy 	= t->policy;
	ti->rt_priority	= t->rt_priority;
	ti->cpu		= task_cpu(t);

	ti->nr_cpus_allowed = t->nr_cpus_allowed;
	for_each_cpu(c, t->cpus_ptr)
		if (c < MT_MAX_CPUS)
			ti->cpus_allowed[c / 8] |= 1U << (c % 8);

	ti->utime_ns	= t->utime;
	ti->stime_ns	= t->stime;
	ti->sum_exec_ns = t->se.sum_exec_runtime;
	ti->nvcsw	= t->nvcsw;
	ti->nivcsw	= t->nivcsw;
}

static bool mt_may_access(struct task_struct *task)
{
	const struct cred *tcred;
	bool ok;

	if (capable(CAP_SYS_PTRACE))
		return true;

	rcu_read_lock();
	tcred = __task_cred(task);
	ok = uid_eq(current_euid(), tcred->uid);
	rcu_read_unlock();
	return ok;
}

static long mt_collect(pid_t pid, struct mt_thread_info *kbuf, u32 cap, u32 *total)
{
	struct pid *ps;
	struct task_struct *task, *t;
	u32 n = 0, cnt = 0;
	long ret;

	ps = find_get_pid(pid);
	if (!ps)
		return -ESRCH;
	task = get_pid_task(ps, PIDTYPE_PID);
	put_pid(ps);
	if (!task)
		return -ESRCH;
	
	if (!mt_may_access(task)) {
		ret = -EPERM;
		goto out;
	}

	rcu_read_lock();
	for_each_thread(task, t) {
		if (n < cap)
			mt_fill(t,  &kbuf[n++]);
		cnt++;
	}
	rcu_read_unlock();

	*total = cnt;
	ret = n;

out:
	put_task_struct(task);
	return ret;
}

SYSCALL_DEFINE3(my_threads, pid_t, pid, struct mt_thread_info __user *, ubuf, unsigned int, capacity)
{
	struct mt_thread_info *kbuf = NULL;
	u32 total = 0;
	long n;

	if (pid <= 0)
		return -EINVAL;
	if (capacity > MT_MAX_THREADS)
		return -EINVAL;
	if (capacity && !ubuf)
		return -EFAULT;

	if (capacity) {
		kbuf = kvcalloc(capacity, sizeof(*kbuf), GFP_KERNEL);
		if (!kbuf)
			return -ENOMEM;
	}

	n = mt_collect(pid, kbuf, capacity, &total);
	if (n < 0)
		goto out;

	if (n && copy_to_user(ubuf, kbuf, n * sizeof(*kbuf))) {
		n = -EFAULT;
		goto out;
	}
	n = total;
out:
	kvfree(kbuf);
	return n;
}
