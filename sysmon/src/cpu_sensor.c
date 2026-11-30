#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h> 
#include <unistd.h>
#include <mqueue.h>

#include <config.h>
#include <sysmon_ipc.h>

#define CPUINFO_PATH "/proc/loadavg"

int main(void) {
    
    mqd_t mqd;
    unsigned int prio = 1;
    
    CpuData cd;
    double load1, load5, load15;

    mqd = mqd_open(CPU_QUEUE_NAME, O_WRONLY);
    
    while (1) {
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

         if(mq_send(mqd, cd, sizeof(cd), prio) == -1) {
            perror("mq_send");
            exit(EXIT_FAILURE);
        }
        
        sleep(CPU_INTERVAL);
    }

    close(cpu_fd);


    return 0;
}
