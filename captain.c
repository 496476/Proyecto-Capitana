#include <stdio.h>      
#include <stdlib.h>     
#include <string.h>     
#include <unistd.h>     
#include <sys/types.h>  
#include <sys/wait.h> 
#include <errno.h>  
#include "map.h"   

#define MAX_SHIPS 100 //máximo de barcos que habrá en el fichero ships.txt
   

//IMPLEMENTACIÓN ENVÍO DE ÓRDENES POR SEÑALES 
/*#define SIG_UP (SIGRTMIN + 1)
#define SIG_DOWN (SIGRTMIN + 2)
#define SIG_LEFT (SIGRTMIN + 3)
#define SIG_RIGHT (SIGRTMIN + 4)*/

static int parse_args(int argc, char *argv[], char **map_file, char **name, char **ships_file, int *random, char **ursula) { 
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--map") == 0 && i + 1 < argc) {
            *map_file = argv[++i];
        } else if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
            *name = argv[++i];
	    } else if (strcmp(argv[i], "--ships") == 0 && i + 1 < argc) {
			*ships_file = argv[++i];
		} else if (strcmp(argv[i], "--random") == 0 ) {
			*random = 1;
		} else if (strcmp(argv[i], "--ursula") == 0 && i + 1 < argc) {
			*ursula = argv[++i];
	    } else {
            fprintf(stderr, "Error en los parámetros %s\n", argv[i]);
        }
	}
	return 0;
}

typedef struct {
	int id;
	int x;
	int y;
	int speed;
	pid_t pid;
	int pipe_cb[2];  // capitana manda orden al barco (0 leer y 1 escribir)
	int pipe_bc[2]; // capitana lee info del barco
} ShipInfo; 

ShipInfo barcos[MAX_SHIPS];  //array donde vamos a guardar los barcos que vayamos leyendo del archivo txt
int contador; 
int barcos_activos = 0;
char *ursula;

//IMPLEMENTACIÓN ENVÍO DE ÓRDENES POR SEÑALES 

/*void enviar_movimiento(int id, char *dir) {
    pid_t pid_destino = -1;
    
    //Buscamos en nuestro array el PID que corresponde a ese ID
    for (int i = 0; i < contador; i++) {
        if (barcos[i].id == id) {
            pid_destino = barcos[i].pid;
            break;
        }
    }
	//Si no lo encontramos, avisamos
    if (pid_destino == -1) {
        printf("Error: Barco con ID %d no encontrado.\n", id);
        return;
    }
	//Según la letra que escribamos, mandamos una señal u otra
    if (strcmp(dir, "U") == 0)      kill(pid_destino, SIG_UP);
    else if (strcmp(dir, "D") == 0) kill(pid_destino, SIG_DOWN);
    else if (strcmp(dir, "L") == 0) kill(pid_destino, SIG_LEFT);
    else if (strcmp(dir, "R") == 0) kill(pid_destino, SIG_RIGHT);
    else printf("Dirección inválida. Usa U, D, L o R.\n");
}
*/

void terminar_capitana(int sig) {
    (void)sig;
    if (ursula != NULL) {
        FILE *fp = fopen(ursula, "w");
        if (fp != NULL) {
            fprintf(fp, "%d,END_CAPT\n", getpid());
            fclose(fp);
        }
    }

	for (int i = 0; i < contador; i++) {
        if (barcos[i].pid > 0) {
            kill(barcos[i].pid, SIGQUIT); // Enviamos SIGQUIT a los barcos
        }    
    }
	fprintf(stderr, "\nFin\n");
	exit(0); // para asegurarnos de que no se quede pillado y lo tome como señal definitiva.
}


