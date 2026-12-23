#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>

#define MAX_THREADS 6

static void *cpu_worker(void *arg)
{
	volatile unsigned long x = 0;

	printf("[%-10s] TID=%d\n", (const char*)arg, gettid());
	
	for (;;)
		x++;

	return NULL;
}

static void *sleeper(void *arg)
{
	printf("[%-10s] TID=%d\n", (const char *)arg, gettid());
	for (;;)
		usleep(10000);
	return NULL;
}

static void *nice_worker(void *arg)
{
	if (setpriority(PRIO_PROCESS, gettid(), 10) != 0)
		perror("setpriority");
	return cpu_worker(arg);
}

static void *idle_worker(void *arg)
{
	struct sched_param sp = { .sched_priority = 0 };
	int ret = pthread_setschedparam(pthread_self(), SCHED_IDLE, &sp);

	if (ret != 0)
		fprintf(stderr, "pthread_setschedparam: %s\n", strerror(ret));
	return cpu_worker(arg);
}

static void *short_lived(void *arg)
{
	(void)arg;
	usleep(50000);
	return NULL;
}

static void *churn(void *arg)
{
	pthread_t t;
	int ret;

	printf("[%-10s] TID=%d\n", (const char *)arg, gettid());
	for (;;) {
		ret = pthread_create(&t, NULL, short_lived, NULL);
		if (ret == 0)
			pthread_detach(t);
		usleep(20000);
	}
	return NULL;
}

static void start_thread(pthread_t *th, const pthread_attr_t *attr,
		void *(*fn)(void *), const char *name)
{
	int ret = pthread_create(th, attr, fn, (void *)name);

	if (ret != 0) {
		fprintf(stderr, "pthread_create(%s): %s\n", name, strerror(ret));
		exit(EXIT_FAILURE);
	}

	ret = pthread_setname_np(*th, name);
	if (ret != 0)
		fprintf(stderr, "pthread_setname_np(%s); %s\n", name, strerror(ret));
}

int main(int argc, char* argv[])
{
	pthread_t th[MAX_THREADS];
	pthread_attr_t pin0;
	cpu_set_t set;
	int nthreads = 0, with_churn = 0, ret;

	if (argc == 2 && strcmp(argv[1], "--churn") == 0)
		with_churn = 1;
	else if (argc != 1) {
		fprintf(stderr, "Upotreba %s [--churn]\n", argv[0]);
		return EXIT_FAILURE;	
	}

	CPU_ZERO(&set);
	CPU_SET(0, &set);
	pthread_attr_init(&pin0);
	ret = pthread_attr_setaffinity_np(&pin0, sizeof(set), &set);
	if (ret != 0) {
		fprintf(stderr, "pthread_attr_setaffinity_np: %s\n", strerror(ret));
		return EXIT_FAILURE;
	}

	printf("PID: %d\n", getpid());
	fflush(stdout);

	start_thread(&th[nthreads++], &pin0, cpu_worker, "mt-cpu-a");
	start_thread(&th[nthreads++], &pin0, cpu_worker, "mt-cpu-b");
	start_thread(&th[nthreads++], NULL, sleeper, "mt-sleeper");
	start_thread(&th[nthreads++], NULL, nice_worker, "mt-nice");
	start_thread(&th[nthreads++], NULL, idle_worker, "mt-idle");

	if (with_churn)
		start_thread(&th[nthreads++], NULL, churn, "mt-churn");

	pthread_attr_destroy(&pin0);

	for (int i = 0; i < nthreads; i++)
		pthread_join(th[i], NULL);

	return EXIT_SUCCESS;
}
