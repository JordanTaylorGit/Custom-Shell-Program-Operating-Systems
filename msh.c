// The MIT License (MIT)
// 
// Copyright (c) 2023 Trevor Bakker 
// 
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.

#define _GNU_SOURCE

#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <signal.h>
#include <fcntl.h>

#define WHITESPACE " \t\n"      // We want to split our command line up into tokens
                                // so we need to define what delimits our tokens.
                                // In this case  white space
                                // will separate the tokens on our command line

#define MAX_COMMAND_SIZE 128    // The maximum command-line size

#define MAX_NUM_ARGUMENTS 11     // Mav shell currently only supports one argument
#define MAX_HISTORY 50

/*Define handling function for signals to be captured.
Display the caught signal to user along with message on
how to continue msh shell and functionality used to close
out the shell program*/
static void handle_signal (int sig )
{
  printf (" Caught signal %d\n", sig );
  printf("If need to close msh use cmd 'exit' or 'quit'\n");
  printf("Press enter to continue\n");
}

int main()
{
  /*Create and zero out sigaction struct for signal handling.
  Set the handler to use the function handle_signal(). Set sigaction
  to look for SIGINT and SIGTSP signals.*/
  struct sigaction act;
  memset (&act, '\0', sizeof(act)); 
  act.sa_handler = &handle_signal;
  
  if (sigaction(SIGINT , &act, NULL) < 0) {
    perror ("sigaction: ");
    return 1;
  }
  
  if (sigaction(SIGTSTP , &act, NULL) < 0) {
    perror ("sigaction: ");
    return 1;
  }

  char * command_string = (char*) malloc(MAX_COMMAND_SIZE);
  char * history[MAX_HISTORY];
  int history_count = 0;
  int pidstatus;
  int pipe_location = 0;
  int redir_location = 0;

  while(1)
  {
    /* Print out the msh prompt */
    printf ("msh> ");

    /* Read the command from the commandline.  The
    maximum command that will be read is MAX_COMMAND_SIZE
    This while command will wait here until the user
    inputs something since fgets returns NULL when there
    is no input*/
    while(!fgets(command_string, MAX_COMMAND_SIZE, stdin));

    /*Check if there was blank line or a leading whitespace. 
    If so continue to start of while loop for next command*/
    if(strcmp(command_string,"\n") == 0 || strncmp(command_string, " ", 1) == 0)
    {
      continue;
    }

    /*Prior to tokenization see if user is issuing command from history
    if so replace command_string with command from history then advance
    to tokenization and functionality handling.*/
    if(strncmp(command_string, "!", 1) == 0)
    {
      char *history_number = command_string + 1;
      int history_index = atoi(history_number);

      if(history_index > 0 && history_index < MAX_HISTORY)
      {
        strcpy(command_string, history[history_index-1]); 
      }
      else
      {
        printf("Invalid History number entered\n");
      }
    }
    
    /*Check if history is at MAX_HISTORY. If full 
    free oldest entry 0 and shift all previous history
    entries 1 to the left to make space for latest command*/
    if(history_count == MAX_HISTORY) 
    {
      free(history[0]);
      for(int i = 1; i < MAX_HISTORY; i++)
      {
        history[i - 1] = history[i];
      }
      history_count--;
    }
    /*After ensuring an input command is received and space is available
    in history, store the command_string into history and increment
    history_count by one.*/
    history[history_count] = strdup(command_string);
    history_count++;
    

    /* Parse input */
    char *token[MAX_NUM_ARGUMENTS];

    for(int i = 0; i < MAX_NUM_ARGUMENTS; i++)
    {
      token[i] = NULL;
    }

    int token_count = 0;                                 
                                                           
    /* Pointer to point to the token
    parsed by strsep*/
    char *argument_ptr = NULL;                                         
                                                           
    char *working_string  = strdup(command_string);                

    /* we are going to move the working_string pointer so
    keep track of its original value so we can deallocate
    the correct amount at the end*/
    char *head_ptr = working_string;

    /*Tokenize the input strings with whitespace used as the delimiter*/
    while(((argument_ptr = strsep(&working_string, WHITESPACE)) != NULL) && 
          (token_count<MAX_NUM_ARGUMENTS))
    {
      token[token_count] = strndup( argument_ptr, MAX_COMMAND_SIZE );
      if( strlen( token[token_count] ) == 0 )
      {
        token[token_count] = NULL;
      }
        token_count++;
    }

    /*If history is input, print out history making sure
    to display the history index as +1 so it prints 1-50*/
    if(strcmp(token[0],"history") == 0)
    {
      for(int i = 0; i < history_count; i++)
      {
        printf("[%d] %s", i+1, history[i]);
      }
    }
    else if(strcmp(token[0],"cd") == 0)
    {
      /*If cd is input use chdir to move up or 
      down one level from current directory. If
      no direction is given output message of cd
      argument missing. If chdir returns -1 and is
      unable to move up or down display appropriate
      message to user.*/
      if(token[1] == NULL)
      {
        printf("Missing cd argument\n");
      }
      else
      {
        if(strcmp(token[1],"..") == 0)
        {
          if(chdir("..") == -1)
          {
            printf("Error moving up in directory\n");
          }
        }
        else
        {
          if(chdir(token[1]) == -1)
          {
            printf("Sub directory doesn't exist\n");
          }
        }
      }
    }
    else if(strcmp(token[0],"quit") == 0 || strcmp(token[0], "exit") == 0)
    {
      /*If command is exit or quit free up all memory 
      and exit with status 0.*/
      for(int i = 0; i < MAX_NUM_ARGUMENTS; i++)
      {
        if(token[i] != NULL)
        {
          free(token[i]);
        }
      }

      for(int i=0;i<history_count;i++)
      {
        free(history[i]);
      }
      free(head_ptr);
      free(command_string);

      return 0;
    }
    else
    {
      /*Define initial pid for processes expected to
      execute in shell along with pipe file descriptors.
      All fork(), wait() and execvp() handling is performed
      using the standard shell commands and if a non standard
      command is inputing execvp shall return a -1 and print
      out an error message for user.*/
      pid_t pid;
      int pfds[2];

      /*Scan through tokens to see if there is a pipe or redirect
      symbol. If they are present store location for use later*/
      for(int i=0; i<token_count-1;i++)
      {
        if(strcmp(token[i],">") == 0 )
        {
          redir_location = i;
        }
  
        if(strcmp(token[i],"|") == 0)
        {
          pipe_location = i;
        }
      }
      
      /*All other functions are handled here in second if check.
      Using the for loop above check to see if a pipe location
      was found. If it was found location should be > 0. Using
      the location fork two new process for left and right pipe.*/
      if(pipe_location > 0)
      {
        /*Check to make sure able to pipe between pipe file
        descriptors, if unable and pipe returns -1 print out
        error and return to shell.*/
        if(pipe(pfds) == -1)
        {
          perror("pipe failed");
          return 1;
        }

        /*Chek if pid is for initial child, or left/first pipe.
        If so close standard out and pipe output of left pipe
        into the input of right pipe.*/
        pid = fork();
        if(pid==0)
        {
          close(STDOUT_FILENO);
          dup(pfds[1]);
          close(pfds[0]);
          
          /*Terminate pipe location for segmenting token string for execvp*/
          token[pipe_location] = NULL;
          
          /*Perform error check for execvp of first pipe, return with 1 if failed*/
          if(execvp(token[0],token) == -1)
          {
            perror("Failed first pipe");
            return 1;
          }
        }
        else
        {
          /*Fork a second child for the right/second pipe.
          use pid2 for second process and check if you are the
          right pipe to close standard in and take input from output
          of left pipe.*/
          pid_t pid2 = fork();
          if(pid2 == 0)
          {
            close(STDIN_FILENO);
            dup(pfds[0]);
            close(pfds[1]);
            
            /*perform error check for execvp of second pipe, return with 1 if failed*/
            if(execvp(token[pipe_location+1],&token[pipe_location +1]) == -1)
            {
              perror("Failed second pipe");
              return 1;
            }
          }
          else
          {
            /*Close out both pipe file descriptors if they have
            not already been closed out. Wait for both children
            process to finish piping then return to main shell.*/
            close(pfds[0]);
            close(pfds[1]);

            waitpid(pid,&pidstatus,0);
            waitpid(pid2,&pidstatus,0);
          }
        }
        /*Now that pipe is complete, reset pipe_location 
        to zero inorder to exit pipe functionality so can
        handle next command input.*/
        pipe_location = 0;
      }
      else if(redir_location > 0)
      {
        /*If a redirection is found fork a child process to
        store the process output into the given file. Use the
        redir_location to handle segmenting token between
        the process and file.*/
        pid = fork();
        if(pid == 0)
        {
          /*Open a given file in Read and Write located in the 
          token position one past the redirection ">" symbol.
          If file is not found make a file using O_CREAT. Uses
          read and write permision bits for access permision.*/
          int fd = open(token[redir_location+1], O_RDWR | O_CREAT, S_IRUSR | S_IWUSR);
          
          /*Check that file was able to be created or opened.
          If not print out error and return with status 1.*/
          if(fd < 0)
          {
            perror("Can't open output file.");
            return 1;
          }
          
          /*Take output from the child process (1) and input it
          into file fd.Terminate redirection location for
          segmenting token string for execvp*/
          dup2(fd,1);
          close(fd);
          token[redir_location] = NULL;
          
          /*If excevp returns -1 print error that process can not be
          redirected and return status of 1*/
          if(execvp(token[0], token) == -1)
          {
            printf("Invalid process to redirect\n");
            return 1;
          }
        }
        else if(pid > 0)
        {
          /*If pid is parent wait for child to finish redirection
          then return to shell.*/
          waitpid(pid, &pidstatus, 0);
        }
        else
        {
          /*If pid is not found and fork failed print out
          error message of redirection failing.*/
          perror("Redirection failed.");
        }
        /*Now that redirection is complete, reset redir_location 
        to zero inorder to exit functionality to handle next 
        command input just like pipe.*/
        redir_location = 0;
      }
      else
      {
        /*Having checked for both pipe and redirect now handle
        all other shell commands here with execvp. If execvp returns
        -1 Print out invalid command and return to shell for next command.*/
        pid = fork();
        if(pid==0)
        {
          if(execvp(token[0],token) == -1)
          {
            printf("Invalid Command\n");
            return 1;
          }
        }
        else
        {
          waitpid(pid, &pidstatus, 0);
        }
      }
    }
  }

  //e1234ca2-76f3-90d6-0703ac120004
}