#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <fcntl.h>
#include <errno.h>

#define MAX_PROCESSES 10
#define MAX_LINE 512
#define LOG_FILE "/tmp/myinit.log"

typedef struct {
    pid_t pid;
    char command[MAX_LINE];
    char stdin_file[MAX_LINE];
    char stdout_file[MAX_LINE];
    int active;
} ProcessInfo;

static ProcessInfo processes[MAX_PROCESSES];
static int num_processes = 0;
static volatile sig_atomic_t reload_config = 0;

void log_message(const char *message) {
    FILE *log = fopen(LOG_FILE, "a");
    if (log) {
        fprintf(log, "%s\n", message);
        fclose(log);
    }
}

void sighup_handler(int sig) {
    reload_config = 1;
}

void daemonize() {
    pid_t pid = fork();
    if (pid < 0) exit(1);
    if (pid > 0) exit(0);

    if (setsid() < 0) exit(1);

    pid = fork();
    if (pid < 0) exit(1);
    if (pid > 0) exit(0);

    chdir("/");

    struct rlimit rl;
    if (getrlimit(RLIMIT_NOFILE, &rl) == 0) {
        for (int fd = 0; fd < (int)rl.rlim_max; fd++) close(fd);
    }

    open("/dev/null", O_RDONLY);
    open("/dev/null", O_WRONLY);
    open("/dev/null", O_WRONLY);
}

int start_process(const char *cmd_line, const char *stdin_file, const char *stdout_file) {
    pid_t pid = fork();
    
    if (pid < 0) {
        perror("fork failed");
        return -1;
    }
    
    if (pid == 0) {
        
        
        if (stdin_file && strlen(stdin_file) > 0) {
            int fd = open(stdin_file, O_RDONLY);
            if (fd >= 0) { dup2(fd, 0); close(fd); }
        }
        
        if (stdout_file && strlen(stdout_file) > 0) {
            int fd = open(stdout_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd >= 0) { dup2(fd, 1); close(fd); }
        }
        
        
        char cmd_copy[MAX_LINE];
        strncpy(cmd_copy, cmd_line, MAX_LINE - 1);
        cmd_copy[MAX_LINE - 1] = '\0';
        
        char *args[64];
        int argc = 0;
        char *token = strtok(cmd_copy, " ");
        while (token != NULL && argc < 63) {
            args[argc++] = token;
            token = strtok(NULL, " ");
        }
        args[argc] = NULL;
        
        if (argc == 0) exit(1);
        
        execvp(args[0], args);
        perror("execvp failed");
        exit(1);
    }
    
    
    if (num_processes < MAX_PROCESSES) {
        processes[num_processes].pid = pid;
        strncpy(processes[num_processes].command, cmd_line, MAX_LINE - 1);
        strncpy(processes[num_processes].stdin_file, stdin_file ? stdin_file : "", MAX_LINE - 1);
        strncpy(processes[num_processes].stdout_file, stdout_file ? stdout_file : "", MAX_LINE - 1);
        processes[num_processes].active = 1;
        num_processes++;
        
        char msg[256];
        snprintf(msg, sizeof(msg), "Started process %d with PID %d CMD=%s", num_processes, pid, cmd_line);
        log_message(msg);
    }
    
    return pid;
}

void stop_all_processes() {
    for (int i = 0; i < num_processes; i++) {
        if (processes[i].active && processes[i].pid > 0) {
            kill(processes[i].pid, SIGTERM);
            char msg[256];
            snprintf(msg, sizeof(msg), "Sent SIGTERM to PID %d", processes[i].pid);
            log_message(msg);
        }
    }
    
    for (int i = 0; i < num_processes; i++) {
        if (processes[i].active && processes[i].pid > 0) {
            waitpid(processes[i].pid, NULL, 0);
            processes[i].active = 0;
        }
    }
    num_processes = 0;
}

int read_config(const char *config_file) {
    FILE *conf = fopen(config_file, "r");
    if (!conf) {
        perror("Cannot open config file");
        return -1;
    }
    
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), conf)) {
        line[strcspn(line, "\n")] = 0;
        if (strlen(line) == 0 || line[0] == '#') continue;
        
        
        
        char *stdout_pos = strrchr(line, ' ');
        if (stdout_pos) {
            *stdout_pos = '\0'; 
            char *stdout_file = stdout_pos + 1;
            
            char *stdin_pos = strrchr(line, ' ');
            if (stdin_pos) {
                *stdin_pos = '\0';
                char *stdin_file = stdin_pos + 1;
                char *cmd = line;
                
                start_process(cmd, stdin_file, stdout_file);
            }
        }
    }
    
    fclose(conf);
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <config_file>\n", argv[0]);
        exit(1);
    }
    
    const char *config_file = argv[1];
    
    FILE *log = fopen(LOG_FILE, "w");
    if (log) fclose(log);
    log_message("myinit started");
    
    daemonize();
    
    signal(SIGHUP, sighup_handler);
    signal(SIGTTOU, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);
    
    if (read_config(config_file) < 0) {
        log_message("Failed to read initial config");
        exit(1);
    }
    
    while (1) {
        if (reload_config) {
            log_message("Received SIGHUP, reloading config");
            reload_config = 0;
            
            stop_all_processes();
            log_message("All processes stopped");
            
            if (read_config(config_file) < 0) {
                log_message("Failed to reload config");
            } else {
                log_message("Config reloaded successfully");
            }
        }
        
        int status;
        pid_t pid;
        while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
            char msg[256];
            snprintf(msg, sizeof(msg), "Child process %d terminated", pid);
            log_message(msg);
            
            for (int i = 0; i < num_processes; i++) {
                if (processes[i].pid == pid && processes[i].active) {
                    processes[i].active = 0;
                    log_message("Restarting process");
                    start_process(processes[i].command, 
                                 processes[i].stdin_file, 
                                 processes[i].stdout_file);
                    break;
                }
            }
        }
        
        sleep(1);
    }
    
    return 0;
}
