#include "header.h"

// builtin commands
char *builtins[] = {"echo", "printf", "read", "cd", "pwd", "pushd", "popd", "dirs", "let", "eval",
					"set", "unset", "export", "declare", "typeset", "readonly", "getopts", "source",
					"exit", "exec", "shopt", "caller", "true", "type", "hash", "bind", "help",
					"jobs", "fg", "bg", NULL};


// external commands
char *external[] = {"bash","bunzip2","busybox","bzcat","bzcmp","bzdiff","bzegrep","bzexe","bzfgrep","bzgrep",
                    "bzip2","bzip2recover","bzless","bzmore","cat","chacl","chgrp","chmod","chown","chvt","cp",
                    "cpio","dash","date","dbus-cleanup-sockets","dbus-daemon","dbus-uuidgen","dd","df","dir","dmesg",
                    "dnsdomainname","domainname","dumpkeys","echo","ed","egrep","false","fgconsole","fgrep","findmnt",
                    "fuser","fusermount","getfacl","grep","gunzip","gzexe","gzip","hostname","ip","kbd_mode","kill",
                    "kmod","less","lessecho","lessfile","lesskey","lesspipe","ln","loadkeys","login","loginctl","lowntfs-3g",
                    "ls","lsblk","lsmod","mkdir","mknod","mktemp","more","mount","mountpoint","mt","mt-gnu","mv","nano","nc",
                    "nc.openbsd","netcat","netstat","nisdomainname","ntfs-3g","ntfs-3g.probe","ntfs-3g.secaudit","ntfs-3g.usermap",
                    "ntfscat","ntfsck","ntfscluster","ntfscmp","ntfsdump_logfile","ntfsfix","ntfsinfo","ntfsls","ntfsmftalloc","ntfsmove",
                    "ntfstruncate","ntfswipe","open","openvt","pidof","ping","ping6","plymouth","plymouth-upstart-bridge","ps","pwd","rbash",
                    "readlink","red","rm","rmdir","rnano","running-in-container","run-parts","sed","setfacl","setfont","setupcon","sh","sh.distrib",
                    "sleep","ss","static-sh","stty","su","sync","tailf","tar","tempfile","touch","true","udevadm","ulockmgr_server","umount","uname",
                    "uncompress","unicode_start","vdir","vmmouse_detect","which","whiptail","ypdomainname","zcat","zcmp","zdiff","zgrep","zfgrep","zforce",
                    "zgrep","zless","zmore","znew",NULL};


// global variables
char user_name[50] = "mini_shell$";     // user name string
char *args[MAX_ARGS];                   // maximum user passable args
int arg_count;                          // arguments count
int last_status = 0;                    // exit status of previous command ($?)
char expanded[64][100];                 // expanded version of each token
job_t *job_list = NULL;                 // stopped jobs, head is the most recently stopped
pid_t fg_pid = 0;                       // pid of the foreground child, 0 if none


// ---------------- signals ----------------

static void write_prompt_newline(void) {
    write(STDOUT_FILENO, "\n", 1);
    write(STDOUT_FILENO, user_name, strlen(user_name));
    write(STDOUT_FILENO, ": ", 2);
}

void signal_handler(int signum) {
    if(signum == SIGINT){
        // no command running: just reprint the prompt on a new line
        // command running: the child gets SIGINT too (same process group) and terminates, the parent ignores it
        if(fg_pid == 0){
            write_prompt_newline();
        }
    }
    else if(signum == SIGTSTP){
        // no command running: just reprint the prompt on a new line
        // command running: the child stops itself, and execute_external/wait_foreground adds it to the job list after waitpid reports the stop
        if(fg_pid == 0){
            write_prompt_newline();
        }
    }
}

void setup_signals(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;           // so fgets() and waitpid() restart after a signal

    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTSTP, &sa, NULL);
}


// ---------------- job list ----------------