void señal_sigchild(int sig){

    (void)sig;
	int status; //variable para el proceso
	pid_t pid_fin; //variable para el wait del padre

	while ((pid_fin = waitpid(-1, &status, WNOHANG)) > 0) {
        int id_barco = -1;
        for (int j = 0; j < contador; j++) {
            if (barcos[j].pid == pid_fin) {
                id_barco = barcos[j].id;
				barcos[j].pid = -1;
                break;
            }
        }
        printf("Barco %d con PID: %d ha terminado con estado %d\n", id_barco, pid_fin, WEXITSTATUS(status));
        
        barcos_activos--; // Para que el while del main termine 
    }

}
         
int main(int argc, char *argv[]){


    //Valores por defecto, por si no se pasa nada por parámetro
	char *map_file = "map.txt";
	char *name = "Capitana Amina al-Sirafi";
	char *ships_file = "ships.txt";
	int random = 0; //que los barcos no se muevan de manera random
    char *ursula; //parametro del nombre de la tuberia para comunicarse con ursula

	//Registro de señales (fase2)
	signal(SIGINT, terminar_capitana);
	signal(SIGCHLD, señal_sigchild);

	// Parseo de argumentos
    if (parse_args(argc, argv, &map_file, &name, &ships_file, &random, &ursula) != 0) {
        return 1;
    }

	fprintf(stderr,"Captain: %s\n", name); 

    // Avisamos a ursula de que la capitana ha arrancado
    if (ursula != NULL) {
    FILE *fp = fopen(ursula, "w");
      if (fp != NULL) {
        fprintf(fp, "%d,INIT_CAPT\n", getpid());
        fclose(fp);
      }
 }
	
	//Abrir el fichero de barcos
	FILE *file = fopen(ships_file,"r");
	if (file == NULL){
		fprintf(stderr, "Error al abrir el archivo %s\n", ships_file);
	return 1;
	}
	
	int id;
	int x;
	int y;
	int speed;
	
	
	//creamos bucle para leer los barcos y por cada uno crear los hijos
	while(fscanf(file,"%d (%d,%d) %d",&id,&x,&y,&speed) == 4 && contador < MAX_SHIPS){

		printf("Barco ID: %d, Posición: (%d, %d), Velocidad: %d\n", id, x, y, speed);

	//guardamos en el array barcos, lo que estamos leyendo desde el archivo
	barcos[contador].id = id;
	barcos[contador].x = x;
	barcos[contador].y = y;
	barcos[contador].speed = speed;

	//creamos las pipes
 	if (pipe(barcos[contador].pipe_cb) == -1 || pipe(barcos[contador].pipe_bc) == -1) {
        perror("Error en pipe");
        exit(EXIT_FAILURE);
    }

	//creamos los hijos utilizando fork()
	pid_t pid = fork();
	if (pid < 0){
		fprintf(stderr, "Error en la creación del hijo\n");
		exit(EXIT_FAILURE);
        
	} else if (pid == 0) {

		//el hijo que tiene que ejecutar el programa ship
		close(barcos[contador].pipe_cb[1]); // El hijo no escribe en CB, 
        close(barcos[contador].pipe_bc[0]); // El hijo no lee de BC

		//Para utilizar el execl, los parámetros tienen que estar en string, hay que pasarlos. 
		//Le pasamos los parámetros que pide al función parse_args del ship.c
		char arg_x[40], arg_y[40], arg_speed[40];
		char arg_fd_in[10], arg_fd_out[10]; // Nuevos argumentos para pipes

		sprintf(arg_x, "%d", x);
		sprintf(arg_y, "%d", y);
		sprintf(arg_speed, "%d", speed);
		sprintf(arg_fd_in, "%d", barcos[contador].pipe_cb[0]); // Extremo lectura
        sprintf(arg_fd_out, "%d", barcos[contador].pipe_bc[1]); // Extremo escritura

		if (random == 1){ 
		//Modo automático (fase2): usa --random
		execl("./ship","ship","--map", map_file, "--pos", arg_x, arg_y, "--random", "50", arg_speed, "--ursula", ursula, NULL);
		} else{
		//Modo capitana (fase3): usa --captain
		execl("./ship","ship","--map", map_file, "--pos", arg_x, arg_y, "--captain", "--fd-in", arg_fd_in, "--fd-out", arg_fd_out, "--ursula", ursula, NULL);
		} 

		//Si llega aquí, es que execl ha fallado
		fprintf(stderr, "Exec Failed\n");
   		_exit(EXIT_FAILURE);

	} else {
		//EL padre espera a que los barcos terminen
		close(barcos[contador].pipe_bc[1]); // El padre no escribe en BC
		close(barcos[contador].pipe_cb[0]); // El padre no lee de CB
        
		barcos[contador].pid = pid;
		contador++;
		barcos_activos++;

		}
	}

	fclose(file); //Ya ha leido el fichero


    /* La capitana se duerme hasta que los barcos activos sean 0
    fprintf(stderr, "Capitana esperando a %d barcos...\n", barcos_activos);
    while (barcos_activos > 0) {
       pause(); con esto, la capitana solo se "despierta" cuando muere un barco (señal SIGCHLD), resto uno al contador y se vuelve a dormir. Ignora lo escrito por teclado.
		
    }*/

	char linea[100]; // Para guardar lo escrito por teclado.
	int id_dest; // Guardamos el ID del barco.
    char orden[20];

    int nueva_x;
    int nueva_y;


	printf("\n--- MODO CAPITANA ACTIVO ---\n");
    
   while (barcos_activos > 0) {
        printf("Introducir comando [exit | status | (Num, up/down/right/left)] \n");

        // fgets lee toda la línea (hasta que pulsas Enter) y la guarda en linea (char linea[100])
        if (fgets(linea, sizeof(linea), stdin) == NULL) break;

		linea[strcspn(linea, "\n")] = '\0'; //Quitamos el \n para que lo pueda leer bien

		//Si lee exit 
		if (strcmp(linea, "exit") == 0) {
            terminar_capitana(SIGINT); // Llamamos a la señal para terminar
            break;
        } 

        if (strcmp(linea, "status") == 0) {
        for (int i = 0; i < contador; i++) {
       		 // Preguntamos a los barcos que están vivos
       		 if (barcos[i].pid > 0) {
            
                // Capitana escribe que han escrito por la terminal el comando STATUS
                write(barcos[i].pipe_cb[1], "status", strlen("status") + 1); 

                // Leemos la respuesta que nos da el barco (desde el extremo [0] que es el de read)
                // El barco nos envía algo la comida y el oro
                char respuesta[50];
                int n = read(barcos[i].pipe_bc[0], respuesta, sizeof(respuesta) - 1); 
            
                if (n > 0) {
                respuesta[n] = '\0'; // Aseguramos que el texto termina bien
                int comida_leida, oro_leido;

                // Leemos los dos números del texto que nos ha enviado el barco por la tubería
                sscanf(respuesta, "%d %d", &comida_leida, &oro_leido);

                printf("Barco %d Vivo (ID: %d, PID: %d) En: (%d, %d) Comida: %d Oro: %d\n", barcos[i].id, barcos[i].id, barcos[i].pid, barcos[i].x, barcos[i].y, comida_leida, oro_leido);
                } else {
                // Indicamos si el barco está muerto
                printf("Barco %d Terminado (ID: %d)\n", barcos[i].id, barcos[i].id);
             }

            }
        }

     printf("número de barcos vivos: %d\n", barcos_activos);

    } else  if (sscanf(linea, "%d %s", &id_dest, orden) == 2) {  //Si no es status lo que escribe por pantalla
        
                int id_pipe = -1;  //Variable para guardar la posicion del barco 
				//Bucle for para buscar el barco el cual su id coincida con el id que han puesto por la terminal
                for (int i = 0; i < contador; i++) {  
                    if (barcos[i].id == id_dest && barcos[i].pid > 0) {
                        id_pipe = i; // Guardamos la posición en el array
                        break;
                    }
                }

                if (id_pipe == -1) {
                    printf("Error: No existe el barco con ID %d\n", id_dest);

                } else {
				//Guardamos la nueva posicion del barco 
                 nueva_x = barcos[id_pipe].x;   
                 nueva_y = barcos[id_pipe].y;

					//Dependiendo de la orden añadimos +/- a la coordenada
                    if (strcmp(orden, "up") == 0)    nueva_y--;  
                        else if (strcmp(orden, "down") == 0)  nueva_y++;
                            else if (strcmp(orden, "left") == 0)  nueva_x--;
                                 else if (strcmp(orden, "right") == 0) nueva_x++;

                } 

                // Verificar si hay otro barco en esa posición
                int colision = 0;
                for (int i = 0; i < contador; i++) {
                    if (i != id_pipe && barcos[i].pid > 0 &&
                        barcos[i].x == nueva_x && barcos[i].y == nueva_y) {
                        colision = 1;
                        break;
                    }
                }
                
                if (colision == 1){
                    //Si hay colision, no se puede mover el barco
                     printf("Mover %s para barco %d no es posible debido a colisión.\n", orden, id_dest);

     } else if (strcmp(orden, "exit") == 0) {
                    //La capitana escribe por la terminal num,exit
                    printf("Enviando acción exit al barco %d\n", id_dest);
                    write(barcos[id_pipe].pipe_cb[1], "exit", strlen("exit") + 1);
                } else { 
                    //La capitana manda por la terminal num,orden
                    write(barcos[id_pipe].pipe_cb[1], orden, strlen(orden) + 1);

                    char confirmacion[10];
                    int n = read(barcos[id_pipe].pipe_bc[0], confirmacion, sizeof(confirmacion) - 1);
                    confirmacion[n] = '\0';

                    if (strcmp(confirmacion, "OK") == 0) {
                        barcos[id_pipe].x = nueva_x;
                        barcos[id_pipe].y = nueva_y;
                        printf("Barco %d nueva posición: (%d, %d)\n", id_dest, nueva_x, nueva_y);
                    } else {
                        printf("Barco %d no pudo moverse (NOK).\n", id_dest);
                
            
                    }
            printf("número de barcos vivos: %d\n", barcos_activos);

                } 

    } else {
            printf("Formato incorrecto. Usar: exit | status | (Num, up/down/right/left/exit)\n");
    
    }
    
  }

  return 0;

}

