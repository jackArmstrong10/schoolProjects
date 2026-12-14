#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>


#define CMD_MAX 1000
#define ARG_MAX 1000

char *home_env;
char cwd[1000];

int builtIns(char *argv[]);
void processExit(char *argv[]);
void changeDir(char *argv[]);
void printHelp();
void run(char *argv[]);
void createArgv(char *input, char *argv[]);
void createCmds(char *input, char *cmds[]);
int processPipes(char *cmds[], char* inFile, char* outFile);
char* getFilenamesReturnCommand(char *buffer, char *infile, char *outfile);
void removeTrailingSpaces(char *str);

int main()
{
    char input[CMD_MAX];


    home_env = getenv("HOME");

    printf("******************************************\n");
    printf("*                                        *\n");
    printf("*      ****Welcome to my shell!****      *\n");
    printf("*                                        *\n");
    printf("******************************************\n");

    while(1) {
        printf("%s$ ", getcwd(cwd, sizeof(cwd)));
        fflush(stdout); //I found this via Google/DeepSeek AI, I was not getting a new line to print when exexvp ran so I asked for help from AI.;
        fgets(input, CMD_MAX, stdin);

        input[strlen(input) - 1] = '\0'; // Removes The New Line At The End Of Fgets

        char* argv[ARG_MAX];
        char *cmds[1000];
        char inFile[1000];
        char outFile[1000];

        getFilenamesReturnCommand(input, inFile, outFile);

        createCmds(input, cmds);

        if(processPipes(cmds, inFile, outFile) != 0) {
            createArgv(cmds[0], argv);
            run(argv);
        }
    }

    return 0;
}

void createCmds(char *input, char *cmds[]){
    int i = 0;
    cmds[i] = strtok(input, "|");
    while (cmds[i] != NULL){
        i++;
        cmds[i] = strtok(NULL, "|");
    }
}

void createArgv(char *input, char *argv[]){
   // use strtok to parse input
    int i = 0;
    argv[i] = strtok(input, " ");
    while (argv[i] != NULL) {
        i++;
        argv[i] = strtok(NULL, " ");
    }
}

int processPipes(char *cmds[], char* inFile, char* outFile){
    int stdin_bak = dup(STDIN_FILENO);
    int stdout_bak = dup(STDOUT_FILENO);

    int i = 0;
    while (cmds[i+1] != NULL){

        char *argv[1000];
        int j = 0;
        argv[0] = strtok(cmds[i], " ");
        while (argv[j] != NULL)
        {
            j++;
            argv[j] = strtok(NULL, " ");
        }

        int pipefd[2];

        if (pipe(pipefd) < 0)
        {
            perror("pipe");
            exit(EXIT_FAILURE);
        }

        if(i == 0 && (strcmp(inFile, "") != 0)) {
            int input_fd  = open(inFile, O_RDONLY);
            dup2(input_fd, STDIN_FILENO);

            dup2(pipefd[1], STDOUT_FILENO);
            run(argv);
            dup2(pipefd[0], STDIN_FILENO);

            close(pipefd[1]);
            close(pipefd[0]);
            close(input_fd);

            i++;
        } else {
            dup2(pipefd[1], STDOUT_FILENO);
            run(argv);
            dup2(pipefd[0], STDIN_FILENO);

            close(pipefd[1]);
            close(pipefd[0]);

            i++;
        }
    }

    dup2(stdout_bak, STDOUT_FILENO);
    char *argv[1000];
    int j = 0;
    argv[0] = strtok(cmds[i], " ");
    while (argv[j] != NULL)
    {
        j++;
        argv[j] = strtok(NULL, " ");
    }

    if((strcmp(outFile, "") != 0) && (strcmp(inFile, "") != 0)){
        int output_fd = open(outFile, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR);
        int input_fd  = open(inFile, O_RDONLY);

        dup2(input_fd, STDIN_FILENO);
        dup2(output_fd, STDOUT_FILENO);

        run(argv);

        close(input_fd);
        close(output_fd);
    } else
    if((strcmp(outFile, "") != 0)) {
        int output_fd = open(outFile, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR);

        dup2(output_fd, STDOUT_FILENO);
        run(argv);

        close(output_fd);

        i++;
    } else
    if((strcmp(inFile, "") != 0)) {
            int input_fd  = open(inFile, O_RDONLY);
            dup2(input_fd, STDIN_FILENO);

            run(argv);

            close(input_fd);
        } else {
            run(argv);
        }


    dup2(stdin_bak, STDIN_FILENO);
    dup2(stdout_bak, STDOUT_FILENO);


    return 0;
}

