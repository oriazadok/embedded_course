#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h> 
#include <unistd.h>
#include <signal.h>
#include <mqueue.h>

#include <config.h>
#include <sysmon_ipc.h>

#define CPUINFO_PATH "/proc/loadavg"

static int running = 1;

static void handle_sigterm() {
    running = 0;
}

int main(void) {

    struct sigaction sa = { 0 };
    sa.sa_handler = handle_sigterm;
    sigaction(SIGTERM, &sa, NULL);
    
    mqd_t mqd;
    unsigned int prio = 1;
    
    CpuData cd;
    double load1, load5, load15;

    mqd = mq_open(CPU_QUEUE_NAME, O_WRONLY);
    if(mqd == (mqd_t)-1) {
        perror("mq_open");
        return EXIT_FAILURE;
    }
    
    while (running) {
        // Open the cpu info file
        FILE *input = fopen(CPUINFO_PATH, "r");
        if (input == NULL) {
            perror("fopen loadavg");
            return EXIT_FAILURE;
        }

        // Read CPU load averages
        if (fscanf(input, "%lf %lf %lf", &load1, &load5, &load15) != 3) {
            fprintf(stderr, "Failed to parse CPU load averages\n");
            fclose(input);
            return EXIT_FAILURE;
        }

        // Clean up
        fclose(input);

        cd.load1 = load1;
        cd.load5 = load5;
        cd.load15 = load15;

        if (cd.load1 > 1.50) {
            prio = 10;
        }

         if(mq_send(mqd, (char*)&cd, sizeof(cd), prio) == -1) {
            perror("mq_send");
            exit(EXIT_FAILURE);
        }
        
        sleep(CPU_INTERVAL);
    }

    mq_close(mqd);

    return 0;
}
