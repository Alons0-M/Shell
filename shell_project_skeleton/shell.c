/**
 * Linux Job Control Shell Project
 *
 * Operating Systems
 * Grados Ing. Informatica & Software
 * Dept. de Arquitectura de Computadores - UMA
 *
 * Some code adapted from "OS Concepts Essentials", Silberschatz et al.
 *
 * To compile and run the program:
 *   $ gcc shell.c job_control.c -o shell
 *   $ ./shell
 *	(then type ^D to exit program)
 **/

#include "job_control.h"   /* Remember to compile with module job_control.c */

#define MAX_LINE 256 /* 256 chars per line, per command, should be enough */

/**
 * MAIN
 **/
int main(void)
{
	char inputBuffer[MAX_LINE]; /* Buffer to hold the command entered */
	int background;             /* Equals 1 if a command is followed by '&' */
	char *args[MAX_LINE/2];     /* Command line (of 256) has max of 128 arguments */
	/* Probably useful variables: */
	int pid_fork, pid_wait; /* PIDs for created and waited processes */
	int status;             /* Status returned by wait */
	enum status status_res; /* Status processed by analyze_status() */
	int info;				/* Info processed by analyze_status() */

    ignore_terminal_signals();
	while (1)   /* Program terminates normally inside get_command() after ^D is typed*/
	{   		
		printf("COMMAND->");
		fflush(stdout);
		get_command(inputBuffer, MAX_LINE, args, &background);  /* Get next command */
		
		if(args[0]==NULL) continue;   /* Do nothing if empty command */
		
		//Comandos internos, no fork
		if (strcmp(args[0], "exit") == 0) {
            exit(0);
        } else if (strcmp(args[0], "cd") == 0) {
            if (args[1] != NULL) {
                chdir(args[1]);
            }
            continue;
        }

        // Crear proceso hijo
        pid_fork = fork();
        if (pid_fork < 0) {
            perror("Error en fork");
        } 
        else if (pid_fork == 0) {
            // Proceso Hijo
            new_process_group(getpid()); 
            if (background == 0) {
                set_terminal(getpid()); 
            }
            restore_terminal_signals();
            execvp(args[0], args);
            printf("Error, command not found: %s\n", args[0]);
            exit(-1);
        } 
        else {
            // Proceso Padre
            new_process_group(pid_fork);
            if (background == 0) {
                // Foreground
                set_terminal(pid_fork);  // Dar terminal a hijo 1º
                pid_wait = waitpid(pid_fork, &status, WUNTRACED); //WUNTRACED para despertar ante suspensión hijo
                set_terminal(getpid()); // Recuperar el terminal para la shell
                status_res = analyze_status(status, &info);
                printf("Foreground pid: %d, command: %s, %s, info: %d\n", 
                       pid_fork, args[0], status_strings[status_res], info);
            } else {
                // Background
                printf("Background job running... pid: %d, command: %s\n", 
                       pid_fork, args[0]);
            }
        }

	}
}
