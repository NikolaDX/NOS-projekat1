#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define HELLO_IOC_MAGIC 'h'
#define HELLO_WORLD _IO(HELLO_IOC_MAGIC, 0)

int main()
{
	const char *dev_path = "/dev/hello_world_misc";
	int fd = open(dev_path, O_RDWR);
	if (fd < 0) {
		perror("open failed");
		return 1;
	}

	int ret = ioctl(fd, HELLO_WORLD);
	if (ret < 0) {
		perror("ioctl HELLO_WORLD failed");
		close(fd);
		return 1;
	}

	printf("ioctl HELLO_WORLD returned: %d\n", ret);
	close(fd);
	return 0;
}
