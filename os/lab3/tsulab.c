#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/timekeeping.h>
#include <linux/uaccess.h>
#include <linux/version.h>

#define PROC_FILENAME "tsulab"

static struct proc_dir_entry *proc_file;

static ssize_t procfile_read(struct file *file, char __user *buffer,
                            size_t buffer_length, loff_t *offset)
{
    char message[64];
    int msg_len;
    size_t position;
    size_t bytes_left;
    size_t bytes_to_copy;

    (void)file;

    msg_len = scnprintf(message, sizeof(message),
                        "System uptime: %lld seconds\n",
                        (long long)ktime_get_boottime_seconds());

    if (*offset < 0)
        return -EINVAL;

    if (*offset >= (loff_t)msg_len)
        return 0;

    position = (size_t)*offset;
    bytes_left = (size_t)msg_len - position;
    bytes_to_copy = min(buffer_length, bytes_left);

    if (copy_to_user(buffer, message + position, bytes_to_copy) != 0)
        return -EFAULT;

    *offset += bytes_to_copy;
    return bytes_to_copy;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
static const struct proc_ops proc_file_ops = {
    .proc_read = procfile_read,
};
#else
static const struct file_operations proc_file_ops = {
    .read = procfile_read,
};
#endif

static int __init tsulab_init(void)
{
    proc_file = proc_create(PROC_FILENAME, 0444, NULL, &proc_file_ops);
    if (!proc_file) {
        pr_err("Failed to create /proc/%s\n", PROC_FILENAME);
        return -ENOMEM;
    }

    pr_info("Welcome to the Tomsk State University\n");
    return 0;
}

static void __exit tsulab_exit(void)
{
    proc_remove(proc_file);
    pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Karina Grigoryeva");
MODULE_DESCRIPTION("TSU OS Lab 3 Kernel Module");
