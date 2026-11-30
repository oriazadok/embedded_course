#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h> 
#include <unistd.h>
#include <signal.h>
#include <dirent.h>
#include <regex.h>
#include <mqueue.h>

#include <config.h>
#include <sysmon_ipc.h>

#define PROCFS_PATH "/proc"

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
    
    ProcData pd;
    regex_t regex;

    mqd = mq_open(PROC_QUEUE_NAME, O_WRONLY);
    if(mqd == (mqd_t)-1) {
        perror("mq_open");
        return EXIT_FAILURE;
    }

    // Compile regex to match numeric directories names
    if(regcomp(&regex, "^[0-9]+$", REG_EXTENDED) != 0) {
        fprintf(stderr, "Failed to compile regex\n");
        return EXIT_FAILURE;
    }
    
    while (running) {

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

         if(mq_send(mqd, (char*)&pd, sizeof(pd), prio) == -1) {
            perror("mq_send");
            exit(EXIT_FAILURE);
        }

        sleep(PROC_INTERVAL);
    }

    // Release regex resources
    regfree(&regex);

    mq_close(mqd);

    return 0;
}
