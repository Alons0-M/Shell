//Alonso Marcos Arredondo Amador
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
#include <fcntl.h>      //Para O_RDONLY, O_WRONLY, O_CREAT
#include <dirent.h>		//opendir, readdir, closedir

#define MAX_LINE 256 /* 256 chars per line, per command, should be enough */

job *job_list;

//      MANEJADOR SIGCHLD
void sigchld_handler(int sig) {
    int status, info, pid;
    enum status status_res;
    job *job;
    job_iterator iter;

    
    block_SIGCHLD();
    iter = get_iterator(job_list);
    while (has_next(iter)) {
        job = next(iter);
        
        // WNOHANG: No bloquea. WUNTRACED: Detecta suspensiones. WCONTINUED: Detecta reanudaciones.
        pid = waitpid(job->pgid, &status, WNOHANG | WUNTRACED | WCONTINUED);
        
        if (pid > 0) { // cambios si pid > 0
            status_res = analyze_status(status, &info);
            printf("\nBackground pid: %d, command: %s, %s, info: %d\nCOMMAND->", 
                   pid, job->command, status_strings[status_res], info);
            fflush(stdout);
            if (status_res == EXITED || status_res == SIGNALED) {
                if (job->state == RESPAWNABLE) {
                    // RESPAWNABLE
                    printf("\nRespawning job: %s\nCOMMAND->", job->command);
                    fflush(stdout);
                    
                    pid_t new_pid = fork();
                    if (new_pid == 0) {
                        // HIJO
                        new_process_group(getpid());
                        restore_terminal_signals();
                        
                        char *cmd_copy = strdup(job->command);
                        char *r_args[MAX_LINE/2];
                        int ct = 0;
                        char *token = strtok(cmd_copy, " \t");
                        while (token != NULL) {
                            r_args[ct++] = token;
                            token = strtok(NULL, " \t");
                        }
                        r_args[ct] = NULL;
                        
                        execvp(r_args[0], r_args);
                        perror("Error respawning");
                        exit(EXIT_FAILURE);
                    } else if (new_pid > 0) {
                        // PADRE
                        new_process_group(new_pid);
                        job->pgid = new_pid; 
                    }
                } else {
                    // MODO NORMAL
                    delete_job(job_list, job);
                }
            } else if (status_res == SUSPENDED) {
                job->state = STOPPED;
            } else if (status_res == CONTINUED) {
                job->state = BACKGROUND;
            }
        }
    }
    unblock_SIGCHLD();
}
//      MANEJADOR SIGHUP
void sighup_handler(int sig) {
    FILE *fp;
    fp = fopen("hup.txt", "a"); // Abrir archivo en modo append
    if (fp) {
        fprintf(fp, "SIGHUP received.\n"); 
        fclose(fp);
    }
}