// head holds the recently stopped job as insert at first is implemented
void insert_at_first(pid_t pid, const char *cmd) {
    job_t *node = malloc(sizeof(job_t));
    if(node==NULL){
        perror("malloc");
        return;
    }
    node->pid = pid;
    strncpy(node->cmd, cmd, MAX_INPUT-1);
    node->cmd[MAX_INPUT-1] = '\0';
    node->link = job_list;
    job_list = node;
}

// remove and return the first job (the most recently stopped one), caller frees it
job_t *remove_first(void) {
    if(job_list==NULL)
        return NULL;

    job_t *node = job_list;
    job_list = node->link;
    return node;
}

// used on exit: wake every stopped job and hang it up so it doesn't stay stopped forever
void kill_stopped_jobs(void) {
    job_t *cur = job_list;
    while(cur){
        job_t *next = cur->link;
        kill(cur->pid, SIGHUP);
        kill(cur->pid, SIGCONT);
        free(cur);
        cur = next;
    }
    job_list = NULL;
}


// ---------------- command checking ----------------

int is_command(char *command) {
    int i;

    // checking if its built in command
    for(i=0;builtins[i]!=NULL;i++){
        if(strcmp(command,builtins[i]) == 0){
            return BUILT_IN;
        }
    }

    // checking if its external command
    for(i=0;external[i]!=NULL;i++){
        if(strcmp(command,external[i]) == 0){
            return EXTERNAL;
        }
    }

    return NO_COMMAND;
}

// replaces $$, $? and $SHELL inside one token
void expand_token(char *src, char *dst) {
    char buf[20];
    dst[0] = '\0';

    for(int i=0;src[i]!='\0';){
        if(strncmp(src+i,"$$",2)==0){
            sprintf(buf,"%d",getpid());
            strcat(dst,buf);
            i+=2;
        }
        else if(strncmp(src+i,"$?",2)==0){
            sprintf(buf,"%d",last_status);
            strcat(dst,buf);
            i+=2;
        }
        else if(strncmp(src+i,"$SHELL",6)==0){
            char *sh=getenv("SHELL");
            if(sh) strcat(dst,sh);
            i+=6;
        }
        else{
            strncat(dst,src+i,1);
            i++;
        }
    }
}

// tokenize the input
char *tokenize_input(char *input, char **args, int *arg_count) {
    char *token;
    *arg_count = 0;
    token = strtok(input, " ");

    while(token != NULL && *arg_count < 63){
        expand_token(token, expanded[*arg_count]);
        args[*arg_count] = expanded[*arg_count];
        (*arg_count)++;
        token = strtok(NULL, " ");
    }
    args[*arg_count] = NULL;
    return NULL;
}


// ---------------- helpers ----------------

// joins args into one string, e.g. {"sleep","5"} -> "sleep 5"
static void join_args(char **args, int arg_count, char *buf) {
    buf[0] = '\0';
    for(int i=0;i<arg_count;i++){
        strcat(buf, args[i]);
        if(i<arg_count-1)
            strcat(buf, " ");
    }
}

// waits for the foreground child and records the result in the job list if it was stopped
static void wait_foreground(pid_t pid, const char *cmd) {
    int st;
    pid_t r;

    fg_pid = pid;
    do{
        r = waitpid(pid, &st, WUNTRACED);
    }while(r==-1 && errno==EINTR);
    fg_pid = 0;

    if(r==-1){
        perror("waitpid");
        return;
    }

    if(WIFSTOPPED(st)){
        printf("\nStopped\t%s\n", cmd);
        insert_at_first(pid, cmd);
        last_status = 128 + WSTOPSIG(st);
    }
    else if(WIFEXITED(st)){
        last_status = WEXITSTATUS(st);
    }
    else if(WIFSIGNALED(st)){
        last_status = 128 + WTERMSIG(st);
    }
}


// ---------------- external commands ----------------

