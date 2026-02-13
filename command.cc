#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <string.h>
#include <signal.h>
#include <fcntl.h>
#include <time.h>
#include <glob.h>
#include <wordexp.h>
#include <vector>
#include <string>
#include <cctype>
#include <iostream>
#include <sstream>
#include "command.h"
#include "tokenizer.h"

void parse(std::vector<Token> &tokens)
{
    Command currentCommand;
    SimpleCommand *currentSimpleCommand = new SimpleCommand();
    currentCommand.insertSimpleCommand(currentSimpleCommand);

    for (int i = 0; i < tokens.size(); i++)
    {
        Token &token = tokens[i];

        if (token.type == TokenType::TOKEN_PIPE)
        {
            SimpleCommand *newSimpleCommand = new SimpleCommand();
            currentCommand.insertSimpleCommand(newSimpleCommand);
            currentSimpleCommand = newSimpleCommand;
            continue;
        }

        else if (token.type == TokenType::TOKEN_REDIRECT ||
                 token.type == TokenType::TOKEN_APPEND ||
                 token.type == TokenType::TOKEN_INPUT ||
                 token.type == TokenType::TOKEN_ERROR ||
                 token.type == TokenType::TOKEN_REDIRECT_AND_ERROR)
        {
            if (i + 1 >= tokens.size() || tokens[i + 1].type == TOKEN_EOF)
            {
                perror("File name not provided");
                exit(EXIT_FAILURE);
            }
            Token &filename = tokens[i + 1];
            char *file_name = strdup(filename.value.c_str());

            if (token.type == TokenType::TOKEN_REDIRECT)
            {
                currentCommand._outFile = file_name;
                currentCommand._append = 0;
            }
            else if (token.type == TokenType::TOKEN_APPEND)
            {
                currentCommand._outFile = file_name;
                currentCommand._append = 1;
            }
            else if (token.type == TokenType::TOKEN_INPUT)
            {
                currentCommand._inputFile = file_name;
            }
            else if (token.type == TokenType::TOKEN_ERROR)
            {
                currentCommand._errFile = file_name;
                currentCommand._out_error = 0;
            }
            else
            {
                currentCommand._outFile = file_name;
                currentCommand._errFile = file_name;
                currentCommand._append = 1;
                currentCommand._out_error = 1;
            }
            i++;
            continue;
        }

        else if (token.type == TokenType::TOKEN_BACKGROUND)
        {
            currentCommand._background = 1;
        }

        else if (token.type == TokenType::TOKEN_ARGUMENT || token.type == TokenType::TOKEN_COMMAND)
        {
            char *arg = strdup(token.value.c_str());
            currentSimpleCommand->insertArgument(arg);
        }

        else if (token.type == TokenType::TOKEN_EOF)
        {
            break;
        }

        else
        {
            perror("Unknown token expression. Please try again");
            currentCommand.clear();
            return;
        }
    }
    currentCommand.execute();
}

SimpleCommand::SimpleCommand()
{
    _numberOfAvailableArguments = 5;
    _numberOfArguments = 0;
    _arguments = (char **)malloc(_numberOfAvailableArguments * sizeof(char *));
}

void SimpleCommand::insertArgument(char *argument)
{
    if (_numberOfAvailableArguments == _numberOfArguments + 1)
    {
        _numberOfAvailableArguments *= 2;
        _arguments = (char **)realloc(_arguments,
                                      _numberOfAvailableArguments * sizeof(char *));
    }

    _arguments[_numberOfArguments] = argument;
    _arguments[_numberOfArguments + 1] = NULL;

    _numberOfArguments++;
}

Command::Command()
{
    _numberOfAvailableSimpleCommands = 1;
    _simpleCommands = (SimpleCommand **)
        malloc(_numberOfAvailableSimpleCommands * sizeof(SimpleCommand *));

    _numberOfSimpleCommands = 0;
    _outFile = 0;
    _inputFile = 0;
    _errFile = 0;
    _background = 0;
    _append = 0;
    _out_error = 0;
}

