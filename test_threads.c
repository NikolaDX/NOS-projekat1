#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <sys/types.h>

#include "zen-kernel/include/uapi/linux/my_threads.h"

#define __my_threads 474

#define DEVICE_PATH	"/dev/my_threads"
#define INITIAL_CAPACITY 64

static void usage(const char *prog)
{
	fprintf(stderr,
			"Upotreba: %s --syscall PID\n"
			"	   %s --module  PID\n",
			prog, prog);
	exit(EXIT_FAILURE);
}

static long fetch_syscall(pid_t pid, struct mt_thread_info *buf,
		unsigned int cap, unsigned int *total)
{
	long r = syscall(__my_threads, pid, buf, cap);

	if (r < 0)
		return -errno;

	*total = (unsigned int)r;
	return (unsigned long)r < cap ? r : (long)cap;
}

static long fetch_module(pid_t pid, struct mt_thread_info *buf,
		unsigned int cap, unsigned int *total)
{
	struct mt_request req;
	int fd, err;

	memset(&req, 0, sizeof(req));
	req.pid		= pid;
	req.capacity	= cap;
	req.buf		= (__u64)(uintptr_t)buf;

	fd = open(DEVICE_PATH, O_RDONLY);
	if (fd < 0)
		return -errno;

	if (ioctl(fd, MT_IOC_GET_THREADS, &req) < 0) {
		err = errno;
		close(fd);
		return -err;
	}

	close(fd);

	*total = req.total;
	return req.count;
}

static int cmp_tid(const void *a, const void *b)
{
	const struct mt_thread_info *x = a;
	const struct mt_thread_info *y = b;

	return (x->tid > y->tid) - (x->tid < y->tid);
}

static const char *policy_name(unsigned int p)
{
	switch (p) {
	case 0:		return "OTHER";
	case 1: 	return "FIFO";
	case 2: 	return "RR";
	case 3: 	return "BATCH";
	case 5: 	return "IDLE";
	case 6: 	return "DEADLINE";
	case 7: 	return "EXT";
	default:	return "?";
	}
}

static const char *state_desc(char s)
{
	switch (s) {
	case 'R':	return "running";
	case 'S':	return "sleeping";
	case 'D':	return "disk sleep";
	case 'T':	return "stopped";
	case 't':	return "tracing stop";
	case 'Z':	return "zombie";
	case 'X':	return "dead";
	case 'P':	return "parked";
	case 'I':	return "idle";
	default:	return "unknown";
	}
}

static void cpulist(const __u8 *mask, char *out, size_t len)
{
	int start = -1;
	size_t pos = 0;
	int w;

	out[0] = '\0';

	for (int i = 0; i <= MT_MAX_CPUS; i++) {
		int set = i < MT_MAX_CPUS && ((mask[i / 8] >> (i % 8)) & 1);

		if (set && start < 0)
			start = i;

		if (!set && start >= 0) {
			if (i - 1 > start)
				w = snprintf(out + pos, len - pos, "%s%d-%d",
						pos ? "," : "", start, i - 1);
			else
				w = snprintf(out + pos, len - pos, "%s%d",
						pos ? "," : "", start);

			if (w < 0 || (size_t)w >= len - pos) {
				if (len >= 4)
					strcpy(out + len - 4, "...");
				return;
			}
			pos += w;
			start = -1;
		}
	}

	if (pos == 0)
		snprintf(out, len, "-");
}

static void print_table(const struct mt_thread_info *buf, long n)
{
	char aff[256];

	printf("%-7s %-7s %-16s %-2s %4s %4s %-8s %3s %-12s %10s %10s %10s %10s\n",
	       "TID", "TGID", "NAME", "S", "PRIO", "NICE", "POLICY", "CPU",
	       "AFFINITY", "USER[s]", "SYS[s]", "VCSW", "IVCSW");

	for (long i = 0; i < n; i++) {
		const struct mt_thread_info *t = &buf[i];

		cpulist(t->cpus_allowed, aff, sizeof(aff));

		printf("%-7d %-7d %-16.16s %-2c %4d %4d %-8s %3d %-12s %10.3f %10.3f %10llu %10llu\n",
		       t->tid, t->tgid, t->comm, t->state,
		       t->prio, t->nice, policy_name(t->policy), t->cpu, aff,
		       (double)t->utime_ns / 1e9, (double)t->stime_ns / 1e9,
		       (unsigned long long)t->nvcsw,
		       (unsigned long long)t->nivcsw);
	}
}

