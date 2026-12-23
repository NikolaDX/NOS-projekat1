#include <linux/module.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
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

static long mt_ioctl(struct file *f, unsigned int cmd, unsigned long arg)
{
	struct mt_request req;
	struct mt_thread_info *kbuf = NULL;
	void __user *uarg = (void __user *)arg;
	u32 total = 0;
	long n;

	if (cmd != MT_IOC_GET_THREADS)
		return -ENOTTY;
	if (copy_from_user(&req, uarg, sizeof(req)))
		return -EFAULT;

	if (req.pid <= 0 || req.capacity > MT_MAX_THREADS)
		return -EINVAL;
	if (req.capacity && !req.buf)
		return -EFAULT;

	if (req.capacity) {
		kbuf = kvcalloc(req.capacity, sizeof(*kbuf), GFP_KERNEL);
		if (!kbuf)
			return -ENOMEM;
	}

	n = mt_collect(req.pid, kbuf, req.capacity, &total);
	if (n < 0)
		goto out;

	if (n && copy_to_user(u64_to_user_ptr(req.buf), kbuf, n * sizeof(*kbuf))) {
		n = -EFAULT;
		goto out;
	}

	req.count = n;
	req.total = total;
	n = copy_to_user(uarg, &req, sizeof(req)) ? -EFAULT : 0;
out:
	kvfree(kbuf);
	return n;
}

static const struct file_operations mt_fops = {
	.owner		= THIS_MODULE,
	.unlocked_ioctl = mt_ioctl,
	.compat_ioctl	= compat_ptr_ioctl,
};

static struct miscdevice mt_dev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name  = "my_threads",
	.fops  = &mt_fops,
	.mode  = 0666,
};

static int __init my_threads_mod_init(void) { return misc_register(&mt_dev); }
static void __exit my_threads_mod_exit(void) { misc_deregister(&mt_dev); }

module_init(my_threads_mod_init);
module_exit(my_threads_mod_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Nikola");
MODULE_DESCRIPTION("Misc character device with MY_THREADS ioctl");
