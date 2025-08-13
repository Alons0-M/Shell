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

#define _GNU_SOURCE     // Needed Linux
#include <sys/wait.h>
#include "job_control.h"   /* Remember to compile with module job_control.c */
#include <fcntl.h>      // For open(), O_RDONLY, O_WRONLY, O_CREAT, O_TRUNC
#include <unistd.h>     // For dup2(), close()

#include <stdio.h>      //fopen, fscanf, printf
#include <dirent.h>		//opendir, readdir, closedir

#define MAX_LINE 256 /* 256 chars per line, per command, should be enough */

job * my_job_list;

void sigchld_handler(int num_sig) {
	int status, info;
	pid_t pid_wait;
	enum status status_res;
	job_iterator iter = get_iterator(my_job_list);

	while(has_next(iter)){
		job *the_job = next(iter);
		pid_wait = waitpid(the_job->pgid, &status, WUNTRACED | WNOHANG | WCONTINUED);
	 	//Supended, no block if no changes, if resumed
		if(pid_wait == the_job->pgid) {
			status_res = analyze_status(status, &info);
			printf("\n Background pid: %d, command: %s, %s, info: %d\n"
				, the_job->pgid, the_job->command, status_strings[status_res], info);
			if(status_res == SUSPENDED) {
				the_job->state = STOPPED;
			}else if(status_res == CONTINUED) {
				the_job->state = BACKGROUND;
			}else {
				/*status_res == SIGNALED || status_res == EXITED*/
				delete_job(my_job_list, the_job);
			}
		}else if (pid_wait == -1) {
			perror("wait error from sigchld handler");
		}
	}
}
//SIGHUP
void sighup_handler(int num_sig) {
    FILE *fp = fopen("hup.txt", "a"); // Open file in append mode
    if (fp) {
        fprintf(fp, "SIGHUP received.\n"); // Write to the file
        fclose(fp);
    }
}
void traverse_proc(pid_t shell_pid) {
    DIR *d; 
    struct dirent *dir;
    char buff[2048];
    d = opendir("/proc");
    if (d) {
        while ((dir = readdir(d)) != NULL) {
            sprintf(buff, "/proc/%s/stat", dir->d_name); 
            FILE *fd = fopen(buff, "r");
            if (fd){
                long pid;     // PID
                long ppid;    // Parent PID
                char state;   // State: R (runnable), S (sleeping), T (stopped), Z (zombie)

                // The following line reads pid, state, and ppid from /proc/<pid>/stat
				if (fscanf(fd, "%ld %s %c %ld", &pid, buff, &state, &ppid) == 4) {
                    if (state == 'Z' && ppid == shell_pid) {
                        printf("%ld\n", pid);
                    }
                }
                fclose(fd);
            }
        }
        closedir(d);
    }
}
void EXIT(void) {
	printf("Bye\n");
	exit(EXIT_SUCCESS);
}
void CD(char *args[]) {
	if (args[1] == NULL) {
		chdir(getenv("HOME"));
        //fprintf(stderr, "cd: missing argument\n");
    } /*else if (args[1][0] == '~') {	// Checks if the root is being used for a relative path 
		char path[MAX_LINE * 2];
		snprintf(path, sizeof(path), "%s%s", getenv("HOME"), args[1] + 1);
		// Skips the ~ in the first argument and concatenates the home path with the path to be accessed 
		if (chdir(path) != 0) {	
			perror("cd command error");
		}
	}*/ else if (chdir(args[1]) != 0) { //change directory
        perror("cd");
    }
}
void redirections(char *file_in, char *file_out, char *file_append) {
	// INPUT REDIRECTION
	if (file_in != NULL) {
		int fd_in = open(file_in, O_RDONLY);
		if (fd_in < 0) {
			perror("Error opening input file");
			exit(EXIT_FAILURE);
		}
		if (dup2(fd_in, STDIN_FILENO) < 0) {
    		perror("dup2 input failed");
    		close(fd_in);  // close before exit
    		exit(EXIT_FAILURE);
		}
		close(fd_in);
	}
	// APPEND REDIRECTION (>>), has priority over file_out
	if (file_append != NULL) {
		int fd_ap = open(file_append, O_WRONLY | O_CREAT | O_APPEND, 0666);
		if (fd_ap < 0) {
			perror("Error opening append output file");
			exit(EXIT_FAILURE);
		}
		if (dup2(fd_ap, STDOUT_FILENO) < 0) {
    		perror("dup2 input failed");
    		close(fd_ap);  // close before exit
    		exit(EXIT_FAILURE);
		}
		close(fd_ap);
	}
	// OUTPUT REDIRECTION
	else if (file_out != NULL) {
		int fd_out = open(file_out, O_WRONLY | O_CREAT | O_TRUNC, 0666);
		if (fd_out < 0) {
			perror("Error opening output file");
			exit(EXIT_FAILURE);
		}
		if (dup2(fd_out, STDOUT_FILENO) < 0) {
			perror("dup2 >");
			close(fd_out);  // close before exit
			exit(EXIT_FAILURE);
		}
		close(fd_out);
	}
	// if (file_out) {	/* echo byebye > bye.txt */
	// 	int fd;
	// 	if (append_out) {	/* Used for >> redirection extra exercise */
	// 		fd = open(file_out, O_WRONLY | O_CREAT | O_APPEND, 0644);	/* Open the file to append to or creates it if it doesn't exist, extra exercise */
	// 	}
	// 	else {
	// 		fd = open(file_out, O_WRONLY | O_CREAT | O_TRUNC, 0644);	/* Open the file to be written to or creates it if it doesn't exist */
	// 	}
	// 	if (fd == -1) {
	// 		perror("Output redirection error");
	// 		exit(EXIT_FAILURE);
	// 	}
	// 	if (dup2(fd, STDOUT_FILENO) == -1) {	/* The output is now redirected to a file instead of shown in the terminal */
	// 		perror("Output dup2 error");
	// 		exit(EXIT_FAILURE);
	// 	}
	// 	close(fd);
	// }
}
void JOBS(void) {
	block_SIGCHLD();
    if (empty_list(my_job_list)) {
    	printf("No background or suspended jobs.\n");
    } else {
    	print_job_list(my_job_list);
    }
    unblock_SIGCHLD();
}
void FGROUND(char *args[]) {
	block_SIGCHLD();
    int pos = 1;  // default
    if (args[1]) pos = atoi(args[1]);
    job *j = get_item_bypos(my_job_list, pos);
    if (j == NULL) {
    	printf("No such job at position %d\n", pos);
    	unblock_SIGCHLD();
    	return;
   	}
    pid_t pgid = j->pgid;
    printf("Bringing job to foreground: [%d] %s\n", pos, j->command);
    set_terminal(pgid); //job
    killpg(pgid, SIGCONT);  // continue if suspended
    j->state = FOREGROUND;
	int status, info;
    int pid_wait = waitpid(-j->pgid, &status, WUNTRACED);
    set_terminal(getpid()); //shell
    if (pid_wait == -1) {
		perror("wait error");
		unblock_SIGCHLD();
    	return;
	}
    enum status s = analyze_status(status, &info);
    printf("Foreground pid: %d, command: %s, %s, info: %d\n",
           pgid, j->command, status_strings[s], info);
    if (s == SUSPENDED) {
        j->state = STOPPED;
    } else {
        delete_job(my_job_list, j); //only jobs in bg or suspended
    }
    unblock_SIGCHLD();
}
void BGROUND(char *args[]) {
	block_SIGCHLD();
    int pos = 1;
    if (args[1]) pos = atoi(args[1]);
    job *j = get_item_bypos(my_job_list, pos);
    if (j == NULL) {
        printf("No such job at position %d\n", pos);
        unblock_SIGCHLD();
        return;
    }
    if (j->state == STOPPED) {
        printf("Resuming job in background: [%d] %s\n", pos, j->command);
        killpg(j->pgid, SIGCONT);
        j->state = BACKGROUND;
    } else {
        printf("Job is not stopped: [%d] %s\n", pos, j->command);
    }
    unblock_SIGCHLD();
}
void CURRJOB(void) {
	block_SIGCHLD();
	job *j = get_item_bypos(my_job_list, 1);
	if (j == NULL) {
		printf("No current job\n");
	}else {
		printf("Current job: PID=%d command=%s\n", j->pgid, j->command);
	}
	unblock_SIGCHLD();			
}
void DELJOB(void) {
	block_SIGCHLD();
	job *j = get_item_bypos(my_job_list, 1);
	if (j == NULL) {
		printf("No current job\n");
	}else {
		if (j->state == STOPPED) {
			printf("Cannot delete suspended background jobs\n");
		}else {
			printf("Deleting current job from jobs list: PID=%d command=%s\n", j->pgid, j->command);
			delete_job(my_job_list, j);
		}
	}
	unblock_SIGCHLD();
}
void BGTEAM(char *args[], char *file_in, char *file_out, char *file_append) {
	if(args[1] == NULL || args[2] == NULL) {
		printf("The bgteam command requires two arguments\n");
	}else {
		if (atoi(args[1]) > 0) {
			int N = atoi(args[1]);
			char full_command[MAX_LINE] = "";
			for (int j = 2; args[j] != NULL; j++) {
			    strcat(full_command, args[j]);
			    if (args[j + 1]) strcat(full_command, " ");
			}
    		for (int i = 0; i < N; i++) {
    		    pid_t pid_fork = fork();
    		    if (pid_fork > 0) {
					//Parent
    		        new_process_group(pid_fork); //group for the job
					block_SIGCHLD();
    		        add_job(my_job_list, new_job(pid_fork, strdup(full_command), BACKGROUND));
    		        //printf("[%d] %d\n", list_size(my_job_list), pid_fork);
					unblock_SIGCHLD();
    		    } else if (pid_fork == 0) {
    		        //Child
    		        new_process_group(getpid()); //new group
					restore_terminal_signals();
					char **cmd = &args[2];
					redirections(file_in, file_out, file_append);
    		        execvp(cmd[0], cmd);
    		        perror("execvp failed");
    		        exit(EXIT_FAILURE);
    		    } else {
    		        perror("fork failed");
    		    }
    		}
    	}
	} 
}
void FICO(char *args[], int background) {
    pid_t pid_fork = fork();
	int status, info;
    if (pid_fork > 0) { //parent
        new_process_group(pid_fork);
        if (!background) {
            // foreground: esperar a que termine
            set_terminal(pid_fork);
			int pid_wait = waitpid(pid_fork, &status, WUNTRACED);
            set_terminal(getpid());
			if (pid_wait == pid_fork) {
				enum status status_res = analyze_status(status, &info);
				printf("Foreground pid: %d, command: %s, %s, info: %d\n"
				, pid_fork, args[0], status_strings[status_res], info);
				if (status_res == SUSPENDED) {
					block_SIGCHLD();
        			add_job(my_job_list, new_job(pid_fork, args[0], STOPPED)); 
        			unblock_SIGCHLD();
				}
			}else if (pid_wait == -1) {
				perror("Wait error");
			}
        } else { //Background
			printf("Background job running... pid: %d, command: %s\n",pid_fork,args[0]);
			block_SIGCHLD();
        	add_job(my_job_list, new_job(pid_fork, args[0], BACKGROUND)); 
        	unblock_SIGCHLD();
        }

    } else if (pid_fork == 0) { // Child
		new_process_group(getpid());
		if (!background) set_terminal(getpid());
		restore_terminal_signals();

		char *script_args[3];
		script_args[0] = "./filecount.sh";
		script_args[1] = args[1];  // Can be NULL
		script_args[2] = NULL;

		execvp(script_args[0], script_args);
		perror("execvp failed");
		exit(EXIT_FAILURE);
	}else {
        perror("fork failed");
    }
}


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

	ignore_terminal_signals();  // shell ignore terminal signals
	my_job_list = new_list("Job List");
	signal(SIGCHLD, sigchld_handler);
	signal(SIGHUP, sighup_handler); //SIGHUP
	while (1)   /* Program terminates normally inside get_command() after ^D is typed*/
	{   		
		printf("COMMAND->");
		fflush(stdout);
		get_command(inputBuffer, MAX_LINE, args, &background);  /* Get next command */
		char *file_in = NULL, *file_out = NULL, *file_append = NULL;
		parse_redirections(args, &file_in, &file_out, &file_append);
		
		if(args[0]==NULL) continue;   /* Do nothing if empty command */

		if(!strcmp(args[0], "cd")) {
			CD(args);
		}else if(!strcmp(args[0], "exit")) {
			EXIT();
		}else if(!strcmp(args[0], "jobs")){
			JOBS();
		}else if (!strcmp(args[0], "fg")) {
			FGROUND(args);
		}else if (!strcmp(args[0], "bg")) {
			BGROUND(args);
		}else if (!strcmp(args[0], "currjob")) {
			CURRJOB();
		}else if (!strcmp(args[0], "deljob")) {
			DELJOB();
		}else if (!strcmp(args[0], "zjobs")) {
			traverse_proc(getpid());
		}else if (!strcmp(args[0], "bgteam")) {
			BGTEAM(args, file_in, file_out, file_append);
		}else if (!strcmp(args[0], "fico")) {
			FICO(args, background);
		}
		else {
		/** The steps are:
		 *	 (1) Fork a child process using fork()
		 *	 (2) The child process will invoke execvp()
		 * 	 (3) If background == 0, the parent will wait, otherwise continue
		 *	 (4) Shell shows a status message for processed command
		 * 	 (5) Loop returns to get_commnad() function
		 **/
			pid_fork = fork();
			if(pid_fork > 0) { //We are in the shell, parent
				new_process_group(pid_fork);
				if(!background) { //Foreground
					set_terminal(pid_fork); //gives terminal to child
					pid_wait = waitpid(-pid_fork, &status, WUNTRACED);
					set_terminal(getpid()); //return terminal to shell
				    if(pid_wait == pid_fork) {
						status_res = analyze_status(status, &info);
						printf("Foreground pid: %d, command: %s, %s, info: %d\n"
						, pid_fork, args[0], status_strings[status_res], info);
						if(status_res == SUSPENDED) {
							block_SIGCHLD();
							add_job(my_job_list, new_job(pid_fork, args[0], STOPPED));
							unblock_SIGCHLD();
						}
					} else if (pid_wait == -1){
						perror("wait error");
					}
				}else {
					/* The job was launched in the background */
					printf("Background job running... pid: %d, command: %s\n",pid_fork,args[0]);
					block_SIGCHLD();
					add_job(my_job_list, new_job(pid_fork, args[0], BACKGROUND));
					unblock_SIGCHLD();
				}

			} else if (pid_fork == 0) { //We are in the child
				new_process_group(getpid());
				if(!background) set_terminal(getpid());
				restore_terminal_signals();  // Child active signals again
				redirections(file_in, file_out, file_append);
			 	execvp(args[0], args);
				printf("Error, command not found: %s\n", args[0]);
				exit(EXIT_FAILURE);
			} else { //There was an error
				perror("Fork error");
				//we can exit or not the shell
			}
		}
	} /* End while */
}