#include <stdio.h>
#include <math.h>

#define MAX_TASKS 20
#define MAX_AP 50
#define SERVER_T 10
#define SERVER_C 2

// Periodic task arrays (index num_tasks is reserved for the Polling Server)
int period[MAX_TASKS];
int exec_time[MAX_TASKS];
int rel_deadline[MAX_TASKS];
int rem_time[MAX_TASKS];
int abs_deadline[MAX_TASKS];

// Aperiodic job arrays
int ap_arrival[MAX_AP];
int ap_burst[MAX_AP];
int ap_rem[MAX_AP];

int gcd(int a, int b) {
    while (b != 0) {
        int temp = b;
        b = a % b;
        a = temp;
    }
    return a;
}

int lcm(int a, int b) {
    return (a / gcd(a, b)) * b;
}

// Pick highest-priority ready task (-1 if none)
// mode 1 = RM (shortest period), mode 2 = EDF (earliest absolute deadline)
int pick_task(int total_tasks, int mode) {
    int best = -1;
    for (int i = 0; i < total_tasks; i++) {
        if (rem_time[i] <= 0) continue;

        if (best == -1) {
            best = i;
        } else if (mode == 1) {
            if (period[i] < period[best]) {
                best = i;
            }
        } else {
            if (abs_deadline[i] < abs_deadline[best]) {
                best = i;
            }
        }
    }
    return best;
}

// Find first ready aperiodic job (-1 if queue is empty)
int find_ready_aperiodic(int num_ap, int t) {
    for (int j = 0; j < num_ap; j++) {
        if (ap_arrival[j] <= t && ap_rem[j] > 0) {
            return j;
        }
    }
    return -1;
}