//      Traverse Jobs para zjobs 
void traverse_proc_zjobs(pid_t shell_pid) {
    DIR *d; 
    struct dirent *dir;
    char buff[2048];

    d = opendir("/proc");
    if (d) {
        while ((dir = readdir(d)) != NULL) {
            sprintf(buff, "/proc/%s/stat", dir->d_name); 
            FILE *fd = fopen(buff, "r");
            if (fd) {
                long pid;     // PID
                long ppid;    // Parent PID
                char state;   // State: R (runnable), S (sleeping), T (stopped), Z (zombie)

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

//          Redirections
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
}

void CD(char *args[]) {
    if (args[1] == NULL) {
        // Sin argumento, ir a "HOME"
        chdir(getenv("HOME"));
    } else {
        if (chdir(args[1]) != 0) {
            perror("cd");
        }
    }
}

void JOBS(void) {
	block_SIGCHLD();
    if (empty_list(job_list)) {
    	printf("No background or suspended jobs.\n");
    } else {
    	print_job_list(job_list);
    }
    unblock_SIGCHLD();
}

void FGROUND(char *args[]) {
	block_SIGCHLD();
    int pos = 1;  // default
    if (args[1]) pos = atoi(args[1]);
    job *j = get_item_bypos(job_list, pos);
    if (j == NULL) {
    	printf("No such job at position %d\n", pos);
    	unblock_SIGCHLD();
    	return;
   	}
    pid_t pgid = j->pgid;
    char *cmd_copy = strdup(j->command);

    printf("Bringing job to foreground: [%d] %s\n", pos, cmd_copy);
    delete_job(job_list, j);
    unblock_SIGCHLD();
    set_terminal(pgid);
    killpg(pgid, SIGCONT);  // continue if suspended

	int status, info;
    int pid_wait = waitpid(-pgid, &status, WUNTRACED);
    set_terminal(getpid()); //shell
    if (pid_wait < 0) {
		perror("wait error");
    	return;
	}
    enum status s = analyze_status(status, &info);
    printf("Foreground pid: %d, command: %s, %s, info: %d\n",
           pgid, cmd_copy, status_strings[s], info);
    if (s == SUSPENDED) {
        block_SIGCHLD();
        add_job(job_list, new_job(pgid, cmd_copy, STOPPED));
        unblock_SIGCHLD();
    }
    free(cmd_copy);
}

void BGROUND(char *args[]) {
    int pos = (args[1] != NULL) ? atoi(args[1]) : 1;
            
            block_SIGCHLD();
            job *j = get_item_bypos(job_list, pos);
            if (j != NULL) {
                if (j->state == RESPAWNABLE) {
                    j->state = BACKGROUND;
                }
                if (j->state == STOPPED) {
                    j->state = BACKGROUND;
                    killpg(j->pgid, SIGCONT); //Reanudar
                    printf("Background job running... pid: %d, command: %s\n", 
                           j->pgid, j->command);
                }
            } else {
                printf("bg: job not found\n");
            }
            unblock_SIGCHLD();
}

void CURRJOB(void) {
    block_SIGCHLD();
    if (empty_list(job_list)) {
        printf("No current job\n");
    } else {
        // El "current job" es el último añadido (pos 1)
        job *j = get_item_bypos(job_list, 1);
        if (j != NULL) {
            printf("Current job: PID=%d command=%s\n", j->pgid, j->command);
        } else {
            printf("No current job\n");
        }
    }
    unblock_SIGCHLD();
}

void DELJOB (void) {
    block_SIGCHLD();
    job *j = get_item_bypos(job_list, 1);
    if (j == NULL) {
        printf("No current job\n");
    }else {
        if (j->state == STOPPED) {
            printf("Cannot delete suspended background jobs\n");
        }else {
            printf("Deleting current job from jobs list: PID=%d command=%s\n", j->pgid, j->command);
            delete_job(job_list, j);
        }
    }
    unblock_SIGCHLD();
}

void BGTEAM(char *args[], char *file_in, char *file_out, char *file_append) {
    if (args[1] == NULL || args[2] == NULL) {
        printf("The bgteam command requires two arguments\n");
        return;
    }
    
    // <= 0 (negativo/cero o texto).
    int n = atoi(args[1]);
    if (n <= 0) {
        return; 
    }
    
    for (int i = 0; i < n; i++) {
        pid_t pid_fork = fork();
        
        if (pid_fork < 0) {
            perror("Error en fork de bgteam");
        } 
        else if (pid_fork == 0) {
            //      PROCESO HIJO
            new_process_group(getpid());
            restore_terminal_signals();
            redirections(file_in, file_out, file_append);
            execvp(args[2], &args[2]);
            printf("Error, command not found: %s\n", args[2]);
            exit(EXIT_FAILURE);
        } 
        else {
            //      PROCESO PADRE 
            new_process_group(pid_fork);
            block_SIGCHLD();
            job *j = new_job(pid_fork, args[2], BACKGROUND);
            add_job(job_list, j);
            unblock_SIGCHLD();
            printf("Background job running... pid: %d, command: %s\n", pid_fork, args[2]);
        }
    }
}

void FICO(char *args[], int background, char *file_in, char *file_out, char *file_append) {
    pid_t pid_fork = fork();
    
    if (pid_fork < 0) {
        perror("Error en fork de fico");
    } 
    else if (pid_fork == 0) {
        //      PROCESO HIJO
        new_process_group(getpid());
        if (background == 0) {
            set_terminal(getpid()); 
        }
        restore_terminal_signals();
        redirections(file_in, file_out, file_append);
        
        char *script_args[3];
        script_args[0] = "./filecount.sh";
        script_args[1] = args[1];
        script_args[2] = NULL;

        execvp(script_args[0], script_args);
        perror("execvp failed");
        exit(EXIT_FAILURE);
    } 
    else {
        //      PROCESO PADRE
        int pid_wait, status, info;
        enum status status_res;

        new_process_group(pid_fork);
        if (background == 0) {
            // FOREGROUND
            set_terminal(pid_fork);
            pid_wait = waitpid(pid_fork, &status, WUNTRACED);
            set_terminal(getpid());
            
            status_res = analyze_status(status, &info);
            printf("Foreground pid: %d, command: %s, %s, info: %d\n", 
                    pid_fork, args[0], status_strings[status_res], info);
            if (status_res == SUSPENDED) {
                block_SIGCHLD();
                job *j = new_job(pid_fork, args[0], STOPPED);
                add_job(job_list, j);
                unblock_SIGCHLD();
            }
        } else {
            // BACKGROUND
            block_SIGCHLD();
            job *j = new_job(pid_fork, args[0], BACKGROUND);
            add_job(job_list, j);
            unblock_SIGCHLD();
            printf("Background job running... pid: %d, command: %s\n", pid_fork, args[0]);
        }
    }
}

int main(void)
{
	char inputBuffer[MAX_LINE]; /* Buffer to hold the command entered */
	int background;             /* Equals 1 if a command is followed by '&' */
	char *args[MAX_LINE/2];     /* Command line (of 256) has max of 128 arguments */
	int pid_fork, pid_wait; /* PIDs for created and waited processes */
	int status;             /* Status returned by wait */
	enum status status_res; /* Status processed by analyze_status() */
	int info;				/* Info processed by analyze_status() */

    ignore_terminal_signals();
    job_list = new_list("Jobs");
    signal(SIGCHLD, sigchld_handler);
    signal(SIGHUP, sighup_handler);
	while (1)   /* Program terminates normally inside get_command() after ^D is typed*/
	{   		
		printf("COMMAND->");
		fflush(stdout);

        char *file_in = NULL;
        char *file_out = NULL;
        char *file_append = NULL;

		get_command(inputBuffer, MAX_LINE, args, &background);  /* Get next command */
        parse_redirections(args, &file_in, &file_out, &file_append);

        // DETECTAR RESPAWNABLE (+)
        int respawnable = 0;
        int last_idx = 0;
        while (args[last_idx] != NULL) {
            last_idx++;
        }
        // Si último argumento es '+'
        if (last_idx > 0 && strcmp(args[last_idx - 1], "+") == 0) {
            respawnable = 1;
            background = 1; // respanwnable is bg too
            args[last_idx - 1] = NULL; // quitar +
        }
		
		if(args[0]==NULL) continue;   /* Do nothing if empty command */
		
		//      Comandos internos, no fork
		if (strcmp(args[0], "exit") == 0) {
            exit(0);
        } 
        else if (strcmp(args[0], "cd") == 0) {
            CD(args);
        }
        else if (strcmp(args[0], "jobs") == 0) {
            JOBS();
        } 
        else if (strcmp(args[0], "fg") == 0) {
            FGROUND(args);
        } 
        else if (strcmp(args[0], "bg") == 0) {
            BGROUND(args);
        }
        else if (strcmp(args[0], "currjob") == 0) {
            CURRJOB();
        }
        else if (strcmp(args[0], "deljob") == 0) {
            DELJOB();
        }
        else if (strcmp(args[0], "zjobs") == 0) {
            traverse_proc_zjobs(getpid());
        }
        else if (strcmp(args[0], "bgteam") == 0) {
            BGTEAM(args, file_in, file_out, file_append);
        } else if (!strcmp(args[0], "fico")) {
			FICO(args, background, file_in, file_out, file_append);
		} else {

            // --- Crear proceso hijo ---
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
                redirections(file_in, file_out, file_append);
                execvp(args[0], args);
                printf("Error, command not found: %s\n", args[0]);
                exit(EXIT_FAILURE);
            } 
            else {
                // Proceso Padre
                new_process_group(pid_fork);
                // full_cmd para relanzarlo
                char full_cmd[MAX_LINE] = "";
                for (int k = 0; args[k] != NULL; k++) {
                    strcat(full_cmd, args[k]);
                    if (args[k+1] != NULL) strcat(full_cmd, " ");
                }
                if (background == 0) {
                    // Foreground
                    set_terminal(pid_fork);  // Dar terminal a hijo 1º
                    pid_wait = waitpid(pid_fork, &status, WUNTRACED); //WUNTRACED para despertar ante suspensión hijo
                    set_terminal(getpid()); // Recuperar el terminal para la shell
                    status_res = analyze_status(status, &info);
                    printf("Foreground pid: %d, command: %s, %s, info: %d\n", 
                        pid_fork, args[0], status_strings[status_res], info);
                    if (status_res == SUSPENDED) {
                        block_SIGCHLD();
                        add_job(job_list, new_job(pid_fork, full_cmd, STOPPED));
                        unblock_SIGCHLD();
                    }
                } else {
                    // Background
                    block_SIGCHLD();
                    enum job_state initial_state = respawnable ? RESPAWNABLE : BACKGROUND;
                    add_job(job_list, new_job(pid_fork, full_cmd, initial_state));
                    unblock_SIGCHLD();
                    printf("%s job running... pid: %d, command: %s\n", 
                       respawnable ? "Respawnable" : "Background", pid_fork, full_cmd);
                }
            }
        }
	}
}
