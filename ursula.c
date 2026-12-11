#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <linux/stat.h>
#include <time.h>

#define MAX_BARCOS 100
#define MAX_CAPITANAS 10

char *name_pipe;

//Necesitamos estructuras de datos para que ursula guarde ahí los datos que recibe
typedef struct {
    pid_t pid;
    int x;
    int y;
    int food;
    int gold;
    int activo; // 1 si está vivo, 0 si ha terminado
} BarcoInfo;

typedef struct {
    pid_t pid;
    int activa; // 1 si está viva, 0 si ha terminado
} CapitanaInfo;


//Declaramos las variables que vamos a usar luego
BarcoInfo barcos[MAX_BARCOS];
CapitanaInfo capitanas[MAX_CAPITANAS];
int num_barcos = 0;
int num_capitanas = 0;
int tesoro_ursula = 100;


//EL usuario debe escirbir para compilar ./ursula --name pipe
static int parse_args(int argc, char *argv[], char **nombre_pipe){
	for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
            *nombre_pipe = argv[++i];
        } else {
            fprintf(stderr, "Error en los parámetros %s\n", argv[i]);
            return 1;
        }
    }
    return 0;
}

int pelea(int id1, int id2){ //Posiciones en el array de los barcos que chocan

    int ganador_id;
    int perdedor_id;

    if (rand() % 2 == 0) {
        ganador_id = id1;
        perdedor_id = id2;
    } else {
        ganador_id = id2;
        perdedor_id = id1;
    }

    printf("¡Hay pelea! Barco %d vs Barco %d\n", barcos[id1].pid, barcos[id2].pid);
    printf("Ganador: Barco %d | Perdedor: Barco %d\n", barcos[ganador_id].pid, barcos[perdedor_id].pid);

    //Al perdedor le quitamos 10 de comida
    if (barcos[perdedor_id].food >= 10) {
        barcos[perdedor_id].food -= 10;
    } else {
        barcos[perdedor_id].food = 0;
    }

    //Al perdedor le quitamos 10 de oro
    int oro_aportado; //Oro que le va a dar el perdedor al ganador
    if (barcos[perdedor_id].gold >= 10) {
        barcos[perdedor_id].gold -= 10;
        oro_aportado = 10;
    } else {
        oro_aportado = barcos[perdedor_id].gold;
        barcos[perdedor_id].gold = 0;
    }

    int oro_falta = 10 - oro_aportado; // Lo que falta para darle al ganador

     if (oro_falta == 0) {
        // El perdedor tenia suficiente oro
        barcos[ganador_id].gold += 10;
    } else {
        // Ursula tiene que poner de su tesoro
        barcos[ganador_id].gold += oro_aportado; // Lo que pone el perdedor
            
            if (tesoro_ursula >= oro_falta) { //Si ursula puede poner el oro que falta
                barcos[ganador_id].gold += oro_falta;
                tesoro_ursula -= oro_falta;
                printf("Úrsula aporta %d de su tesoro. Tesoro restante: %d\n",oro_falta, tesoro_ursula);
        } else {
            // Ursula no tiene suficiente oro: fin del mundo
            barcos[ganador_id].gold += tesoro_ursula;
            tesoro_ursula = 0;
            printf("¡El tesoro de Úrsula está vacío! FIN DEL MUNDO.\n");

            // Enviar señal SIGTERM a todas las capitanas
            for (int i = 0; i < num_capitanas; i++) {
                if (capitanas[i].activa) {
                    kill(capitanas[i].pid, SIGTERM);
                }
            }

            return ganador_id;
        }  

    }

    printf("Estado tras la pelea:\n");
    printf("Barco %d tiene Comida: %d, Oro: %d\n",barcos[ganador_id].pid, barcos[ganador_id].food, barcos[ganador_id].gold);
    printf("Barco %d tiene Comida: %d, Oro: %d\n", barcos[perdedor_id].pid, barcos[perdedor_id].food, barcos[perdedor_id].gold);
    printf("Tesoro de Úrsula: %d\n", tesoro_ursula);

    return ganador_id;
}


