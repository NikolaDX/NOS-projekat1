#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/ioctl.h>
#include <linux/printk.h>

#define DEVICE_NAME "hello_world_misc"
#define HELLO_IOC_MAGIC 'h'
#define HELLO_WORLD _IO(HELLO_IOC_MAGIC, 0)

static long hello_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	switch (cmd) {
	case HELLO_WORLD:
		pr_info("Hello World!\n");
		return 0;
	default:
		return -ENOTTY;
	}
}

static const struct file_operations hello_fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = hello_ioctl,
};

static struct miscdevice hello_misc_device = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = DEVICE_NAME,
	.fops = &hello_fops,
	.mode = 0666,
};

static int __init hello_misc_init(void)
{
	int ret = misc_register(&hello_misc_device);
	if (ret) {
		pr_err("hello_misc: failed to register misc device (%d)\n", ret);
		return ret;
	}
	return 0;
}

static void __exit hello_misc_exit(void)
{
	misc_deregister(&hello_misc_device);
}

module_init(hello_misc_init);
module_exit(hello_misc_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Nikola");
MODULE_DESCRIPTION("Misc character device with HELLO_WORLD ioctl");