void Command::insertSimpleCommand(SimpleCommand *simpleCommand)
{
    if (_numberOfAvailableSimpleCommands == _numberOfSimpleCommands)
    {
        _numberOfAvailableSimpleCommands *= 2;
        _simpleCommands = (SimpleCommand **)realloc(_simpleCommands,
                                                    _numberOfAvailableSimpleCommands * sizeof(SimpleCommand *));
    }

    _simpleCommands[_numberOfSimpleCommands] = simpleCommand;
    _numberOfSimpleCommands++;
}

void Command::clear()
{
    for (int i = 0; i < _numberOfSimpleCommands; i++)
    {
        for (int j = 0; j < _simpleCommands[i]->_numberOfArguments; j++)
        {
            free(_simpleCommands[i]->_arguments[j]);
        }

        free(_simpleCommands[i]->_arguments);
        free(_simpleCommands[i]);
    }

    if (_outFile)
    {
        free(_outFile);
    }

    if (_inputFile)
    {
        free(_inputFile);
    }

    if (_errFile)
    {
        free(_errFile);
    }

    _numberOfSimpleCommands = 0;
    _outFile = 0;
    _inputFile = 0;
    _errFile = 0;
    _background = 0;
}

void Command::print()
{
    printf("\n\n");
    printf("              COMMAND TABLE                \n");
    printf("\n");
    printf("  #   Simple Commands\n");
    printf("  --- ----------------------------------------------------------\n");

    for (int i = 0; i < _numberOfSimpleCommands; i++)
    {
        printf("  %-3d ", i);
        for (int j = 0; j < _simpleCommands[i]->_numberOfArguments; j++)
        {
            printf("\"%s\" \t", _simpleCommands[i]->_arguments[j]);
        }
        printf("\n");
    }
    printf("\n\n");
    printf("  Output       Input        Error        Err&Out       Background\n");
    printf("  ------------ ------------ ------------ ------------ ------------\n");
    printf("  %-12s %-12s %-12s %-12s %-12s\n", _outFile ? _outFile : "default",
           _inputFile ? _inputFile : "default", _errFile ? _errFile : "default", _out_error == 1 ? _errFile : "default", _background ? "YES" : "NO");
    printf("\n\n");
}

void killChildHandler(int dummy)
{
    int status;
    pid_t pid = waitpid(-1, &status, WNOHANG);

    if (pid > 0)
    {
        FILE *file = fopen("log.txt", "a");
        if (file == NULL)
        {
            perror("Error opening chile log file");
        }
        else
        {
            fprintf(file, "From Kill Child Handler: Killed child process with ID %d\n", pid);
            fclose(file);
        }
    }
}

void closeSignalHandler(int dummy)
{
    printf("\nCtrl+^C detected. Quitting application.\n");
    exit(EXIT_FAILURE);
}

