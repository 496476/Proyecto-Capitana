#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <sys/types.h>
#include "map.h"

//IMPLEMENTACIÓN ENVÍO DE ÓRDENES POR SEÑALES  
/*
#define SIG_UP (SIGRTMIN + 1)  
#define SIG_DOWN (SIGRTMIN + 2)
#define SIG_LEFT (SIGRTMIN + 3)
#define SIG_RIGHT (SIGRTMIN + 4)*/

// Direcciones: {dx, dy} -> Abajo, Derecha, Arriba, Izquierda
int directions[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};


// Estructura para gestionar el estado del barco
typedef struct {
    Map *mapa;
    int x;
    int y;
    int food;
    int gold;
    pid_t pid;
} Ship;

//Variables
Ship *barco;
int velocidad = 1;
char *ursula;

// Inicialización barco
void ship_init(Ship *s, Map *mapa, int x, int y, int food) {
    s->mapa = mapa;
    s->x = x;
    s->y = y;
    s->food = food;
    s->gold = 0;
    s->pid = getpid();
    // Pintamos el barco en el mapa
    map_set_ship(s->mapa, s->x, s->y);
}


void ship_print(Ship *s) {
    // Usamos stderr para mensajes de log
    fprintf(stderr, "Barco %d en (%d, %d) con %d comida y %d oro.\n", s->pid, s->x, s->y, s->food, s->gold);
}

void move_randomly(Ship *s) {
//Funcion que se utiliza para el modo --random 
    if (s->food < 5) {
        fprintf(stderr, "No hay suficiente comida para moverse.\n");
        return;
    }

    int dir_idx = rand() % 4;
    int dx = directions[dir_idx][0];
    int dy = directions[dir_idx][1];
    int new_x = s->x + dx;
    int new_y = s->y + dy;

    if (map_can_sail(s->mapa, new_x, new_y)) {
        map_remove_ship(s->mapa, s->x, s->y);
        s->x = new_x;
        s->y = new_y;
        map_set_ship(s->mapa, s->x, s->y);
        s->food -= 5;

        char cell_type = map_get_cell_type(s->mapa, s->x, s->y);
        if (cell_type == BAR) {
            s->gold += 10;
            fprintf(stderr, "Barco %d llegó a una isla (%d, %d), oro aumentado a %d.\n", s->pid, s->x, s->y, s->gold);
        } else if (cell_type == HOME) {
            s->food += 20;
            fprintf(stderr, "Barco %d llegó a un puerto (%d, %d), comida aumentada a %d.\n", s->pid, s->x, s->y, s->food);
        }
    }
}

//Bucle de espera para que el barco no muera al empezar, para la fase 3 sin tuberias 
/*void move_captain(Ship *s) {
    fprintf(stderr, "Barco PID: %d esperando órdenes...\n", s->pid);
    while(1) {
        pause(); 
    }
}
*/
void terminar(int sig){
    (void)sig;
	if(barco!=NULL){

    if (ursula != NULL) {
        FILE *fp = fopen(ursula, "w");
        if (fp != NULL) {
            fprintf(fp, "%d,TERMINATE\n", getpid());
            fclose(fp);
        }
    }

		map_destroy(barco->mapa);
		fprintf(stderr, "Barco %d saliendo con %d oro\n", barco->pid, barco->gold);
		exit(barco->gold);
  }
}

//Funcion que se utiliza para la fase 3, solo se mueve cuando la capitana le envía una señal.
//Si trabajamos con señales esta funcion es void
//Nos tiene que devolver un int para ver si ha habido exito o fallo

int ejecutar_movimiento(Ship *s, int dx, int dy) {
    int new_x = s->x + dx;
    int new_y = s->y + dy;

    if (s->food < 5) {
        fprintf(stderr, "Barco %d: sin comida para moverse (%d)\n", s->pid, s->food);
        return 0;
    }

    if (map_can_sail(s->mapa, new_x, new_y)) {
        map_remove_ship(s->mapa, s->x, s->y);
        s->x = new_x;
        s->y = new_y;
        map_set_ship(s->mapa, s->x, s->y);
        s->food -= 5;

        if (ursula != NULL) {
        FILE *fp = fopen(ursula, "w");
        if (fp != NULL) {
            fprintf(fp, "%d,MOVE,%d,%d,%d,%d\n", s->pid, s->x, s->y, s->food, s->gold);
            fclose(fp);
        }
    }

        char cell_type = map_get_cell_type(s->mapa, s->x, s->y);
        if (cell_type == BAR) s->gold += 10;
        else if (cell_type == HOME) s->food += 20;
        
		//Para ver el mapa por pantalla
		printf("\033[H\033[J"); // Limpia la pantalla 
        map_print(s->mapa);
	
        ship_print(s); // Para ver el movimiento en consola
        return 1;
    } else {
        fprintf(stderr, "¡Bloqueado! Barco %d no se puede ir a (%d, %d)\n",s->pid, new_x, new_y);
	return 0;
    }
}

