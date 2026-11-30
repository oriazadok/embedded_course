#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h> 
#include <unistd.h>
#include <dirent.h>
#include <regex.h>
#include <mqueue.h>

#include <config.h>
#include <sysmon_ipc.h>

#define PROCFS_PATH "/proc"


int main(void) {

    mqd_t mqd;
    unsigned int prio = 1;
    
    ProcData pd;
    regex_t regex;

    mqd = mqd_open(PROC_QUEUE_NAME, O_WRONLY);

    // Compile regex to match numeric directories names
    if(regcomp(&regex, "^[0-9]+$", REG_EXTENDED) != 0) {
        fprintf(stderr, "Failed to compile regex\n");
        return EXIT_FAILURE;
    }
    
    int proc_fd = open(PROC_FIFO_PATH, O_WRONLY);

    while (1) {

        // Open /proc directory
        DIR *dir = opendir(PROCFS_PATH);
        if (dir == NULL) {
            perror("opendir");
            break;
        }

        struct dirent *entry;
        int process_count = 0;

        while ((entry = readdir(dir)) != NULL) {
            if (regexec(&regex, entry->d_name, 0, NULL, 0) == 0) {
                process_count++;
            }
        }

        closedir(dir);

        
        pd.total_procs = process_count;

         if(mq_send(mqd, pd, sizeof(pd), prio) == -1) {
            perror("mq_send");
            exit(EXIT_FAILURE);
        }

        sleep(PROC_INTERVAL);
    }

    close(proc_fd);

    // Release regex resources
    regfree(&regex);

    return 0;
}