static void print_summary(const struct mt_thread_info *buf, long n)
{
	unsigned int state_cnt[256] = { 0 };
	unsigned long long tot_cpu = 0, tot_v = 0, tot_iv = 0;
	unsigned long long max_cpu = 0, max_cs = 0;
	int tid_max_cpu = -1, tid_max_cs = -1;

	for (long i = 0; i < n; i++) {
		const struct mt_thread_info *t = &buf[i];
		unsigned long long cpu = t->utime_ns + t->stime_ns;
		unsigned long long cs = t->nvcsw + t->nivcsw;

		state_cnt[(unsigned char)t->state]++;
		tot_cpu += cpu;
		tot_v += t->nvcsw;
		tot_iv += t->nivcsw;

		if (tid_max_cpu < 0 || cpu > max_cpu) {
			max_cpu = cpu;
			tid_max_cpu = t->tid;
		}

		if (tid_max_cs < 0 || cs > max_cs) {
			max_cs = cs;
			tid_max_cs = t->tid;
		}
	}

	printf("\n===== Zbirna statistika =====\n");
	printf("Ukupan broj niti:		%ld\n", n);

	printf("Broj niti po stanju:\n");
	for (int s = 0; s < 256; s++)
		if (state_cnt[s])
			printf(" %c (%-12s)		%u\n",
					s, state_desc((char)s), state_cnt[s]);
	
	printf("Ukupno CPU vreme (user+sys):		%.3f s\n",
		(double)tot_cpu / 1e9);
	printf("Dobrovoljne promene konteksta:		%llu\n", tot_v);
	printf("Nedobrovoljne proomene konteksta:	%llu\n", tot_iv);

	if (n > 0) {
		printf("Nit sa najvise CPU vremena:	TID %d (%.3f s)\n",
				tid_max_cpu, (double)max_cpu / 1e9);
		printf("Nit sa najvise promena konteksta: TID %d (%llu)\n",
				tid_max_cs, max_cs);
	}
}

int main(int argc, char *argv[])
{
	struct mt_thread_info *buf = NULL, *tmp;
	unsigned int cap = INITIAL_CAPACITY, total = 0;
	int use_syscall;
	char *end;
	long val, n;
	pid_t pid;

	if (argc != 3)
		usage(argv[0]);

	if (strcmp(argv[1], "--syscall") == 0)
		use_syscall = 1;
	else if (strcmp(argv[1], "--module") == 0)
		use_syscall = 0;
	else
		usage(argv[0]);

	errno = 0;
	val = strtol(argv[2], &end, 10);
	if (errno || *end != '\0' || end == argv[2] || val <= 0 || val > INT_MAX) {
		fprintf(stderr, "my_threads: neispravan PID '%s'\n", argv[2]);
		return EXIT_FAILURE;
	}
	pid = (pid_t)val;

	for (;;) {
		tmp = realloc(buf, (size_t)cap * sizeof(*buf));
		if (!tmp) {
			perror("my_threads: realloc");
			free(buf);
			return EXIT_FAILURE;
		}
		buf = tmp;
		
		n = use_syscall ? fetch_syscall(pid, buf, cap, &total)
			: fetch_module(pid, buf, cap, &total);

		if (n < 0) {
			fprintf(stderr, "my_threads (%s): %s\n",
				use_syscall ? "syscall" : "module",
				strerror((int)-n));
			free(buf);
			return EXIT_FAILURE;
		}

		if (total <= cap)
			break;

		if (total > MT_MAX_THREADS) {
			fprintf(stderr, "my_threads: previse niti (%u)\n", total);
			free(buf);
			return EXIT_FAILURE;
		}

		cap = total + 16;
		if (cap > MT_MAX_THREADS)
			cap = MT_MAX_THREADS;
	}

	qsort(buf, (size_t)n, sizeof(*buf), cmp_tid);

	printf("Proces PID %d, nacin: %s\n\n", pid,
		use_syscall ? "sistemski poziv" : "kernel modul (ioctl)");
	print_table(buf, n);
	print_summary(buf, n);

	free(buf);
	return EXIT_SUCCESS;
}