void move_captain(Ship *s, int fd_in, int fd_out) {
    char comando[50];
    fprintf(stderr, "Barco PID: %d esperando órdenes por pipe (fd_in: %d)...\n", s->pid, fd_in);

    while(1) {
        // El barco se queda escuchando hasta que la capitana le envíe la orden por la tubería
        int n = read(fd_in, comando, sizeof(comando) - 1); //NUmero de bytes
        
        if (n <= 0) {
            // Si la pipe se cierra o hay error, el barco termina
            break; 
        }

        comando[n] = '\0'; // Terminamos el string

        //Si el comando es status:
        if (strcmp(comando, "status") == 0) {
            char respuesta[100];
            // Enviamos comida y oro separados por espacio para el sscanf de la capitana
            sprintf(respuesta, "%d %d", s->food, s->gold);
            write(fd_out, respuesta, strlen(respuesta) + 1); //Enviamos el comando respuesta de vuelta a la capitana
            continue; 
        }

        // Lógica de comandos
        int exito = 0;
        if (strcmp(comando, "up") == 0) {
            exito = ejecutar_movimiento(s, 0, -1);
        } else if (strcmp(comando, "down") == 0) {
            exito = ejecutar_movimiento(s, 0, 1);
        } else if (strcmp(comando, "left") == 0) {
            exito = ejecutar_movimiento(s, -1, 0);
        } else if (strcmp(comando, "right") == 0) {
            exito = ejecutar_movimiento(s, 1, 0);
        } else if (strcmp(comando, "exit") == 0) {
            write(fd_out, "OK", 3);
           terminar(SIGQUIT);
        }

        // Enviamos la respuesta a la Capitana por la tuberia 
        if (exito) {
            write(fd_out, "OK", 3);
        } else {
            write(fd_out, "NOK", 4);
        }
    }
}

/*
 * Función para parsear argumentos. Podría usar getopt, pero se hace manualmente para mayor claridad.
 */
static int parse_args(int argc, char *argv[], char **map_file, int *pos_x, int *pos_y, int *food, int *random_steps, 
                        int *random_speed, int *use_captain, int* fd_in, int* fd_out, char **ursula) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--map") == 0 && i + 1 < argc) {
            *map_file = argv[++i];
        } else if (strcmp(argv[i], "--pos") == 0 && i + 2 < argc) {
            char *end;
            long v;

            errno = 0;
            v = strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || errno == ERANGE || v < INT_MIN || v > INT_MAX) {
                fprintf(stderr, "Valor inválido para --pos X: %s\n", argv[i]);
                return 1;
            }
            *pos_x = (int) v;

            errno = 0;
            v = strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || errno == ERANGE || v < INT_MIN || v > INT_MAX) {
                fprintf(stderr, "Valor inválido para --pos Y: %s\n", argv[i]);
                return 1;
            }
            *pos_y = (int) v;

        } else if (strcmp(argv[i], "--food") == 0 && i + 1 < argc) {
            char *end;
            long v;

            errno = 0;
            v = strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || errno == ERANGE || v < INT_MIN || v > INT_MAX) {
                fprintf(stderr, "Valor inválido para --food: %s\n", argv[i]);
                return 1;
            }
            *food = (int) v;
        } else if (strcmp(argv[i], "--random") == 0 && i + 2 < argc) {
            char *end;
            long v;

            errno = 0;
            v = strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || errno == ERANGE || v < INT_MIN || v > INT_MAX) {
                fprintf(stderr, "Valor inválido para --random pasos: %s\n", argv[i]);
                return 1;
            }
            *random_steps = (int)v;

            errno = 0;
            v = strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || errno == ERANGE || v < INT_MIN || v > INT_MAX) {
                fprintf(stderr, "Valor inválido para --random velocidad: %s\n", argv[i]);
                return 1;
            }
            *random_speed = (int)v;
        } else if (strcmp(argv[i], "--captain") == 0) {
            *use_captain = 1;
        } else if (strcmp(argv[i], "--fd-in") == 0 && i + 1 < argc) {
            *fd_in = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--fd-out") == 0 && i + 1 < argc) {
            *fd_out = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--ursula") == 0 && i + 1 < argc) {
			*ursula = argv[++i];
        } 
    }
    return 0;
}

