#include <linux/kernel.h>
#include <linux/printk.h>
#include <linux/syscalls.h>

SYSCALL_DEFINE0(hello_world)
{
    pr_info("Hello World!\n");
    return 0;
}
