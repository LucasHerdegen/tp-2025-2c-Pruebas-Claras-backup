#!/bin/bash

BINARIO="./bin/query_control"
CONFIG="query_control.config"
PRIORIDAD=20
NOMBRE_BASE_SCRIPT="AGING"

if [ ! -f "$BINARIO" ]; then
    echo "Error: No encuentro el ejecutable en $BINARIO"
    exit 1
fi

echo "--- INICIO DE PRUEBA DE ESTABILIDAD ---"
read -p "Presiona [ENTER] para lanzar las 100 queries en paralelo..."


for i in {1..25}
do    
    $BINARIO $CONFIG "${NOMBRE_BASE_SCRIPT}_1" $PRIORIDAD > /dev/null 2>&1 &
    $BINARIO $CONFIG "${NOMBRE_BASE_SCRIPT}_2" $PRIORIDAD > /dev/null 2>&1 &
    $BINARIO $CONFIG "${NOMBRE_BASE_SCRIPT}_3" $PRIORIDAD > /dev/null 2>&1 &
    $BINARIO $CONFIG "${NOMBRE_BASE_SCRIPT}_4" $PRIORIDAD > /dev/null 2>&1 &

    echo -ne "Inyectando Query Nª$((i*4)) \r"
    
    sleep 0.1
done

echo -e "\n 100 Queries inyectadas con éxito."
echo "------------------------------------------------"

TIEMPO_ESPERA=45
echo "Esperando $TIEMPO_ESPERA segundos (procesando con Worker 1 y Worker 2)..."
sleep $TIEMPO_ESPERA

echo -e "\n >> ACCIÓN: LEVANTA WORKER 3 y WORKER 4 (en otras terminales) <<"
read -p "Presiona [ENTER] cuando estén listos..."

echo "Esperando $TIEMPO_ESPERA segundos..."
sleep $TIEMPO_ESPERA

echo -e "\n >> ACCIÓN: FINALIZA WORKER 1 y WORKER 2 <<"
read -p "Presiona [ENTER] cuando los hayas matado..."

echo "Esperando $TIEMPO_ESPERA segundos..."
sleep $TIEMPO_ESPERA

echo -e "\n >> ACCIÓN: LEVANTA WORKER 5 y WORKER 6 (en otras terminales) <<"
read -p "Presiona [ENTER] cuando estén listos..."

echo "------------------------------------------------"
echo "Esperando a que terminen las queries..."

wait 

echo "PRUEBA FINALIZADA."