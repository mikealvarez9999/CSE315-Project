# Technical Report: Linux `/proc` Process Inspector Module (Optional Problem A)

## 1. Kernel Space vs. User Space Memory Boundaries

An operating system separates memory and execution into two modes (known as **dual-mode operation**):

1. **User Mode (User Space):**
   Normal applications (like `cat`, `gcc`, or a browser) run in user mode with the hardware mode bit set to `1`. Each user process gets its own private virtual address space. A user-mode program cannot directly read or write kernel memory or hardware registers. If it tries to access a kernel memory address, the CPU memory protection hardware blocks it and raises a segmentation fault (`SIGSEGV`).

2. **Kernel Mode (Kernel Space):**
   The OS kernel and Loadable Kernel Modules (LKMs) run in kernel mode with the hardware mode bit set to `0`. Code in kernel space has full access to system hardware and internal OS data structures, such as the linked list of Process Control Blocks (`struct task_struct` in Linux). Because there is no hardware barrier protecting the kernel from itself, a bug like dereferencing a `NULL` or freed pointer in kernel mode can crash the whole OS (kernel panic).

3. **How Data Crosses the Boundary Safely (`/proc` and `seq_file`):**
   Because a user program cannot directly read `task_struct` from kernel memory, Linux provides the `/proc` virtual filesystem. When a user runs `cat /proc/os_stats`, the program makes standard `open()`, `read()`, and `close()` **system calls**, which trap into kernel mode. Inside the kernel, our `os_stats_show()` function uses the `seq_file` interface (`seq_printf()`) to write formatted text into a kernel buffer, and the kernel safely copies that text across the boundary into the user program's buffer.

---

## 2. How Our Module Works (`proc_inspector.c`)

Our module is a **Loadable Kernel Module (LKM)**, which can be loaded (`insmod`) and unloaded (`rmmod`) dynamically without rebooting or recompiling the kernel.

- **Module Entry & Exit (`proc_inspector_init` / `proc_inspector_exit`):**
  When loaded, `proc_create("os_stats", 0444, NULL, &os_stats_fops)` creates the read-only virtual file `/proc/os_stats`. When unloaded, `remove_proc_entry("os_stats", NULL)` removes it cleanly.

- **Walking the Process List (`for_each_process`):**
  Every process in Linux has a Process Control Block (`struct task_struct`). The macro `for_each_process(task)` loops through all active processes in the system.

- **Counting Process States (Extension Task):**
  Each task stores its current scheduling state in `task->__state` (read safely with `READ_ONCE`):
  - **Running / Ready (`TASK_RUNNING`):** Processes currently executing on a CPU or ready in the run queue waiting for a CPU.
  - **Sleeping / Waiting (`TASK_INTERRUPTIBLE` or `TASK_UNINTERRUPTIBLE`):** Processes blocked waiting for an event, I/O, a timer, or a signal.
  - **Other States:** Stopped, traced, or zombie processes.

- **Counting Total User Virtual Memory Pages (Extension Task):**
  In Linux, `task->mm` points to the process's memory descriptor (`struct mm_struct`), and `task->mm->total_vm` stores the total number of virtual memory pages allocated to that process. Kernel threads have `task->mm == NULL` because they run only in kernel space and do not have their own user virtual address space. Our code skips kernel threads (`if (task->mm)`) and sums `task->mm->total_vm` across all user-space processes.

- **Synchronization (`rcu_read_lock` and `task_lock`):**
  Because processes can be created or terminated on other CPU cores at the same time we are reading `/proc/os_stats`, we use `rcu_read_lock()` while walking the process list and `task_lock(task)` before reading `task->mm`. This prevents a race condition where a process exits and frees its `mm_struct` while we are reading `total_vm`.

---

## 3. Build & Demo Commands

```bash
make                        # Compiles proc_inspector.ko
sudo insmod proc_inspector.ko   # Loads the module into kernel space
cat /proc/os_stats          # Reads live process and VM stats from user space
sudo dmesg | tail -n 10     # Shows printk kernel log messages
sudo rmmod proc_inspector   # Unloads the module cleanly
```
