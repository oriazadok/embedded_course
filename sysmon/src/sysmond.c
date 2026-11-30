#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h> 
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <mqueue.h>

#include <config.h>
#include <sysmon_ipc.h>

int running = 1;

MemData md;
CpuData cd;
ProcData pd;

mqd_t mem_mqd;
mqd_t cpu_mqd;
mqd_t proc_mqd;

struct mq_attr mem_mq_attr = {.mq_maxmsg = MAX_MESSAGES, .mq_msgsize = sizeof(md)};
struct mq_attr cpu_mq_attr = {.mq_maxmsg = MAX_MESSAGES, .mq_msgsize = sizeof(cd)};
struct mq_attr proc_mq_attr = {.mq_maxmsg = MAX_MESSAGES, .mq_msgsize = sizeof(pd)};

unsigned int mem_prio;
unsigned int cpu_prio;
unsigned int proc_prio; 

static pid_t mem_pid = -1;
static pid_t cpu_pid = -1;
static pid_t proc_pid = -1;

static int mem_fd = -1;
static int cpu_fd = -1;
static int proc_fd = -1;

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;

void handle_shutdown() {
    running = 0;

    if(mem_pid > 0) { kill(mem_pid, SIGTERM); }
    if(cpu_pid > 0) { kill(cpu_pid, SIGTERM); }
    if(proc_pid > 0) { kill(proc_pid, SIGTERM); }

    if(mem_pid > 0) { waitpid(mem_pid, NULL, 0); }
    if(cpu_pid > 0) { waitpid(cpu_pid, NULL, 0); }
    if(proc_pid > 0) { waitpid(proc_pid, NULL, 0); }

    if(mem_fd != -1) { close(mem_fd); }
    if(cpu_fd != -1) { close(cpu_fd); }
    if(proc_fd != -1) { close(proc_fd); }
       
    // unlink(CPU_FIFO_PATH);
    // unlink(PROC_FIFO_PATH);

}

void print_dashboard() {
    printf("\033[2J\033[H");

    printf("=================================\n");
    printf("       SYSTEM MONITOR REPORT     \n");
    printf("=================================\n");

    printf("\n[MEMORY]\n");
    printf("  Total:      %ld KB\n", md.mem_total);
    printf("  Free:       %ld KB\n", md.mem_free );
    printf("  Available:  %ld KB\n", md.mem_avail);
    printf("  Swap total: %ld KB\n", md.swap_total);
    printf("  Swap free:  %ld KB\n", md.swap_free);

    printf("\n[CPU LOAD]\n");
    printf("  1 min:  %.2f\n", cd.load1);
    printf("  5 min:  %.2f\n", cd.load5);
    printf("  15 min: %.2f\n", cd.load15);

    printf("\n[PROCESSES]\n");
    printf("  Total:  %d\n", pd.total_procs);

    printf("\n=================================\n");
    printf("Press Ctrl+C to stop\n");

    fflush(stdout);
}

void notify_main() {
    pthread_mutex_lock(&lock);
    pthread_cond_signal(&cond);
    pthread_mutex_unlock(&lock);
}

// Creation of sensors
int create_mem_sensor() {
    mem_pid = fork();
    if (mem_pid < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (mem_pid == 0) {
        if(cpu_fd != -1) {
            close(cpu_fd);
        }
        if(proc_fd != -1) {
            close(proc_fd);
        }

        char *argv[] = {"./bin/mem_sensor", NULL};
        execve("./bin/mem_sensor", argv, NULL);

        // Only reached if execve fails
        perror("execve mem sensor");
        exit(EXIT_FAILURE);
    }

    return 0;
}

int create_cpu_sensor() {
    cpu_pid = fork();
    if (cpu_pid < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (cpu_pid == 0) {

        close(mem_fd);
        if(cpu_fd != -1) {
            close(cpu_fd);
        }
        if(proc_fd != -1) {
            close(proc_fd);
        }


        char *argv[] = {"./bin/cpu_sensor", NULL};
        execve("./bin/cpu_sensor", argv, NULL);

        // Only reached if execve fails
        perror("execve cpu sensor");
        exit(EXIT_FAILURE);
    }

    return 0;
}

int create_proc_sensor() {
    proc_pid = fork();
    if (proc_pid < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (proc_pid == 0) {

        close(mem_fd);
        if(cpu_fd != -1) {
            close(cpu_fd);
        }
        if(proc_fd != -1) {
            close(proc_fd);
        }

        char *argv[] = {"./bin/proc_sensor", NULL};
        execve("./bin/proc_sensor", argv, NULL);

        // Only reached if execve fails
        perror("execve proc sensor");
        exit(EXIT_FAILURE);
    }

    return 0;
}

// Threads functions
void* mem_reading() {
    while (running) {
        if(mq_receive(mem_mqd, (char*)&md, mem_mq_attr.mq_msgsize, &mem_prio) == -1) {
            perror("mq_receive");
            exit(EXIT_FAILURE);
        }
        notify_main();
    }

    notify_main();
    
    return NULL;
}

void* cpu_reading() {
    while (running) {
        if(mq_receive(cpu_mqd, (char*)&cd, cpu_mq_attr.mq_msgsize, &cpu_prio) == -1) {
            perror("mq_receive");
            exit(EXIT_FAILURE);
        }
        notify_main();
    }

    notify_main();
    
    return NULL;
}

void* proc_reading() {
    while (running) {
        if(mq_receive(proc_mqd, (char*)&pd, proc_mq_attr.mq_msgsize, &proc_prio) == -1) {
            perror("mq_receive");
            exit(EXIT_FAILURE);
        }
        notify_main();
    }

    notify_main();
    
    return NULL;
}

int main(void) {

    struct sigaction sa = { 0 };
    sa.sa_handler = handle_shutdown;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    mq_unlink(MEM_QUEUE_NAME);
    mq_unlink(CPU_QUEUE_NAME);
    mq_unlink(PROC_QUEUE_NAME);

    mem_mqd = mq_open(MEM_QUEUE_NAME, O_CREAT | O_RDONLY, 0666, &mem_mq_attr);
    cpu_mqd = mq_open(CPU_QUEUE_NAME, O_CREAT | O_RDONLY, 0666, &cpu_mq_attr);
    proc_mqd = mq_open(PROC_QUEUE_NAME, O_CREAT | O_RDONLY, 0666, &proc_mq_attr);

    // Mem sensor
    create_mem_sensor();

    // CPU sensor
    create_cpu_sensor();

    // Proc sensor
    create_proc_sensor();

    pthread_t mem_read;
    pthread_t cpu_read;
    pthread_t proc_read;

    pthread_create(&mem_read, NULL, mem_reading, NULL);
    pthread_create(&cpu_read, NULL, cpu_reading, NULL);
    pthread_create(&proc_read, NULL, proc_reading, NULL);

    pthread_mutex_lock(&lock);
    while(running) {
        pthread_cond_wait(&cond, &lock);
        print_dashboard();
    }
    pthread_mutex_unlock(&lock);

    pthread_join(mem_read, NULL);
    pthread_join(cpu_read, NULL);
    pthread_join(proc_read, NULL);

    return 0;
}