//IMPLEMENTACION PARA LOS MOVIMIENTOS CON EL MANEJO DE SEÑALES 
/*void move_up(int sig){
	if (barco) ejecutar_movimiento(barco, 0, -1);
}
void move_down(int sig){
	if (barco) ejecutar_movimiento(barco, 0, 1);
}
void move_left(int sig){
	if (barco) ejecutar_movimiento(barco, -1, 0);
}
void move_right(int sig){
	if (barco) ejecutar_movimiento(barco, 1, 0);
}
*/

//IMPLEMENTACION SEÑALES FASE 2
void aumentar_oro(int sig){
    (void)sig;
	if(barco!=NULL){
	barco->gold += 10;
	fprintf(stderr, "Barco: %d ,oro aumentado en: %d\n", barco->pid,barco->gold);

	}
}

void decrementar(int sig){
    (void)sig;
	barco->gold -= 10;
	barco->food-= 10;
	fprintf(stderr, "Barco: %d ,oro decrementado en: %d y comida decrementada en: %d\n", barco->pid, barco->gold, barco->food);
	
}


void imprimir_estado(int sig){
    (void)sig;
	if(barco!=NULL){
		fprintf(stderr, "Barco %d en (%d,%d) con %d comida y %d oro\n", barco->pid, barco->x, barco->y, barco->food, barco->gold);	
	}
}

void temporizador(int sig){
    (void)sig;
	if(barco!=NULL){
		move_randomly(barco);
		ship_print(barco);
		alarm(velocidad);
  }
}

int main(int argc, char *argv[]) {

    // Valores por defecto
    // map_file apunta a un string literal

    char *map_file = "map.txt";
    int pos_x = 0;
    int pos_y = 2;
    int food = 100;
    int random_steps = -1;
    int random_speed = 1;
    int use_captain = 0;

    int fd_in = -1;
    int fd_out = -1;

	Ship ship;

	// Parseo de argumentos
    if (parse_args(argc, argv, &map_file, &pos_x, &pos_y, &food, &random_steps, &random_speed, &use_captain, &fd_in, &fd_out, &ursula) != 0) {
        return 1;
    }

    fprintf(stderr, "Mapa: %s, Posición: (%d, %d), Comida: %d\n", map_file, pos_x, pos_y, food);

    if (random_steps == -1 && !use_captain) {
        fprintf(stderr, "Error: Debe especificar --random N s1 o --captain\n");
        return 1;
    }
    if (use_captain && random_steps != -1) {
        fprintf(stderr, "Error: No puede usar --captain y --random a la vez.\n");
        return 1;
    }

    //Carga del mapa 
    Map *mapa = map_load(map_file);
    if (!mapa) {
        fprintf(stderr, "Error cargando el mapa: %s\n", map_file);
        return 1;
    }

    //Verificar posición inicial y colcar barco
    if (map_can_sail(mapa, pos_x, pos_y)) {
        ship_init(&ship, mapa, pos_x, pos_y, food);

        // Avisamos a Úrsula de que el barco ha arrancado
        if (ursula != NULL) {
            FILE *fp = fopen(ursula, "w");
            if (fp != NULL) {
                fprintf(fp, "%d,INIT,%d,%d,%d,%d\n", ship.pid, ship.x, ship.y, ship.food, ship.gold);
                fclose(fp);
            }
        }

	    barco = &ship;   //para las señales
		velocidad = random_speed; //para la señal SIGALARM

	//Registro de señales FASE 2
	signal(SIGUSR1,aumentar_oro);
	signal(SIGUSR2,decrementar);
	signal(SIGQUIT,terminar);
	signal(SIGTSTP,imprimir_estado);
	signal(SIGALRM,temporizador);

/*  //Registro de señales movimiento FASE 3
	signal(SIG_UP, move_up);
	signal(SIG_DOWN, move_down);
	signal(SIG_LEFT, move_left);
	signal(SIG_RIGHT, move_right);
*/
    } else {
        fprintf(stderr, "Posición inicial inválida.\n");
        map_destroy(mapa);
        exit(1);
    }
    
    fprintf(stderr, "Barco PID: %d\n", ship.pid);

    //Modo random o con capitan

    if (use_captain) {
        move_captain(&ship, fd_in, fd_out);
    } else {
        srand(time(NULL) ^ getpid()); // Semilla para rand
	    ship_print(barco);
		alarm(velocidad);
	while(1) {
            pause(); // Estado de espera para poner sleep
        }
    }

    fprintf(stderr, "Barco %d ha terminado con estado %d.\n", ship.pid, ship.gold);
    
    map_destroy(mapa);
    return ship.gold;

}
