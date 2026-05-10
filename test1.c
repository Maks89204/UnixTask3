#include <stdio.h>
#include <unistd.h>

int main() {
    while (1) {
        printf("Test1 running (PID: %d)\n", getpid());
        fflush(stdout);
        sleep(5);
    }
    return 0;
}