// n pipes
int execute_pipe(char **args, int arg_count) {
    int count = 0;
    int status = 0;
    int k = 0;
    int start = 0;

    for(int i=0;i<arg_count;i++){
        if(strcmp(args[i],"|")==0){
            count++;
        }
    }

    int n = count + 1;

    int (*fd)[2] = malloc(count * sizeof(*fd));
    pid_t *pid = malloc(n * sizeof(pid_t));
    int *cmd = malloc(n * sizeof(int));

    if(fd==NULL || pid==NULL || cmd==NULL){
        perror("malloc");
        free(fd);
        free(pid);
        free(cmd);
        return 1;
    }

    // separate commands, replacing each "|" with NULL
    for(int i=0;i<=arg_count;i++){
        if(i==arg_count || strcmp(args[i],"|")==0){
            if(i==start){
                printf("Invalid command format\n");
                free(fd);
                free(pid);
                free(cmd);
                return 1;
            }
            if(i<arg_count) args[i]=NULL;
            cmd[k++]=start;
            start=i+1;
        }
    }

    // create all pipes
    for(int i=0;i<count;i++){
        if(pipe(fd[i])==-1){
            perror("pipe");
            for(int j=0;j<i;j++){
                close(fd[j][0]);
                close(fd[j][1]);
            }
            free(fd);
            free(pid);
            free(cmd);
            return 1;
        }
    }

    // one child per command
    for(int i=0;i<n;i++){
        pid[i]=fork();

        if(pid[i]==-1){
            perror("fork");
            for(int j=0;j<count;j++){
                close(fd[j][0]);
                close(fd[j][1]);
            }
            for(int j=0;j<i;j++)
                waitpid(pid[j],NULL,0);
            free(fd);
            free(pid);
            free(cmd);
            return 1;
        }

        if(pid[i]==0){
            // first command redirects stdout
            if(i==0){
                dup2(fd[0][1],STDOUT_FILENO);
            }
            // last command redirects stdin
            else if(i==n-1){
                dup2(fd[i-1][0],STDIN_FILENO);
            }
            // middle commands
            else{
                dup2(fd[i-1][0],STDIN_FILENO);
                dup2(fd[i][1],STDOUT_FILENO);
            }

            // pipelines are not job controlled: ignore Ctrl+Z so nothing stops and the shell doesn't hang
            signal(SIGTSTP, SIG_IGN);

            // close all original pipe descriptors
            for(int j=0;j<count;j++){
                close(fd[j][0]);
                close(fd[j][1]);
            }

            execvp(args[cmd[i]],&args[cmd[i]]);
            perror("execvp");
            _exit(127);
        }
    }

    // parent closes all pipes
    for(int i=0;i<count;i++){
        close(fd[i][0]);
        close(fd[i][1]);
    }

    // wait for all children, keep status of the last one
    for(int i=0;i<n;i++){
        int st;
        waitpid(pid[i],&st,0);
        if(i==n-1 && WIFEXITED(st))
            status=WEXITSTATUS(st);
    }

    free(fd);
    free(pid);
    free(cmd);
    return status;
}

// external commands
void execute_external(char **args, int arg_count) {
    int has_pipe = 0;

    for(int i=0;i<arg_count;i++){
        if(strcmp(args[i],"|")==0){
            has_pipe = 1;
            break;
        }
    }

    // pipes present
    if(has_pipe){
        last_status = execute_pipe(args,arg_count);
        return;
    }

    // no pipe, child runs execvp and can be stopped/killed by signals
    char cmd[MAX_INPUT];
    join_args(args, arg_count, cmd);

    pid_t pid = fork();
    if(pid==-1){
        perror("fork");
        return;
    }

    if(pid==0){
        // the child must react to Ctrl+C / Ctrl+Z by default
        signal(SIGINT, SIG_DFL);
        signal(SIGTSTP, SIG_DFL);

        execvp(args[0],args);
        perror("execvp");
        _exit(127);
    }

    wait_foreground(pid, cmd);
}


// ---------------- built-in commands ----------------