/*        IMPLEMENTACION PARA LOS MOVIMIENTOS CON EL MANEJO DE SEÑALES
		// Buscamos dentro de 'linea' un número (%d) y una letra (%c)
        // Si sscanf devuelve 2, ha encontrado ambas cosas con éxito
        if (sscanf(linea, "%d %c", &id_dest, &dir_dest) == 2) {
            
            // BUSCAR EL PID OBJETIVO
            pid_t pid_obj = -1;
            for (int i = 0; i < contador; i++) {
                if (barcos[i].id == id_dest) {
                    pid_obj = barcos[i].pid;
                    break;
                }
            }

            // LANZAR LA SEÑAL
            if (pid_obj != -1) {
                if (dir_dest == 'U') kill(pid_obj, SIG_UP);
                else if (dir_dest == 'D') kill(pid_obj, SIG_DOWN);
                else if (dir_dest == 'L') kill(pid_obj, SIG_LEFT);
                else if (dir_dest == 'R') kill(pid_obj, SIG_RIGHT);
                else printf("Dirección desconocida: Usar U, D, L o R\n");
            } else {
                printf("Error: No existe el barco con ID %d\n", id_dest);
            }
        } else {
            // Si el usuario escribe otras cosas o pulsa Enter sin más, salta el error
            printf("Formato incorrecto. Usar: <id> <dirección>\n");
        }
    }
    
     printf("Todos los barcos han terminado. Capitana finaliza.\n");
    return 0;
}
*/ 
