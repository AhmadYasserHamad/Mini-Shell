![Shell - Myshell](./myshell.png)

- [Description](#description)
- [Parse](#parse)
- [Execute](#execute)


# Description

Simple C++ script to create an almost identical emulator to shell. Its primary goal is to get accustomed to dealing with forks and processes.
To get the project going, create a directory with the repository. In your own shell, write make. This links the command.cc and command.h files to the command.o file and also links the tokenizer.cc and tokenizer.h files to the tokenizer.o file. The two linked files are then used to make the myshell executable file. 

# Parse

The project's main function that divides incoming text inputs into varied, local datatypes. Any input text is divided into the one of the following categories:
- TOKEN_COMMAND
- TOKEN_ARGUMENT
- TOKEN_REDIRECT
- TOKEN_APPEND   
- TOKEN_INPUT     
- TOKEN_ERROR    
- TOKEN_PIPE       
- TOKEN_BACKGROUND
- TOKEN_REDIRECT_AND_ERROR
- TOKEN_EOF

Pipes require some special handling done through a simple step, creating for them a newSimpleCommand. This command is then inserted into the currentCommand variable.

The parsing is also responsible for setting 3 necessary flags:
- append
- out_error
- background
And also for 3 variables holding file names:
- outFile
- inputFile
- errFile

These flags are crucial for the redirection of input/output process, a critical step in shell scripting. 

Afterwards, the parsed commands are sent to the execute function. 

# Execute

The execute function begins by executing the function print, which prints the command table, containing any and all commands, and whichever flags/input files that are available. 

It then proceeds with the simple commands through a for loop. 

As the exit and cd (change directory) shell commands are standalone ones, they are executed alone and out of any child processes, they are included as the first two possiblities that a command might contain. 

Afterwards, the pipe is intialized before beginning with the fork. In the child process, the first check to be done is the wildcarding check. The wildcarding checks are done on two particular key elements:
- "?"
- "*"

It must be noted that the word echo must be present before the operation begins. 

A function (glob) is used to evaluate the result of the query. If a match occurs, the output will be printed. 

Afterwards the pipe is used. If the input pipe's input has a value stored in it, it is redirected. The second argument of the dup2 function must be one of 3 things:
- 0: standard input --> channel from which input is to be read (e.g keyboard)
- 1: standard output --> channel to which program output is writen (e.g monitor)
- 2: standard error --> channel reserved to write error messages

The flags inputFile and outFile are then reviewed. If the input file flag is present, the output will be directed to it. If the outFile is 1, the output will be directed to it, and if out_error is also 1, the standard error will be directed to it. 

The command is then performed using the execvp function. If an error occurs, it will be printed. 

In the parent condition, any remaining pipe handling would occur. Either closing opened pipes, or passing data from the input pipe to the output pipe. 