void builtin_pwd(void) {
    char cwd[256];
    if(getcwd(cwd,sizeof(cwd))==NULL){
        perror("pwd");
        last_status = 1;
        return;
    }
    printf("%s\n",cwd);
    last_status = 0;
}

void builtin_cd(char **args) {
    char *dir = args[1];

    if(dir==NULL)
        dir = getenv("HOME");

    if(dir==NULL || chdir(dir)==-1){
        perror("cd");
        last_status = 1;
        return;
    }
    last_status = 0;
}

void builtin_echo(char **args, int arg_count) {
    for(int i=1;i<arg_count;i++){
        printf("%s",args[i]);
        if(i<arg_count-1)
            printf(" ");
    }
    printf("\n");
    last_status = 0;
}


// lists stopped jobs, the first one (most recently stopped) is marked with +
void builtin_jobs(void) {
    int i = 1;
    for(job_t *cur=job_list;cur!=NULL;cur=cur->link,i++){
        printf("[%d]%c  Stopped\t%s\n", i, cur==job_list ? '+' : '-', cur->cmd);
    }
    last_status = 0;
}


// resumes a job: foreground waits for it, background just continues it
static void resume_job(int foreground) {
    job_t *job = remove_first();
    if(job==NULL){
        printf("%s: no current job\n", foreground ? "fg" : "bg");
        last_status = 1;
        return;
    }

    if(foreground){
        printf("%s\n", job->cmd);
        kill(job->pid, SIGCONT);
        wait_foreground(job->pid, job->cmd);
    }
    else{
        printf("[bg] %s &\n", job->cmd);
        kill(job->pid, SIGCONT);
        last_status = 0;
    }

    free(job);
}

void builtin_fg(void) {
    resume_job(1);
}

void builtin_bg(void) {
    resume_job(0);
}

void builtin_exit(char **args, int arg_count) {
    int code = last_status;
    if(arg_count > 1)
        code = atoi(args[1]);

    kill_stopped_jobs();
    exit(code);
}

void run_builtin(char **args, int arg_count) {
    if(strcmp(args[0],"pwd")==0)
        builtin_pwd();
    else if(strcmp(args[0],"cd")==0)
        builtin_cd(args);
    else if(strcmp(args[0],"echo")==0)
        builtin_echo(args,arg_count);
    else if(strcmp(args[0],"jobs")==0)
        builtin_jobs();
    else if(strcmp(args[0],"fg")==0)
        builtin_fg();
    else if(strcmp(args[0],"bg")==0)
        builtin_bg();
    else if(strcmp(args[0],"exit")==0)
        builtin_exit(args,arg_count);
    else
        printf("%s: Invalid command\n",args[0]);
}


int main() {
    char input[MAX_INPUT];          // input string to store inputs from the users
    int has_pipe = 0;
    int command_type;

    system("clear");                // clears the terminal
    setup_signals();

    while(1){
        // reap finished background jobs so they don't stay as zombies
        while(waitpid(-1, NULL, WNOHANG) > 0)
            ;

        printf("%s: ",user_name);
        fflush(stdout);

        if(fgets(input, sizeof(input), stdin) == NULL){   // Ctrl+D
            printf("\n");
            kill_stopped_jobs();
            break;
        }

        // remove trailing newline character
        input[strcspn(input, "\n")] = 0;

        if(strncmp(input,"PS1=",4) == 0){
            strcpy(user_name, input+4);
            continue;
        }

        tokenize_input(input, args, &arg_count);
        if(arg_count==0) continue;      // empty line

        // check for a pipe first
        has_pipe = 0;
        for(int i=0;i<arg_count;i++){
            if(strcmp(args[i],"|")==0){
                has_pipe = 1;
                break;
            }
        }

        command_type = is_command(args[0]);

        if(has_pipe || command_type == EXTERNAL){
            execute_external(args,arg_count);
        }
        else if(command_type == BUILT_IN){
            run_builtin(args,arg_count);
        }
        else{
            printf("Command not found.\n");
        }
    }
    return 0;
}