int main(void) {
    int mode, n;
    printf("Select Scheduling Mode (1 = RM, 2 = EDF):\n");
    if (scanf("%d", &mode) != 1 || (mode != 1 && mode != 2)) {
        printf("Invalid mode.\n");
        return 1;
    }

    printf("Enter number of periodic tasks (1-%d):\n", MAX_TASKS - 1);
    if (scanf("%d", &n) != 1 || n < 1 || n >= MAX_TASKS) {
        printf("Invalid number of tasks.\n");
        return 1;
    }

    for (int i = 0; i < n; i++) {
        printf("Task T%d - Enter Execution Time (C), Period (T), Relative Deadline (D):\n", i + 1);
        if (scanf("%d %d %d", &exec_time[i], &period[i], &rel_deadline[i]) != 3 ||
            exec_time[i] <= 0 || period[i] <= 0 || rel_deadline[i] <= 0) {
            printf("Invalid task parameters.\n");
            return 1;
        }
        rem_time[i] = 0;
        abs_deadline[i] = 0;
    }

    // Add Polling Server as task index n (Ts = 10, Cs = 2)
    int srv = n;
    exec_time[srv] = SERVER_C;
    period[srv] = SERVER_T;
    rel_deadline[srv] = SERVER_T;
    rem_time[srv] = 0;
    abs_deadline[srv] = 0;
    int total_tasks = n + 1;

    int num_ap;
    printf("Enter number of aperiodic jobs (0-%d):\n", MAX_AP);
    if (scanf("%d", &num_ap) != 1 || num_ap < 0 || num_ap > MAX_AP) {
        printf("Invalid number of aperiodic jobs.\n");
        return 1;
    }

    for (int j = 0; j < num_ap; j++) {
        printf("Aperiodic Job A%d - Enter Arrival Time and Burst Time:\n", j + 1);
        if (scanf("%d %d", &ap_arrival[j], &ap_burst[j]) != 2 ||
            ap_arrival[j] < 0 || ap_burst[j] <= 0) {
            printf("Invalid aperiodic job.\n");
            return 1;
        }
        ap_rem[j] = ap_burst[j];
    }

    // 1. Hyper-period = LCM of all periods (including Polling Server)
    int hyper_period = period[0];
    for (int i = 1; i < total_tasks; i++) {
        hyper_period = lcm(hyper_period, period[i]);
    }

    // 2. Schedulability Test (including Polling Server utilization Cs / Ts)
    double util = 0.0;
    for (int i = 0; i < total_tasks; i++) {
        util += (double)exec_time[i] / (double)period[i];
    }
    double rm_bound = total_tasks * (pow(2.0, 1.0 / total_tasks) - 1.0);

    printf("\n=== Schedulability Analysis ===\n");
    printf("Hyper-period (LCM)       : %d ms\n", hyper_period);
    printf("Total Utilization U      : %.4f (includes Polling Server 2/10 = 0.20)\n", util);
    printf("RM Liu & Layland Bound   : %.4f (for n = %d)\n", rm_bound, total_tasks);
    printf("EDF Bound                : 1.0000\n");

    if (mode == 1) {
        if (util <= rm_bound) {
            printf("RM Test Result           : GUARANTEED SCHEDULABLE (U <= RM Bound)\n");
        } else if (util <= 1.0) {
            printf("RM Test Result           : UNCERTAIN (RM Bound < U <= 1.0, simulating...)\n");
        } else {
            printf("RM Test Result           : NOT SCHEDULABLE (U > 1.0)\n");
        }
    } else {
        if (util <= 1.0) {
            printf("EDF Test Result          : SCHEDULABLE (U <= 1.0)\n");
        } else {
            printf("EDF Test Result          : NOT SCHEDULABLE (U > 1.0)\n");
        }
    }

    // 3. Simulation over one hyper-period
    printf("\n=== Execution Log ===\n");
    int prev_task = -2; // Forces initial context switch print
    int deadline_misses = 0;

    for (int t = 0; t < hyper_period; t++) {
        // Check deadline misses for periodic tasks
        for (int i = 0; i < n; i++) {
            if (rem_time[i] > 0 && t == abs_deadline[i]) {
                printf("[t = %d] DEADLINE MISS: Periodic Task T%d (remaining = %d)\n",
                       t, i + 1, rem_time[i]);
                deadline_misses++;
                rem_time[i] = 0;
            }
        }

        // Release periodic tasks and Polling Server at their period boundaries
        for (int i = 0; i < total_tasks; i++) {
            if (t % period[i] == 0) {
                rem_time[i] = exec_time[i];
                abs_deadline[i] = t + rel_deadline[i];
            }
        }

        // Select highest-priority ready task
        int best = pick_task(total_tasks, mode);

        // If Polling Server is selected but aperiodic queue is empty, suspend its budget
        if (best == srv && find_ready_aperiodic(num_ap, t) == -1) {
            printf("[t = %d] Polling Server invoked -> queue empty, suspending %d ms budget\n",
                   t, rem_time[srv]);
            rem_time[srv] = 0;
            best = pick_task(total_tasks, mode);
        }

        // Log context switch if running task changed
        if (best != prev_task) {
            if (best == -1) {
                printf("[t = %d] Context Switch -> IDLE\n", t);
            } else if (best == srv) {
                printf("[t = %d] Context Switch -> Polling Server\n", t);
            } else {
                printf("[t = %d] Context Switch -> Task T%d\n", t, best + 1);
            }
            prev_task = best;
        }

        // Run selected task for 1 ms [t, t + 1)
        if (best == srv) {
            int ap = find_ready_aperiodic(num_ap, t);
            ap_rem[ap]--;
            rem_time[srv]--;
            printf("[t = %d] Polling Server runs Aperiodic A%d (ap_rem=%d, srv_budget=%d)\n",
                   t, ap + 1, ap_rem[ap], rem_time[srv]);
        } else if (best >= 0) {
            rem_time[best]--;
        }
    }

    // Final deadline check at t = hyper_period
    for (int i = 0; i < n; i++) {
        if (rem_time[i] > 0 && hyper_period == abs_deadline[i]) {
            printf("[t = %d] DEADLINE MISS: Periodic Task T%d (remaining = %d)\n",
                   hyper_period, i + 1, rem_time[i]);
            deadline_misses++;
        }
    }

    printf("\nSimulation finished. Total Deadline Misses: %d\n", deadline_misses);
    return 0;
}
