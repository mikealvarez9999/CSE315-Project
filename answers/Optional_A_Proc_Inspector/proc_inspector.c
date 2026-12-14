#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/sched.h>
#include <linux/sched/signal.h>
#include <linux/sched/task.h>
#include <linux/mm_types.h>
#include <linux/rcupdate.h>
#include <linux/jiffies.h>

#define PROC_NAME "os_stats"

static int os_stats_show(struct seq_file *m, void *v)
{
    struct task_struct *task;
    int process_count = 0;
    int running_count = 0;
    int sleeping_count = 0;
    int other_state_count = 0;
    int user_task_count = 0;
    unsigned long total_vm_pages = 0;

    rcu_read_lock();
    for_each_process(task) {
        unsigned int state = READ_ONCE(task->__state);

        process_count++;

        if (state == TASK_RUNNING) {
            running_count++;
        } else if (state & (TASK_INTERRUPTIBLE | TASK_UNINTERRUPTIBLE)) {
            sleeping_count++;
        } else {
            other_state_count++;
        }

        /*
         * Lock the task before inspecting task->mm so it cannot be freed
         * concurrently during process exit. Kernel threads have mm == NULL.
         */
        task_lock(task);
        if (task->mm) {
            user_task_count++;
            total_vm_pages += task->mm->total_vm;
        }
        task_unlock(task);
    }
    rcu_read_unlock();

    seq_printf(m, "=== CSC413 Kernel Process Inspector ===\n");
    seq_printf(m, "Total Active Processes   : %d\n", process_count);
    seq_printf(m, "  TASK_RUNNING           : %d\n", running_count);
    seq_printf(m, "  Sleeping (Int/Unint)   : %d\n", sleeping_count);
    seq_printf(m, "  Other States           : %d\n", other_state_count);
    seq_printf(m, "User-Space Tasks (mm!=0) : %d\n", user_task_count);
    seq_printf(m, "Total User VM Pages      : %lu (%lu KB)\n",
               total_vm_pages, total_vm_pages * (PAGE_SIZE / 1024));
    seq_printf(m, "Current Caller PID       : %d (%s)\n",
               current->pid, current->comm);
    seq_printf(m, "Kernel Jiffies Uptime    : %lu\n", jiffies);

    pr_info("proc_inspector: /proc/%s queried by PID %d (%s).\n",
            PROC_NAME, current->pid, current->comm);

    return 0;
}

static int os_stats_open(struct inode *inode, struct file *file)
{
    return single_open(file, os_stats_show, NULL);
}

static const struct proc_ops os_stats_fops = {
    .proc_open    = os_stats_open,
    .proc_read    = seq_read,
    .proc_lseek   = seq_lseek,
    .proc_release = single_release,
};

static int __init proc_inspector_init(void)
{
    struct proc_dir_entry *entry;

    entry = proc_create(PROC_NAME, 0444, NULL, &os_stats_fops);
    if (!entry) {
        pr_err("proc_inspector: Failed to create /proc/%s\n", PROC_NAME);
        return -ENOMEM;
    }

    pr_info("proc_inspector: Loaded module into kernel space.\n");
    return 0;
}

static void __exit proc_inspector_exit(void)
{
    remove_proc_entry(PROC_NAME, NULL);
    pr_info("proc_inspector: Unloaded module cleanly.\n");
}

module_init(proc_inspector_init);
module_exit(proc_inspector_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("CSE315 / CSC413 Student");
MODULE_DESCRIPTION("Linux /proc Process Inspector LKM with state and VM page stats");
