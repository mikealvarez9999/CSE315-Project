#include <stdio.h>

#define MAX_P 50
#define MAX_TICKS 2000
#define Q1_QUANTUM 4
#define Q2_QUANTUM 8
#define AGING_LIMIT 25

// Process data stored in simple parallel arrays (no structs)
int pid[MAX_P];
int arrival[MAX_P];
int burst[MAX_P];
int remaining[MAX_P];
int queue_level[MAX_P];   // 0 = not arrived, 1 = Q1, 2 = Q2, 3 = Q3, 4 = done
int wait_in_queue[MAX_P]; // ms waited without CPU in Q2/Q3
int quantum_used[MAX_P];
int first_run[MAX_P];
int finish_time[MAX_P];

// Simple FIFO queues for Q1 and Q2
int q1[MAX_TICKS], q1_front = 0, q1_back = 0;
int q2[MAX_TICKS], q2_front = 0, q2_back = 0;

// Gantt chart log per millisecond
int gantt_pid[MAX_TICKS];
int gantt_q[MAX_TICKS];

void push_q1(int p) { q1[q1_back++] = p; }
int pop_q1(void) { return q1[q1_front++]; }
int q1_empty(void) { return q1_front == q1_back; }

void push_q2(int p) { q2[q2_back++] = p; }
int pop_q2(void) { return q2[q2_front++]; }
int q2_empty(void) { return q2_front == q2_back; }

// Remove a process from Q2 when it is promoted to Q1 by aging
void remove_from_q2(int p) {
    int new_back = q2_front;
    for (int i = q2_front; i < q2_back; i++) {
        if (q2[i] != p) {
            q2[new_back++] = q2[i];
        }
    }
    q2_back = new_back;
}

// Pick the Q3 process with the shortest remaining time (-1 if Q3 is empty)
int pick_q3_srtf(int n) {
    int best = -1;
    for (int i = 0; i < n; i++) {
        if (queue_level[i] == 3 && remaining[i] > 0) {
            if (best == -1 || remaining[i] < remaining[best]) {
                best = i;
            }
        }
    }
    return best;
}

