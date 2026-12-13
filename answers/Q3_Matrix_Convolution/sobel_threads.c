#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <pthread.h>
#include <time.h>

#define H 2000
#define W 2000
#define MAX_THREADS 8

// Global matrices: input is read-only during filtering, output is written to disjoint rows
uint8_t input[H][W];
uint8_t output[H][W];

int num_threads = 1;

// Sobel 3x3 kernels
int Gx[3][3] = {
    {-1, 0, 1},
    {-2, 0, 2},
    {-1, 0, 1}
};

int Gy[3][3] = {
    {-1, -2, -1},
    { 0,  0,  0},
    { 1,  2,  1}
};

// Thread worker function: processes a disjoint horizontal strip of interior rows
void *sobel_worker(void *arg) {
    int id = *(int *)arg;

    int total_rows = H - 2; // Skip row 0 and row H-1 (1-pixel border)
    int rows_per_thread = total_rows / num_threads;

    int start_row = 1 + id * rows_per_thread;
    int end_row = (id == num_threads - 1) ? (H - 2) : (start_row + rows_per_thread - 1);

    for (int r = start_row; r <= end_row; r++) {
        for (int c = 1; c < W - 1; c++) {
            int sum_x = 0;
            int sum_y = 0;

            // 3x3 neighborhood convolution
            for (int kr = -1; kr <= 1; kr++) {
                for (int kc = -1; kc <= 1; kc++) {
                    int pixel = input[r + kr][c + kc];
                    sum_x += pixel * Gx[kr + 1][kc + 1];
                    sum_y += pixel * Gy[kr + 1][kc + 1];
                }
            }

            // Combine Gx and Gy into gradient magnitude
            int val = (int)sqrt((double)(sum_x * sum_x + sum_y * sum_y));

            // Clamp to [0, 255] before storing in uint8_t
            if (val < 0) val = 0;
            if (val > 255) val = 255;

            output[r][c] = (uint8_t)val;
        }
    }

    pthread_exit(0);
}

// Helper to run the filter with T threads and return elapsed time in seconds
double run_sobel(int T) {
    num_threads = T;
    pthread_t tid[MAX_THREADS];
    int thread_id[MAX_THREADS];

    struct timespec t_start, t_end;
    clock_gettime(CLOCK_MONOTONIC, &t_start);

    for (int i = 0; i < T; i++) {
        thread_id[i] = i;
        pthread_create(&tid[i], NULL, sobel_worker, &thread_id[i]);
    }

    for (int i = 0; i < T; i++) {
        pthread_join(tid[i], NULL);
    }

    clock_gettime(CLOCK_MONOTONIC, &t_end);
    double elapsed = (t_end.tv_sec - t_start.tv_sec) +
                     (t_end.tv_nsec - t_start.tv_nsec) / 1e9;
    return elapsed;
}

int main(void) {
    // Fill input image with a simple synthetic pattern (vertical/horizontal edges)
    for (int r = 0; r < H; r++) {
        for (int c = 0; c < W; c++) {
            if (r > H / 4 && r < 3 * H / 4 && c > W / 4 && c < 3 * W / 4) {
                input[r][c] = 200;
            } else {
                input[r][c] = 30;
            }
            output[r][c] = 0;
        }
    }

    int T;
    printf("Image size: %d x %d\n", H, W);
    printf("Enter number of threads T (1-%d):\n", MAX_THREADS);
    if (scanf("%d", &T) != 1 || T < 1 || T > MAX_THREADS) {
        printf("Error: T must be between 1 and %d.\n", MAX_THREADS);
        return 1;
    }

    double user_time = run_sobel(T);
    printf("Completed with %d thread(s) in %.4f seconds.\n\n", T, user_time);

    // Benchmark speedup from 1 to 8 threads
    printf("=== Speedup Benchmark (1 to %d Threads) ===\n", MAX_THREADS);
    printf("Threads\tTime (s)\tSpeedup\n");
    double base_time = 0.0;
    for (int t = 1; t <= MAX_THREADS; t++) {
        double elapsed = run_sobel(t);
        if (t == 1) base_time = elapsed;
        double speedup = base_time / elapsed;
        printf("%d\t%.4f\t\t%.2fx\n", t, elapsed, speedup);
    }

    return 0;
}
