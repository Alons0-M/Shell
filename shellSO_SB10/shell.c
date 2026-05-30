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
#include <fcntl.h> //Para O_RDONLY, O_WRONLY, O_CREAT
#include <dirent.h>		//opendir, readdir, closedir

#define MAX_LINE 256 /* 256 chars per line, per command, should be enough */

job *job_list;

//      MANEJADOR SIGCHLD
void sigchld_handler(int sig) {
    int status, info, pid;
    enum status status_res;
    job *item;
    job_iterator iter;

    
    block_SIGCHLD(); // Bloqueamos la señal dentro para evitar inconsistencias
    iter = get_iterator(job_list);
    while (has_next(iter)) {
        item = next(iter);
        
        // WNOHANG: No bloquea. WUNTRACED: Detecta suspensiones. WCONTINUED: Detecta reanudaciones.
        pid = waitpid(item->pgid, &status, WNOHANG | WUNTRACED | WCONTINUED);
        
        if (pid > 0) { // cambios si pid > 0
            status_res = analyze_status(status, &info);
            printf("\nBackground pid: %d, command: %s, %s, info: %d\nCOMMAND->", 
                   pid, item->command, status_strings[status_res], info);
            fflush(stdout);
            if (status_res == EXITED || status_res == SIGNALED) {
                delete_job(job_list, item);
            } else if (status_res == SUSPENDED) {
                item->state = STOPPED;
            } else if (status_res == CONTINUED) {
                item->state = BACKGROUND;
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

// --- FUNCIÓN PARA EL COMANDO zjobs ---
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

                // Leemos pid, state y ppid. Reusamos buff para el string del comando.
                if (fscanf(fd, "%ld %s %c %ld", &pid, buff, &state, &ppid) == 4) {
                    // Si el proceso es un zombie ('Z') y su padre es nuestra shell
                    if (state == 'Z' && ppid == shell_pid) {
                        printf("%ld\n", pid); // Imprimir solo el PID en una nueva línea
                    }
                }
                fclose(fd);
            }
        }
        closedir(d);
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

		get_command(inputBuffer, MAX_LINE, args, &background);  /* Get next command */
        parse_redirections(args, &file_in, &file_out);
		
		if(args[0]==NULL) continue;   /* Do nothing if empty command */
		
		//      Comandos internos, no fork
		if (strcmp(args[0], "exit") == 0) {
            exit(0);
        } 
        else if (strcmp(args[0], "cd") == 0) {
            if (args[1] != NULL) {
                chdir(args[1]);
            }
            continue;
        }
        // Comando 'jobs'
        else if (strcmp(args[0], "jobs") == 0) {
            block_SIGCHLD();
            print_job_list(job_list);
            unblock_SIGCHLD();
            continue;
        } 
        // Comando 'fg'
        else if (strcmp(args[0], "fg") == 0) {
            // Posición 1 por defecto si no hay argumento
            int pos = (args[1] != NULL) ? atoi(args[1]) : 1; 
            
            block_SIGCHLD();
            job *j = get_item_bypos(job_list, pos);
            if (j != NULL) {
                pid_t p_pgid = j->pgid;
                char *p_cmd = strdup(j->command);
                enum job_state p_state = j->state;
            
                delete_job(job_list, j);
                unblock_SIGCHLD();
                set_terminal(p_pgid);
                if (p_state == STOPPED) {
                    killpg(p_pgid, SIGCONT);
                }
                waitpid(p_pgid, &status, WUNTRACED);
                set_terminal(getpid());

                status_res = analyze_status(status, &info);
                printf("Foreground pid: %d, command: %s, %s, info: %d\n", 
                       p_pgid, p_cmd, status_strings[status_res], info);
                
                if (status_res == SUSPENDED) {
                    block_SIGCHLD();
                    job *new_j = new_job(p_pgid, p_cmd, STOPPED);
                    add_job(job_list, new_j);
                    unblock_SIGCHLD();
                }
                free(p_cmd);
            } else {
                printf("fg: job not found\n");
                unblock_SIGCHLD();
            }
            continue;
        } 
        // Comando 'bg'
        else if (strcmp(args[0], "bg") == 0) {
            int pos = (args[1] != NULL) ? atoi(args[1]) : 1;
            
            block_SIGCHLD();
            job *j = get_item_bypos(job_list, pos);
            if (j != NULL) {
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
            continue;
        }
        // Comando 'deljob'
        else if (strcmp(args[0], "deljob") == 0) {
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

        // Comando 'zjobs'
        else if (strcmp(args[0], "zjobs") == 0) {
            traverse_proc_zjobs(getpid());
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
            //      Redirecciones
            // Redirección de entrada (<)
            if (file_in != NULL) {
                int fd_in = open(file_in, O_RDONLY);
                if (fd_in == -1) {
                    perror("Error abriendo archivo de entrada");
                    exit(EXIT_FAILURE);
                }
                dup2(fd_in, STDIN_FILENO); // Reemplazar teclado por archivo 
                close(fd_in);
            }

            // Redirección de salida (>)
            if (file_out != NULL) {
                // Abrir/crear archivo para escritura (trunca)
                int fd_out = open(file_out, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd_out == -1) {
                    perror("Error abriendo archivo de salida");
                    exit(EXIT_FAILURE);
                }
                dup2(fd_out, STDOUT_FILENO); // Reemplazar pantalla por archivo 
                close(fd_out);
            }
            // Ejecución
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
                if (status_res == SUSPENDED) {
                    block_SIGCHLD();
                    job *j = new_job(pid_fork, args[0], STOPPED);
                    add_job(job_list, j);
                    unblock_SIGCHLD();
                }
            } else {
                // Background
                block_SIGCHLD();
                job *j = new_job(pid_fork, args[0], BACKGROUND);
                add_job(job_list, j);
                unblock_SIGCHLD();
                printf("Background job running... pid: %d, command: %s\n", 
                       pid_fork, args[0]);
            }
        }

	}
}