int main(void) {
    int n;
    printf("Enter number of processes (1-%d):\n", MAX_P);
    if (scanf("%d", &n) != 1 || n < 1 || n > MAX_P) {
        printf("Invalid number of processes.\n");
        return 1;
    }

    for (int i = 0; i < n; i++) {
        pid[i] = i + 1;
        printf("Process P%d - Enter Arrival Time and Burst Time:\n", pid[i]);
        if (scanf("%d %d", &arrival[i], &burst[i]) != 2 || arrival[i] < 0 || burst[i] <= 0) {
            printf("Invalid input.\n");
            return 1;
        }
        remaining[i] = burst[i];
        queue_level[i] = 0;
        wait_in_queue[i] = 0;
        quantum_used[i] = 0;
        first_run[i] = -1;
        finish_time[i] = 0;
    }

    int t = 0;
    int completed = 0;
    int running = -1;

    // Tick-by-tick simulation (1 ms per step)
    while (completed < n && t < MAX_TICKS) {
        // 1. New arrivals at time t enter Q1
        for (int i = 0; i < n; i++) {
            if (arrival[i] == t && queue_level[i] == 0) {
                queue_level[i] = 1;
                wait_in_queue[i] = 0;
                quantum_used[i] = 0;
                push_q1(i);
            }
        }

        // 2. Aging check: promote processes waiting > 25 ms in Q2 or Q3
        for (int i = 0; i < n; i++) {
            if (i != running && remaining[i] > 0 && wait_in_queue[i] > AGING_LIMIT) {
                if (queue_level[i] == 3) {
                    queue_level[i] = 2;
                    wait_in_queue[i] = 0;
                    quantum_used[i] = 0;
                    push_q2(i);
                } else if (queue_level[i] == 2) {
                    remove_from_q2(i);
                    queue_level[i] = 1;
                    wait_in_queue[i] = 0;
                    quantum_used[i] = 0;
                    push_q1(i);
                }
            }
        }

        // 3. Preempt if a higher-priority queue has a ready process
        if (running != -1) {
            if (queue_level[running] == 2 && !q1_empty()) {
                push_q2(running);
                running = -1;
            } else if (queue_level[running] == 3 && (!q1_empty() || !q2_empty())) {
                running = -1;
            } else if (queue_level[running] == 3) {
                // SRTF preemption inside Q3
                int best_q3 = pick_q3_srtf(n);
                if (best_q3 != -1 && remaining[best_q3] < remaining[running]) {
                    running = -1;
                }
            }
        }

        // 4. Select next process if CPU is free
        if (running == -1) {
            if (!q1_empty()) {
                running = pop_q1();
            } else if (!q2_empty()) {
                running = pop_q2();
            } else {
                running = pick_q3_srtf(n);
            }
        }

        // 5. Execute 1 ms [t, t + 1)
        if (running == -1) {
            gantt_pid[t] = 0; // IDLE
            gantt_q[t] = 0;
        } else {
            gantt_pid[t] = pid[running];
            gantt_q[t] = queue_level[running];
        }

        // Increment wait timer for ready processes in Q2/Q3 not currently running
        for (int i = 0; i < n; i++) {
            if (i != running && (queue_level[i] == 2 || queue_level[i] == 3) && remaining[i] > 0) {
                wait_in_queue[i]++;
            }
        }

        if (running != -1) {
            if (first_run[running] == -1) {
                first_run[running] = t;
            }
            remaining[running]--;
            quantum_used[running]++;
            wait_in_queue[running] = 0;

            if (remaining[running] == 0) {
                // Process completed
                finish_time[running] = t + 1;
                queue_level[running] = 4;
                completed++;
                running = -1;
            } else if (queue_level[running] == 1 && quantum_used[running] == Q1_QUANTUM) {
                // Demote Q1 -> Q2
                queue_level[running] = 2;
                quantum_used[running] = 0;
                push_q2(running);
                running = -1;
            } else if (queue_level[running] == 2 && quantum_used[running] == Q2_QUANTUM) {
                // Demote Q2 -> Q3
                queue_level[running] = 3;
                quantum_used[running] = 0;
                running = -1;
            }
        }

        t++;
    }

    int total_time = t;

    // Print Gantt Chart (merging consecutive ticks of the same process & queue)
    printf("\n=== Gantt Chart ===\n");
    int start = 0;
    for (int i = 1; i <= total_time; i++) {
        if (i == total_time || gantt_pid[i] != gantt_pid[start] || gantt_q[i] != gantt_q[start]) {
            if (gantt_pid[start] == 0) {
                printf("[%d - %d] IDLE | ", start, i);
            } else {
                printf("[%d - %d] P%d(Q%d) | ", start, i, gantt_pid[start], gantt_q[start]);
            }
            start = i;
        }
    }
    printf("\n");

    // Print Summary Table
    printf("\n=== Summary Table ===\n");
    printf("PID\tArrival\tBurst\tFinish\tTurnaround\tWaiting\tResponse\n");
    double sum_tat = 0, sum_wt = 0, sum_rt = 0;
    for (int i = 0; i < n; i++) {
        int tat = finish_time[i] - arrival[i];
        int wt = tat - burst[i];
        int rt = first_run[i] - arrival[i];
        sum_tat += tat;
        sum_wt += wt;
        sum_rt += rt;
        printf("P%d\t%d\t%d\t%d\t%d\t\t%d\t%d\n",
               pid[i], arrival[i], burst[i], finish_time[i], tat, wt, rt);
    }

    printf("\nAverage Turnaround Time: %.2f ms\n", sum_tat / n);
    printf("Average Waiting Time   : %.2f ms\n", sum_wt / n);
    printf("Average Response Time  : %.2f ms\n", sum_rt / n);

    return 0;
}