void run(char *argv[]){
    //TODO: PUT IN A CHECK HERE FOR IF ITS A BUILT IN(maybe use an if statement like the (pid == 0) -> (execvp) check below)
    if(builtIns(argv) == 0) {
        return;
    }

    pid_t pid = 0;
    int status;

    pid = fork();

    if (pid == 0) // In child;
    {
        if(execvp(argv[0], argv) == -1){ // This will run normally and return 0 if the command is fine, but if it breaks then this stuff runs;
            perror("execvp");
            exit(EXIT_FAILURE);
            return;
        }
    }
    if (pid > 0) // In parent
    {
        pid = wait(&status);
    }
    if (pid < 0) // Is Broken :(
    {
        fprintf(stderr, "Fork failed!\n");
    }
}

int builtIns(char *argv[]){
    if(strcmp(argv[0], "help") == 0) {
        printHelp();
        return 0;
    } else if(strcmp(argv[0], "pwd") == 0) {
        printf("%s\n", getcwd(cwd, sizeof(cwd)));
        return 0;
    } else if(strcmp(argv[0], "exit") == 0) {
        processExit(argv);
        return 0;
    } else if(strcmp(argv[0], "cd") == 0) {
        changeDir(argv);
        return 0;
    } else {
        return 1;
    }
}

void changeDir(char *argv[]) {
    if(argv[1] == NULL) {
        chdir(home_env);
        return;
    } else
    if(chdir(argv[1]) == -1) {
        fprintf(stderr, "cd failed: No such file or directory\n");
        return;
    } else {
        chdir(argv[1]);
        return;
    }
}

void processExit(char *argv[]){
    if(argv[1] == NULL) {
        printf("Goodbye!\n");
        exit(0);
    }
    char* endPtr;
    long enteredCode = strtol(argv[1], &endPtr, 10);
    if(argv[1] == endPtr) {
        fprintf(stderr, "Exit code must be a number. You entered: %s\n", argv[1]);
        return;
    } else
    if(enteredCode < 0 || enteredCode > 255) {
        fprintf(stderr, "Exit code must be a number from 0 to 255! You entered: %li\n", enteredCode);
        return;
    } else
    if(enteredCode >= 0 && enteredCode <= 255) {
        printf("Goodbye!\n");
        exit(enteredCode);
    }
}

void printHelp()
{
    printf("\n*** SHELL FEATURES ***"
           "\nList of Built-Ins:"
           "\n> exit <optional exit code>"
           "\n> cd <directory>"
           "\n> pwd"
           "\n> help"
           "\n\nYou can press Ctrl-C to terminate this shell.\n");
}

//Parser Stuff Below

void removeTrailingSpaces(char *str) {
    int i = strlen(str) - 1;
    while (str[i] == ' ') i--;
    str[i+1] = '\0';
}

char* getFilenamesReturnCommand(char *buffer, char *infile, char *outfile) {
    char* ptr = buffer;
    infile[0] = '\0';  // start with empty string infile and outfile;
    outfile[0] = '\0';

    while(*ptr != '<' && *ptr != '>' && *ptr != '\0') ptr++;  // look for delimiter;

    if (*ptr == '<') {  // if infile is present;
        *(ptr++) = '\0';
        while(*ptr == ' ') ptr++;
        while(*ptr != '>' && *ptr != '\0') *(infile++) = *(ptr++);
        *infile = '\0';
        removeTrailingSpaces(infile);
    }


    if (*ptr == '>') {  // if outfile is present
        *(ptr++) = '\0';
        while(*ptr == ' ') ptr++;
        while(*ptr != '\0') *(outfile++) = *(ptr++);
        *outfile = '\0';
        removeTrailingSpaces(outfile);
    }

    removeTrailingSpaces(buffer);
    return buffer;  // at this point, buffer contains the command string

}