void recibe_mensaje(char *mensaje){
    pid_t pid;
    char comando[20]; 
    int x, y, food, gold;

    // INIT de barco
    if (sscanf(mensaje, "%d,INIT,%d,%d,%d,%d", &pid, &x, &y, &food, &gold) == 5) {

        barcos[num_barcos].pid = pid;
        barcos[num_barcos].x = x;
        barcos[num_barcos].y = y;
        barcos[num_barcos].food = food;
        barcos[num_barcos].gold = gold;
        barcos[num_barcos].activo = 1;
        num_barcos++;
        printf("Barco %d se ha unido en (%d,%d)\n", pid, x, y);
    }

    // MOVE de barco
    else if (sscanf(mensaje, "%d,MOVE,%d,%d,%d,%d", &pid, &x, &y, &food, &gold) == 5) {

        for (int i = 0; i < num_barcos; i++) {

            if (barcos[i].pid == pid && barcos[i].activo == 1) {

                int defensor = -1;

                for (int j = 0; j < num_barcos; j++) {
                    if (j != i && barcos[j].activo == 1 &&
                        barcos[j].x == x && barcos[j].y == y) {
                        defensor = j;
                        break;
                    }
                }

                if (defensor != -1) {

                    int ganador = pelea(i, defensor);

                    if (ganador == i) {
                        barcos[i].x = x;
                        barcos[i].y = y;
                        printf("El atacante %d gana y se mueve a (%d,%d)\n", pid, x, y);
                    } else {
                        printf("El atacante %d pierde y se queda en (%d,%d)\n",
                               pid, barcos[i].x, barcos[i].y);
                    }

                } else {

                    barcos[i].x = x;
                    barcos[i].y = y;
                    printf("Barco %d se ha movido a (%d,%d)\n", pid, x, y);
                }

                barcos[i].food = food;
                barcos[i].gold = gold;

                break;
            }
        }
    }

    // Mensajes cortos (capitanas / terminate)
    else if (sscanf(mensaje, "%d,%19s", &pid, comando) >= 2) {

        if (strcmp(comando, "INIT_CAPT") == 0) {
            capitanas[num_capitanas].pid = pid;
            capitanas[num_capitanas].activa = 1;
            num_capitanas++;
            printf("Capitana %d se ha inicializado\n", pid);

        } else if (strcmp(comando, "END_CAPT") == 0) {

            for (int i = 0; i < num_capitanas; i++) {
                if (capitanas[i].pid == pid) {
                    capitanas[i].activa = 0;
                    break;
                }
            }

            printf("Capitana %d ha terminado\n", pid);

        } else if (strcmp(comando, "TERMINATE") == 0) {

            for (int i = 0; i < num_barcos; i++) {
                if (barcos[i].pid == pid) {
                    barcos[i].activo = 0;
                    break;
                }
            }

            printf("Barco %d ha terminado\n", pid);
        }
    }
}


int main(int argc, char *argv[]) {

    srand(time(NULL)); //Para que el ganador sea aleatorio

	if (parse_args(argc, argv, &name_pipe) != 0) {
        return 1;
    }

	if (name_pipe == NULL) {
    fprintf(stderr, "Error: debes indicar un nombre con --name\n");
    return 1;
	}
	
	//Creamos la fifo con la funcion mkfifo
	mknod(name_pipe, S_IFIFO|0666, 0);

    fprintf(stderr, "Úrsula esperando mensajes en %s...\n", name_pipe);

	//Abrimos la fifo como un fichero txt
	FILE *fp;
    char mensaje[200]; //Donde almacenamos lo que va a llegar por la fifo

    //Bucle infinito para escuchar mensajes
	while(1){

		fp = fopen(name_pipe, "r"); //Abrimos la tuberia en formato lectura, porque ursula solo escucha
    	if (fp == NULL) {
        	perror("Error al abrir la named pipe");
        break;
        } 

		while (fgets(mensaje, sizeof(mensaje), fp) != NULL) {
        
        //Quitamos el \n del final 
        mensaje[strcspn(mensaje, "\n")] = '\0';
        printf("Úrsula recibió: %s\n", mensaje);
        recibe_mensaje(mensaje);  //llamamos a la funcion 
        
    	}

		 fclose(fp);
    
    }
}






