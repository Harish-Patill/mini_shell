#ifndef HEADER_H
#define HEADER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>


#define BUILT_IN    1
#define EXTERNAL    2
#define NO_COMMAND  3
#define MAX_ARGS    64
#define MAX_INPUT   1024


// job node: pid, command string, link to next job
typedef struct job {
    pid_t pid;
    char cmd[MAX_INPUT];
    struct job *link;
} job_t;


// signals
void signal_handler(int signum);
void setup_signals(void);

// job list
void insert_at_first(pid_t pid, const char *cmd);
job_t *remove_first(void);
void kill_stopped_jobs(void);

// command checking and tokenizing
int is_command(char *command);
void expand_token(char *src, char *dst);
char *tokenize_input(char *input, char **args, int *arg_count);

// external commands
int execute_pipe(char **args, int arg_count);
void execute_external(char **args, int arg_count);

// built-in commands
void builtin_pwd(void);
void builtin_cd(char **args);
void builtin_echo(char **args, int arg_count);
void builtin_jobs(void);
void builtin_fg(void);
void builtin_bg(void);
void builtin_exit(char **args, int arg_count);
void run_builtin(char **args, int arg_count);

#endif