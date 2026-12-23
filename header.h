// #ifndef MAIN_H
// #define MAIN_H

// #include <stdio.h>
// #include <string.h>
// #include <stdlib.h>
// #include <stdio_ext.h>
// #include <sys/types.h>
// #include <sys/stat.h>
// #include <fcntl.h>
// #include <unistd.h>
// #include <signal.h>
// #include <sys/wait.h>
 

// #define BUILTIN		1
// #define EXTERNAL	2
// #define NO_COMMAND  3

// #define ANSI_COLOR_RED     "\x1b[31m"
// #define ANSI_COLOR_GREEN   "\x1b[32m"
// #define ANSI_COLOR_YELLOW  "\x1b[33m"
// #define ANSI_COLOR_BLUE    "\x1b[34m"
// #define ANSI_COLOR_MAGENTA "\x1b[35m"
// #define ANSI_COLOR_CYAN    "\x1b[36m"
// #define ANSI_COLOR_RESET   "\x1b[0m"


// void scan_input(char *prompt, char *input_string);
// char *get_command(char *input_string);

// void copy_change(char *prompt, char *input_string);

// int check_command_type(char *command);
// void echo(char *input_string, int status);
// void execute_internal_commands(char *input_string);
// void signal_handler(int sig_num);
// void extract_external_commands(char **external_commands);

// #endif

#ifndef HEADER_H
#define HEADER_H


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>


#define BUILT_IN    1
#define EXTERNAL    2
#define NO_COMMAND  3
#define MAX_ARGS    64
#define MAX_INPUT   1024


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
void run_builtin(char **args, int arg_count);

#endif