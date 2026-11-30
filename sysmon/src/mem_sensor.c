#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mqueue/h>

#include <config.h>
#include <sysmon_ipc.h>

#define MEMINFO_PATH "/proc/meminfo"

int main(int argc, char *argv[]) {
    
    mqd_t mqd;
    unsigned int prio = 1;
    
    MemData md;
    char line[256];
    char key[64];
    unsigned long value;
    
    mqd = mqd_open(MEM_QUEUE_NAME, O_WRONLY);
    
    while (1) {
        // Open the mem info file
        FILE *input = fopen(MEMINFO_PATH, "r");
        if (input == NULL) {
            perror("fopen meminfo");
            return EXIT_FAILURE;
        }

        // Read /proc/meminfo line by line
        while (fgets(line, sizeof(line), input) != NULL) {

            // Parse the data in each line into key value pair
            if (sscanf(line, "%63s %lu", key, &value) != 2) {
                continue;
            }

            if (strcmp(key, "MemTotal:") == 0){
                md.mem_total = value;
            } else if (strcmp(key, "MemFree:") == 0){
                md.mem_free = value;
            } else if (strcmp(key, "MemAvailable:") == 0){
                md.mem_avail = value;
            } else if (strcmp(key, "SwapTotal:") == 0){
                md.swap_total = value;
            } else if (strcmp(key, "SwapFree:") == 0){
                md.swap_free = value;
            }
        }

        // Clean up
        fclose(input);

        if(mq_send(mqd, md, sizeof(md), prio) == -1) {
            perror("mq_send");
            exit(EXIT_FAILURE);
        }

        sleep(MEM_INTERVAL);
    }


    return 0;
}
