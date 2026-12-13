#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>

#define MAX_WORKERS 64
#define BATCH_SIZE 500
#define READ_END 0
#define WRITE_END 1

// Returns 1 if n is prime, 0 otherwise
int is_prime(int n) {
    if (n < 2) return 0;
    for (int i = 2; i <= n / i; i++) {
        if (n % i == 0) return 0;
    }
    return 1;
}

int main(void) {
    int N, W;
    printf("Enter upper bound N:\n");
    if (scanf("%d", &N) != 1 || N < 1) {
        printf("Error: N must be at least 1.\n");
        return 1;
    }

    printf("Enter number of worker processes W (1-%d):\n", MAX_WORKERS);
    if (scanf("%d", &W) != 1 || W < 1 || W > MAX_WORKERS) {
        printf("Error: W must be between 1 and %d.\n", MAX_WORKERS);
        return 1;
    }

    int p2c[MAX_WORKERS][2]; // Parent to Child pipes
    int c2p[MAX_WORKERS][2]; // Child to Parent pipes

    for (int i = 0; i < W; i++) {
        if (pipe(p2c[i]) == -1 || pipe(c2p[i]) == -1) {
            printf("Pipe failed\n");
            return 1;
        }
    }

    // Fork W worker child processes
    for (int i = 0; i < W; i++) {
        pid_t pid = fork();
        if (pid < 0) {
            printf("Fork failed\n");
            return 1;
        }

        if (pid == 0) {
            // Child process: close unused pipe ends
            for (int j = 0; j < W; j++) {
                if (j == i) {
                    close(p2c[j][WRITE_END]);
                    close(c2p[j][READ_END]);
                } else {
                    close(p2c[j][READ_END]);
                    close(p2c[j][WRITE_END]);
                    close(c2p[j][READ_END]);
                    close(c2p[j][WRITE_END]);
                }
            }

            // range[0] = start, range[1] = end
            int range[2];
            while (read(p2c[i][READ_END], range, sizeof(range)) > 0) {
                int start = range[0];
                int end = range[1];

                // Sentinel check: (-1, -1) means stop cleanly
                if (start == -1 && end == -1) {
                    break;
                }

                // Error check: invalid range
                if (start < 0 || start > end) {
                    int err = -1;
                    write(c2p[i][WRITE_END], &err, sizeof(err));
                    continue;
                }

                int count = 0;
                for (int num = start; num <= end; num++) {
                    if (is_prime(num)) {
                        count++;
                    }
                }
                write(c2p[i][WRITE_END], &count, sizeof(count));
            }

            close(p2c[i][READ_END]);
            close(c2p[i][WRITE_END]);
            exit(0);
        }
    }

    // Parent process: close unused ends and make child-to-parent reads non-blocking
    int done[MAX_WORKERS];
    for (int i = 0; i < W; i++) {
        close(p2c[i][READ_END]);
        close(c2p[i][WRITE_END]);
        fcntl(c2p[i][READ_END], F_SETFL, O_NONBLOCK);
        done[i] = 0;
    }

    int next_num = 1;
    int active_workers = 0;

    // Send initial batch [start, end] to each worker
    for (int i = 0; i < W; i++) {
        int range[2];
        if (next_num <= N) {
            range[0] = next_num;
            range[1] = next_num + BATCH_SIZE - 1;
            if (range[1] > N) range[1] = N;
            next_num = range[1] + 1;

            write(p2c[i][WRITE_END], range, sizeof(range));
            active_workers++;
        } else {
            // No work left, send shutdown sentinel right away
            range[0] = -1;
            range[1] = -1;
            write(p2c[i][WRITE_END], range, sizeof(range));
            close(p2c[i][WRITE_END]);
            close(c2p[i][READ_END]);
            done[i] = 1;
        }
    }

    long long total_primes = 0;

    // Dynamic master-worker loop: check which child finished and give it the next batch
    while (active_workers > 0) {
        for (int i = 0; i < W; i++) {
            if (done[i] == 1) continue;

            int partial = 0;
            int n = read(c2p[i][READ_END], &partial, sizeof(partial));
            if (n > 0) {
                if (partial == -1) {
                    printf("Error: Worker %d reported an invalid range!\n", i);
                } else {
                    total_primes += partial;
                }

                int range[2];
                if (next_num <= N) {
                    range[0] = next_num;
                    range[1] = next_num + BATCH_SIZE - 1;
                    if (range[1] > N) range[1] = N;
                    next_num = range[1] + 1;

                    write(p2c[i][WRITE_END], range, sizeof(range));
                } else {
                    range[0] = -1;
                    range[1] = -1;
                    write(p2c[i][WRITE_END], range, sizeof(range));
                    close(p2c[i][WRITE_END]);
                    close(c2p[i][READ_END]);
                    done[i] = 1;
                    active_workers--;
                }
            }
        }
        usleep(1000); // Sleep 1 ms so the parent doesn't spin CPU at 100%
    }

    // Wait for all children to prevent zombie processes
    for (int i = 0; i < W; i++) {
        wait(NULL);
    }

    printf("Total prime numbers up to %d: %lld\n", N, total_primes);
    return 0;
}