void Command::execute()
{
    print();

    int fd_in[2] = {0, 0};
    int fd_out[2] = {0, 0};

    for (int i = 0; i < _numberOfSimpleCommands; i++)
    {
        if (_simpleCommands[i]->_numberOfArguments == 0)
        {
            clear();
            prompt();
            return;
        }
        if (strcmp(_simpleCommands[i]->_arguments[0], "exit") == 0)
        {
            printf("Good bye!!\n");
            exit(EXIT_SUCCESS);
        }

        if (strcmp(_simpleCommands[i]->_arguments[0], "cd") == 0)
        {
            if (_simpleCommands[i]->_numberOfArguments == 1)
            {
                printf("Changing to directory '..'\n");
                chdir("..");
                printf("You are now in '..'\n");
                clear();
            }
            else
            {
                if (access(_simpleCommands[i]->_arguments[1], F_OK) == 0)
                {
                    printf("Changing to directory '%s'\n", _simpleCommands[i]->_arguments[1]);
                    chdir(_simpleCommands[i]->_arguments[1]);
                    printf("You are now in '%s'\n", _simpleCommands[i]->_arguments[1]);
                }
                else
                {
                    perror("Folder unavilable.");
                }
                clear();
                prompt();
                return;
            }
        }
        if (i < _numberOfSimpleCommands - 1)
        {
            if (pipe(fd_out) == -1)
            {
                perror("Pipe failed");
                clear();
                return;
            }
        }
        pid_t pid;
        pid = fork();

        if (pid < 0)
        {
            perror("Fork failed.");
            return;
        }
        else if (pid == 0)
        {
            if (strcmp(_simpleCommands[i]->_arguments[0], "echo") == 0 && _simpleCommands[i]->_numberOfArguments > 1 && (strchr(_simpleCommands[i]->_arguments[1], '*') != NULL || strchr(_simpleCommands[i]->_arguments[1], '?') != NULL))
            {
                char **match;
                glob_t globObj;
                int result;

                result = glob(_simpleCommands[i]->_arguments[1], GLOB_ERR, NULL, &globObj);

                match = globObj.gl_pathv;

                while (*match)
                {
                    printf("%s\n", *match);
                    match++;
                }
                globfree(&globObj);
                exit(EXIT_SUCCESS);
            }
            else
            {

                if (fd_in[0] != 0)
                {
                    dup2(fd_in[0], 0);
                    close(fd_in[0]);
                }
                else if (_inputFile)
                {
                    int file_input = open(_inputFile, O_RDONLY);

                    if (file_input < 0)
                    {
                        perror("Cannot open file.");
                        exit(EXIT_FAILURE);
                    }
                    dup2(file_input, 0);
                    close(file_input);
                }

                if (i < _numberOfSimpleCommands - 1)
                {
                    dup2(fd_out[1], 1);
                    close(fd_out[0]);
                    close(fd_out[1]);
                }
                else if (_outFile)
                {
                    int flag = O_WRONLY | O_CREAT;
                    if (_append == 1)
                    {
                        flag |= O_APPEND;
                    }
                    else
                    {
                        flag |= O_TRUNC;
                    }
                    int file_output = open(_outFile, flag, 0664);

                    if (file_output < 0)
                    {
                        perror("Cannot open file.");
                        exit(EXIT_FAILURE);
                    }
                    else
                    {
                        dup2(file_output, 1);
                        if (_out_error == 1)
                        {
                            dup2(file_output, 2);
                        }
                        close(file_output);
                    }
                }
                else if (_errFile)
                {
                    int flag = (O_WRONLY | O_CREAT) | O_TRUNC;
                    int file_output = open(_errFile, flag, 0664);

                    if (file_output < 0)
                    {
                        perror("Cannot open file.");
                        exit(EXIT_FAILURE);
                    }
                    dup2(file_output, 2);
                    close(file_output);
                }

                if (i < _numberOfSimpleCommands - 1)
                {
                    close(fd_out[0]);
                    close(fd_out[1]);
                }

                execvp(_simpleCommands[i]->_arguments[0], _simpleCommands[i]->_arguments);
                perror("Shell failed to execute command.");
                clear();
                return;
            }
        }
        else
        {
            if (fd_in[0] != 0)
            {
                close(fd_in[0]);
            }

            if (i < _numberOfSimpleCommands - 1)
            {
                close(fd_out[1]);
                fd_in[0] = fd_out[0];
            }
            else
            {
                fd_in[0] = 0;
            }

            if (!_background)
            {
                waitpid(pid, NULL, 0);
            }
        }
    }
    clear();
    prompt();
}

void Command::prompt()
{
    printf("myshell>");
    fflush(stdout);
    std::string input;
    while (true)
    {
        std::getline(std::cin, input);
        std::vector<Token> tokens = tokenize(input);
        parse(tokens);
    }
}

Command Command::_currentCommand;
SimpleCommand *Command::_currentSimpleCommand;

int main()
{
    signal(SIGINT, closeSignalHandler);
    signal(SIGCHLD, killChildHandler);
    Command::_currentCommand.prompt();
    return 0;
}
