#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/syscall.h>

#ifndef __hello_world
#define __hello_world 473
#endif

int main()
{
	long ret = syscall(__hello_world);

	if (ret == -1) {
		perror("syscall hello_world failed");
		return 1;
	}

	printf("%ld\n", ret);
	return 0;
}
