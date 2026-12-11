COMPILAR
Para compilar todos los archivos
make 

Compilar solo captain
gcc captain.c map.c -o captain

Compilar solo ship
gcc ship.c map.c -o ship

Para limpiar 
make clean

EJECUTAR 
Lanzar Úrsula
./ursula --name <nombre_pipe>

Lanzar Captain en modo random
./captain --map <map_file> --name <nombre> --random --ursula <nombre_fifo>

Lanzar Captain en modo capitana
./captain --map <map_file> --name <nombre> --ursula <nombre_fifo>


